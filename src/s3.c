#include "s3.h"

void construct_shell_prompt(char shell_prompt[])
{
    char cwd[MAX_PROMPT_LEN - 10];
    if (getcwd(cwd, sizeof(cwd)) != NULL){
        snprintf(shell_prompt, MAX_PROMPT_LEN, "[%s s3]$", cwd);
    }
    else{
        strcpy(shell_prompt, "[s3]$ ");
    }
}

void read_command_line(char line[])
{
    char shell_prompt[MAX_PROMPT_LEN];
    construct_shell_prompt(shell_prompt);
    printf("%s", shell_prompt);

    ///See man page of fgets(...)
    if (fgets(line, MAX_LINE, stdin) == NULL)
    {
        perror("fgets failed");
        exit(1);
    }
    ///Remove newline (enter)
    line[strlen(line) - 1] = '\0';
}

void parse_command(char line[], char *args[], int *argsc)
{
    char *token = strtok(line, " ");
    *argsc = 0;
    while (token != NULL && *argsc < MAX_ARGS - 1)
    {
        args[(*argsc)++] = token;
        token = strtok(NULL, " ");
    }
    
    args[*argsc] = NULL; ///args must be null terminated
}

void init_lwd(char lwd[]){
    if (getcwd(lwd, MAX_PROMPT_LEN - 6) == NULL){
        perror("lwd init failed");
    }
}

int is_cd(char line[]){
    int i = 0;
    //ignore leading empty
    while (line[i] == ' ' || line[i] == '\t'){
        i++;
    }
    //check if next two characters are c and d . avoids false positv
    if (line[i] == 'c' && line[i+1] == 'd'){
        //make sure is end of word
        if (line[i+2] == ' ' || line[i+2] == '\0' || line[i+2] == '\t' || line[i+2] == '\n'){
            return 1;
        }
    }
    return 0;
}

void run_cd(char *args[], int argsc, char lwd[]){
    char temp[MAX_PROMPT_LEN - 6];
    getcwd(temp, sizeof(temp));
    if (argsc > 2){
        fprintf(stderr, "cd: too many args\n");
        return;
    }

    if (argsc == 1){
        //home
        char *home = getenv("HOME");
        if (home != NULL){
            if(chdir(home) == 0){
                strcpy(lwd, temp);
            }
            else {
                perror("cd");
            }
        }
        else{
            fprintf(stderr, "cd: no home set\n");
        }
    }
    else if (strcmp(args[1], "-") == 0){
        //change to lwd
        printf("%s\n", lwd);
        if (chdir(lwd) == 0){
            strcpy(lwd, temp);
        }
        else { 
            perror("cd");
        }
    }
    else{
        //normal
        if (chdir(args[1]) == 0){
            strcpy(lwd, temp);
        }
        else{
            perror("cd");
        }
    }
}

int is_x(char line[], char ch){
    int depth = 0;
    for(int i = 0; line[i] != '\0'; i++){
        if(line[i] == '('){
            depth++;
        }
        else if(line[i] == ')'){
            depth--;
        }
        else if ((line[i] == ch && depth == 0)){
            return 1;
        }
    }
    return 0;
}

void x_tokenizer(char line[], char *commands[], int *commandsc, char ch){
    *commandsc = 0;
    char *start = &line[0];
    int depth = 0;
    for(int i = 0; line[i] != '\0'; i++){
        if(line[i] == '('){
            depth++;
        }
        else if(line[i] == ')'){
            depth--;
        }
        else if(depth == 0 && line[i] == ch){
            line[i] = '\0';
            commands[(*commandsc)++] = start;//store prev start
            start = &line[i+1];//current start, added next
        }
    }
    commands[(*commandsc)++] = start; 
    commands[(*commandsc)] = NULL;
}

void run_pipe(char *commands[], int commandsc){
    int fd[2];
    int prev_fd[2];
    char *args[MAX_ARGS];
    int argsc;

    for(int i = 0; i < commandsc - 1; i++){
        //fd[0] read fd[1] write
        if(!pipe(fd)){
            pid_t pid = fork();
            if(pid == 0){
                if(i == 0){
                    //first command output to write end of pipe
                    dup2(fd[1], STDOUT_FILENO);
                    close(fd[0]);
                    close(fd[1]);
                }
                else if(i < commandsc - 1){
                    //middle commands input changed to read end of previous pipe
                    dup2(prev_fd[0], STDIN_FILENO);
                    //output to write end of pipe
                    dup2(fd[1], STDOUT_FILENO);
                    close(prev_fd[0]);
                    close(prev_fd[1]);
                    close(fd[0]);
                    close(fd[1]);
                }
                if(is_subshell(commands[i])){
                    run_subshell(commands[i], s3_path);
                    exit(0);
                }
                else if(is_redirection(commands[i])){
                    parse_command(commands[i], args, &argsc);
                    run_redirection(args, argsc);
                }
                else {
                    parse_command(commands[i], args, &argsc);
                    child(args);
                }
            }
            else if(pid > 0){
                if(i > 0){
                    close(prev_fd[0]);
                    close(prev_fd[1]);
                }
                memcpy(prev_fd, fd, sizeof(prev_fd));
            }
        }
    }

    //dont need to make a pipe for final command
    //final command input to read end of previous pipe
    pid_t pid = fork();
    if(pid == 0){
        dup2(prev_fd[0], STDIN_FILENO);
        //output untouched
        close(prev_fd[0]);
        close(prev_fd[1]);
        if(is_subshell(commands[commandsc - 1])){
            run_subshell(commands[commandsc - 1], s3_path);
            exit(0);
        }
        else if(is_redirection(commands[commandsc - 1])){
            parse_command(commands[commandsc - 1], args, &argsc);
            run_redirection(args, argsc);
        }
        else {
            parse_command(commands[commandsc - 1], args, &argsc);
            child(args);
        }
    }
    else if(pid > 0){
        close(prev_fd[0]);
        close(prev_fd[1]);
    }

    //wait for each command to finish
    for(int i = 0; i < commandsc; i++){
        wait(NULL);
    }
}

