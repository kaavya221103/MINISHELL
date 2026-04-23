#include "main.h"

extern char prompt[20];        // Shell prompt (e.g., "mysh>")
extern char input_string[50];  // Stores user input
extern char *ext_cmd[200];     // Array to store external commands
int status;                   // Stores child process status
pid_t c1;                     // Stores current child PID

// Extract external commands from file "external_cmd.txt"
void extract_external_commands(char **ext_cmd){

    // Open file in read-only mode
    int fd=open("external_cmd.txt",O_RDONLY);
    if(fd < 0) {
        perror("open");
        return;
    }

    char ch,buf[100];  // ch → read character, buf → store command
    int i=0,count=0;

    // Read file character by character
    while (read(fd,&ch,1)!=0)
    {
        if (ch == '\r')   // Ignore carriage return
            continue;

        // If newline → end of one command
        if(ch=='\n'){
            buf[i]='\0';

            // Allocate memory and store command
            ext_cmd[count]=malloc(strlen(buf)+1);
            strcpy(ext_cmd[count],buf);

            count++;
            i=0;
        }
        else{
            // Store characters into buffer
            buf[i]=ch;
            i++;
        }

        // Mark end of array
        ext_cmd[count] = NULL; 
    }
}

// Function to read input continuously (main shell loop)
void scan_input(char *prompt, char *input_string){
    while (1)
    {
        // Print prompt
        printf("%s",prompt);
        fflush(stdout);

        // Read input from user
        input_string[0]='\0';
        scanf("%[^\n]",input_string);
        getchar();   // Remove '\n' from buffer

        // If empty input, show prompt again
        if(input_string[0] == '\0')
            continue;

        // Handle PS1 (change prompt)
        if(strstr(input_string,"PS1")){
            if(strchr(input_string,' ')){
                printf("Invalid PS1 input -> %s\n",input_string);
            }
            else{
                char *equal = strchr(input_string,'=');
                if(equal)
                    strcpy(prompt,equal+1);   // Change prompt
                else
                    printf("Invalid PS1 format %s \n",input_string);
            }
            continue; 
        }

        // Handle job control commands
        if(!strcmp(input_string,"jobs") || !strcmp(input_string,"fg") || !strcmp(input_string,"bg")){
            signal_handler_commands(input_string);
            continue;
        }

        // Extract first word (command)
        char *cmd=get_command(input_string);

        // Determine command type
        int cmd_type=check_command_type(cmd);

        free(cmd);   // Free allocated memory

        // Built-in commands
        if(cmd_type==BUILTIN){
            execute_internal_commands(input_string);
        }

        // External commands
        else if(cmd_type==EXTERNAL){

            c1=fork();   // Create child process

            if(c1 > 0){
                // Parent waits for child
                waitpid(c1,&status,WUNTRACED);
            }
            else if(c1==0){
                // Child restores default signal behavior
                signal(SIGINT, SIG_DFL);
                signal(SIGTSTP, SIG_DFL);

                // Execute external command
                execute_external_commands(input_string);
            }
        }

        // Command not found
        else{
            printf("%s :command not found\n",input_string);
        }
    }
}

// Function to check command type: BUILTIN / EXTERNAL / NO_COMMAND
int check_command_type(char *command){

    // List of built-in commands
    char *builtins[] = {"echo", "printf", "read", "cd", "pwd", "pushd", "popd", "dirs", "let", "eval",
						"set", "unset", "export", "declare", "typeset", "readonly", "getopts", "source",
						"exit", "exec", "shopt", "caller", "true", "type", "hash", "bind", "help", NULL};

    // Check if command is built-in
    for(int i=0;builtins[i]!=NULL;i++)
        if(strcmp(command,builtins[i])==0){
            return BUILTIN;
        }

    // Check if command is external
    for(int i=0;ext_cmd[i]!=NULL;i++){
        if(strcmp(command ,ext_cmd[i])==0){
            return EXTERNAL;
        }
    }

    // If not found
    return NO_COMMAND;
}

// Extract first word (command) from input string
char *get_command(char *input_string){

    char *input=malloc(strlen(input_string)+1);  // Allocate memory
    strcpy(input,input_string);                  // Copy input

    // Find first space
    char *space=strchr(input,' ');
    if(space)
        *space='\0';   // Cut string at first space

    return input;      // Return command
}

// Execute built-in commands
void execute_internal_commands(char *input_string){

    // exit command
    if(strcmp(input_string,"exit")==0){
        exit(0);
    }

    // pwd command
    else if (strcmp(input_string,"pwd")==0){
        char buf[50];
        getcwd(buf,sizeof(buf));   // Get current directory
        printf("%s\n",buf);
    }

    // cd command
    else if(strstr(input_string,"cd")){
        chdir(input_string + 3);   // Change directory
    }

    // echo command
    else if(strstr(input_string,"echo ")){

        // echo $$
        if(strcmp(input_string,"echo $$")==0){
            printf("%d\n",getpid());   // Print shell PID
        }

        // echo $SHELL
        else if(strcmp(input_string,"echo $SHELL")==0){
            char buf[50];
            getcwd(buf,sizeof(buf));
            printf("%s\n",buf);
        }

        // echo $?
        else if(strcmp(input_string,"echo $?")==0){
            if(WIFEXITED(status))
                printf("Exited normally with status -> %d\n",WEXITSTATUS(status));
            else 
                printf("Exited abnormally with status -> %d\n",status);
        }

        // Normal echo
        else{
            char buf[50];
            char *space = strchr(input_string, ' ');
            strcpy(buf,space+1);
            printf("%s\n",buf);
        }
    }

    // clear command
    else if(strcmp(input_string,"clear")==0){
        system("clear");
    }
}

// Execute external commands
void execute_external_commands(char *input_string)
{
    char temp[50];
    strcpy(temp,input_string);   // Copy input

    char *args[30];
    int i=0,flag=0;

    // Split input into arguments
    char *token = strtok(temp, " ");
    while (token != NULL)
    {
        args[i] = token;
        i++;
        token = strtok(NULL, " ");
    }

    args[i] = NULL;  // End of arguments
    int argc = i;

    // Check if pipe exists
    i=0;
    while(args[i]){ 
        if(strcmp(args[i],"|")==0){
            flag=1;   // Pipe found
            break;
        }
        i++;
    }

    // If pipe exists → call pipe function
    if(flag){
        n_pipe(argc,args);
    }
    else{
        // Execute command normally
        execvp(args[0], args);

        // If exec fails
        perror("exec failed");
        exit(1);
    }
}
