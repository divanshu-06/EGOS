#include "app.h"
#include <string.h>

#define MAX_LINE_LENGTH 4000

// Global buffers to avoid stack overflow
char buf[BLOCK_SIZE];
char line[MAX_LINE_LENGTH];
char pattern[MAX_LINE_LENGTH];

int main(int argc,char**argv){
    if(argc<3){
        INFO("Usage: grep [PATTERN] [FILE]");
        return -1;}

    int filename_idx=-1;

    
    // Check ifthe first character of the first arg is a quote
    if(argv[1][0]=='"'){
// copy first arg without quote
        strcpy(pattern,argv[1]+1);
        
        // if " ends in this arg
        int len=strlen(pattern);
        if(len>0 && pattern[len-1]=='"'){
            // Remove trailing quote.
            pattern[len-1]='\0';
            filename_idx=2; //File is the next arg
        }
        else{
            // if no ending quote in first arg
            for(int i=2;i<argc;i++){
                // Prevent buffer overflow
                if(strlen(pattern)+strlen(argv[i])+2>=MAX_LINE_LENGTH){
                    printf("grep: Pattern too long\n");
                    return -1;}

                //Add a space between words
                strcat(pattern," ");
                strcat(pattern,argv[i]);

                // Check if this argument ends with a quote
                int arg_len=strlen(argv[i]);
                if(arg_len>0 && argv[i][arg_len-1]=='"'){
                    // if yes
                    // Remove the quote from end
                    pattern[strlen(pattern)-1]='\0';
                    
                    //The file is the argument AFTER this one
                    filename_idx=i+1;
                    break;
                }
            }
        }
    } 
    else{
        //if no quotes used
        strcpy(pattern,argv[1]);
        filename_idx=2;
        }


    if(filename_idx==-1 || filename_idx>=argc){
        printf("grep: Error Missing closing quote or missing filename\n");
        return -1;}

    char *filename=argv[filename_idx];


    int file_ino=dir_lookup(workdir_ino,filename);
    if(file_ino<0){
        printf("grep: %s: No such file\n",filename);
        return -1;
    }
    int block_num=0;
    int line_pos=0;
    int continue_reading=1;

    while(continue_reading){
        memset(buf,0,BLOCK_SIZE);

        if(file_read(file_ino,block_num,buf)<0){
            printf("grep: Error reading file block %d\n",block_num);
            return -1;}

        int block_has_null=0;

        for (int i=0;i<BLOCK_SIZE;i++){
            char c=buf[i];
            if(c=='\0'){
                continue_reading=0;
                block_has_null=1;
                break;}

            if(c=='\n'){
                line[line_pos]='\0';
                if(strstr(line,pattern)!=NULL){
                    printf("%s\n\r",line);}
                line_pos=0;
            } else if(c!='\r'){
                if(line_pos<MAX_LINE_LENGTH-1){
                    line[line_pos++]=c;
                }}
           }

        if(continue_reading && !block_has_null){
            block_num++;
        } 
        else{
            continue_reading=0;
        }
    }

    //In last line if no newline at End of file
    if(line_pos>0){
        line[line_pos]='\0';
        if(strstr(line,pattern)!=NULL){
            printf("%s\n\r",line);
        }}

    return 0;
}
