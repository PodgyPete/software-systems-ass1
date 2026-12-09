    #include "s3.h"

    int main(int argc, char *argv[]){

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

        while (1) {

            read_command_line(line);
            if(is_batch(line)){
                char *commands[MAX_ARGS];
                int commandsc = 0;
                batch_tokenizer(line, commands, &commandsc);
                for(int i = 0; i < commandsc; i++){
                    char *args[MAX_ARGS];
                    int argsc;
                    run_command(commands[i], args, argsc, lwd);
                }
            }
            else{
                run_command(line, args, argsc, lwd);
            }
            
        }
    }
