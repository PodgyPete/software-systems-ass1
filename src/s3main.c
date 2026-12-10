#include "s3.h"

//define path
char s3_path[PATH_MAX];

int main(int argc, char *argv[]){
    //fall back to argv[0] if found via PATH
    if (realpath(argv[0], s3_path) == NULL) {
        strncpy(s3_path, argv[0], PATH_MAX - 1);
        s3_path[PATH_MAX - 1] = '\0';
    }
    ///Stores the command line input
    char line[MAX_LINE];

    ///The last (previous) working directory 
    char lwd[MAX_PROMPT_LEN-6]; 

    init_lwd(lwd);///Implement this function: initializes lwd with the cwd (using getcwd)

    //Stores pointers to command arguments.
    ///The first element of the array is the command name.
    char *args[MAX_ARGS];

    ///Stores the number of arguments
    int argsc;
    if (argc > 1) {
        strncpy(line, argv[1], MAX_LINE - 1);
        line[MAX_LINE - 1] = '\0';
        run_command(line, args, argsc, lwd);
        return 0;
    }
    else {
        while (1) {
            read_command_line(line);
            run_command(line, args, argsc, lwd);
        }
    }
    

    return 0;
}