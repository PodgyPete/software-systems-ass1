#include "s3.h"

///Simple for now, but will be expanded in a following section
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

///Prints a shell prompt and reads input from the user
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
    ///Implements simple tokenization (space delimited)
    ///Note: strtok puts '\0' (null) characters within the existing storage, 
    ///to split it into logical cstrings.
    ///There is no dynamic allocation.

    ///See the man page of strtok(...)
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
    //ignore leading space and tabs..? 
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

int is_pipe(char line[]){
    for(int i = 0; line[i] != '\0'; i++){
        if ((line[i] == '|')){
            return 1;
        }
    }
    return 0;
}


void pipe_tokenizer(char line[], char *commands[], int *commandsc){
    //in style of parse command

    char *token = strtok(line, "|");
    *commandsc = 0;
    while (token != NULL && *commandsc < MAX_ARGS - 1)
    {
        commands[(*commandsc)++] = token;
        token = strtok(NULL, "|");
    }
    
    commands[*commandsc] = NULL; //args must be null terminated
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

                if(is_redirection(commands[i])){
                    parse_command(commands[i], args, &argsc);
                    redirection(args, argsc);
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
        if(is_redirection(commands[commandsc - 1])){
            parse_command(commands[commandsc - 1], args, &argsc);
            redirection(args, argsc);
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

int is_batch(char line[]){
    for(int i = 0; line[i] != '\0'; i++){
        if (line[i] == ';'){
            return 1;
        }
    }
    return 0;
}

void batch_tokenizer(char line[], char *commands[], int *commandsc){
    //in style of parse command

    char *token = strtok(line, ";");
    *commandsc = 0;
    while (token != NULL && *commandsc < MAX_ARGS - 1)
    {
        commands[(*commandsc)++] = token;
        token = strtok(NULL, ";");
    }
    
    commands[*commandsc] = NULL; //args must be null terminated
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

void redirection(char *args[], int argsc){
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
    ///Implement this function:
    
    ///Use execvp to load the binary 
    ///of the command specified in args[ARG_PROGNAME].
    ///For reference, see the code in lecture 3.
    if (execvp(args[ARG_PROGNAME], args) == -1){
        perror("execvp failed");
        exit(1);
    }
}

void child_with_input_redirection(char *args[], int index){
    if (args[index + 1] == NULL){
        perror("no file provided");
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
        perror("no file provided");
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
    ///Implement this function:
    
    ///fork() a child process.
    ///In the child part of the code,
    ///call child(args, argv)
    ///For reference, see the code in lecture 2.

    ///Handle the 'exit' command;
    ///so that the shell, not the child process,
    ///exits.

    //check for empty command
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
        redirection(args, argsc);
    }
    else{
        wait(NULL);
    }
}

void run_command(char line[], char *args[], int argsc, char lwd[]){
    if(is_pipe(line)){
        char *commands[MAX_ARGS];
        int commandsc = 0;

        pipe_tokenizer(line, commands, &commandsc);
        run_pipe(commands, commandsc);
    }
    else if(is_cd(line)){///Implement this function
        parse_command(line, args, &argsc);
        run_cd(args, argsc, lwd); ///Implement this function
    }
    else if(is_redirection(line)){
        ///Command with redirection
        parse_command(line, args, &argsc);
        launch_program_with_redirection(args, argsc);
        reap();
    }
    else ///Basic command
    {
        parse_command(line, args, &argsc);
        launch_program(args, argsc);
        reap();
    }
}

// TODO
// add a redirection function to not repeat code x 
//update main
// test