int is_subshell(char line[]){
    //skip leading empty
    int i = 0;
    while (line[i] == ' ' || line[i] == '\t'){
        i++;
    }
    if (line[i] != '('){
        return 0;
    }
    //skip trailing empty
    int x = strlen(line) - 1;
    while (x > i && (line[x] == ' ' || line[x] == '\t')){
        x--;
    }
    if (line[x] == ')'){
        return 1;
    }

    return 0;
}
// returns pointer to command after (. replaces ) with \0
char *subshell_tokenizer(char line[]){
    char *cmdp = NULL;
    for(int i = 0; i < strlen(line); i++){
        if(line[i] == '('){
            //start of command
            cmdp = &line[i+1];
            break;
        }
    }
    for(int i = strlen(line) - 1; i >= 0; i--){
        if(line[i] == ')'){
            //end of command
            line[i] = '\0';
            break;
        }
    }
    return cmdp;
}

void run_subshell(char line[], char s3_path[]){
    char *argv[3];
    argv[0] = "./s3";
    argv[1] = subshell_tokenizer(line);
    argv[2] = NULL;

    pid_t pid = fork();
    if (pid < 0){
        perror("subshell fork failed");
    }
    else if(pid == 0){
        if(execvp(s3_path, argv) < 0){
            perror("failed");
            exit(1);
        }
    }
    else{
        wait(NULL);
    }
}

//return one if contains redirection
int is_redirection(char line[]){
    for(int i = 0; line[i] != '\0'; i++){
        if ((line[i] == '<') || (line[i] == '>')){
            return 1;
        }
    }
    return 0;
}

void run_redirection(char *args[], int argsc){
    for(int i = 0; i < argsc ; i++){
        if (strcmp(args[i], "<") == 0){
            //input redirected
            child_with_input_redirection(args, i);
        }
        if (strcmp(args[i], ">") == 0|| strcmp(args[i], ">>") == 0){
            //output redirected
            child_with_output_redirection(args, i);
        }
    }
    exit(1);
}

///Launch related functions
void child(char *args[])
{
    if (execvp(args[ARG_PROGNAME], args) == -1){
        perror("execvp failed");
        exit(1);
    }
}

void child_with_input_redirection(char *args[], int index){
    if (args[index + 1] == NULL){
        fprintf(stderr, "no file\n");
        exit(1);
    }
    int fd = open(args[index + 1], O_RDONLY);
    if (fd < 0){
        perror("file not found/ not opened");
        exit(1);
    }
    if (dup2(fd, STDIN_FILENO) < 0){
        perror("dup2 failed");
        exit(1);
    }

    close(fd);

    args[index] = NULL;

    if ((execvp(args[ARG_PROGNAME], args)) < 0){
        perror("failed");
        exit(1);
    }
}

void child_with_output_redirection(char *args[], int index){
    if (args[index + 1] == NULL){
        fprintf(stderr, "no file\n");
        exit(1);
    }
    int fd;
    if (strcmp(args[index], ">>") == 0){
        fd = open(args[index + 1], O_WRONLY | O_CREAT | O_APPEND, 0644);
    }
    else{
        fd = open(args[index + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    }
    
    if (fd < 0){
        perror("file not found/ not opened");
        exit(1);
    }
    if (dup2(fd, STDOUT_FILENO) < 0){
        perror("dup2 failed");
        exit(1);
    }

    close(fd);

    args[index] = NULL;

    if ((execvp(args[ARG_PROGNAME], args)) < 0){
        perror("failed");
        exit(1);
    }
}

void launch_program(char *args[], int argsc)
{
    if (argsc == 0 || args[ARG_PROGNAME] == NULL){
        return;
    }
    //exit
    if (strcmp(args[ARG_PROGNAME], "exit") == 0){
        exit(0);
    }

    //fork
    pid_t pid = fork();

    if (pid < 0){
        perror("fork failed");
    }
    else if (pid == 0){
        child(args);
    }
    else{
        wait(NULL);
    }
}

void launch_program_with_redirection(char *args[], int argsc) {
    if (argsc == 0 || args[ARG_PROGNAME] == NULL){
        return;
    }
    //exit
    if (strcmp(args[ARG_PROGNAME], "exit") == 0){
        exit(0);
    }

    //fork
    pid_t pid = fork();

    if (pid < 0){
        perror("fork failed");
    }
    else if (pid == 0){
        run_redirection(args, argsc);
    }
    else{
        wait(NULL);
    }
}

void run_command(char line[], char *args[], int argsc, char lwd[]){
    if(is_x(line, ';')){
        char *commands[MAX_ARGS];
        int commandsc = 0;

        x_tokenizer(line, commands, &commandsc, ';');
        for(int i = 0; i < commandsc; i++){
            run_command(commands[i], args, argsc, lwd);
        }
    }
    else if(is_x(line, '|')){
        char *commands[MAX_ARGS];
        int commandsc = 0;

        x_tokenizer(line, commands, &commandsc, '|');
        run_pipe(commands, commandsc);
    }
    else if(is_subshell(line)){
        run_subshell(line, s3_path);
    }
    else if(is_cd(line)){
        parse_command(line, args, &argsc);
        run_cd(args, argsc, lwd);
    }
    else if(is_redirection(line)){
        parse_command(line, args, &argsc);
        launch_program_with_redirection(args, argsc);
    }
    else
    {
        parse_command(line, args, &argsc);
        launch_program(args, argsc);
    }
}