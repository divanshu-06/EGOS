#include "app.h"
#include <string.h>

char buf[BLOCK_SIZE];

int main(int argc,char **argv){
    if(argc<2){
        INFO("Usage: wcl [FILE1] [FILE2]...");
        return -1;
    }
    
    int total_lines=0;
    
     //Process each file argument independently
    for(int arg_idx=1;arg_idx<argc;arg_idx++){
        char *filename=argv[arg_idx];
        int file_ino=dir_lookup(workdir_ino,filename);
        // if file does not exist
        if(file_ino<0){
            printf("wcl: cannot access '%s': No such file\n\r",filename);
            continue;}
        
        int block_num=0;
        int continue_reading=1;
        //if last line without a trailing \n
        int last_char=1;
        int has_data=0;
        //Read file block by block until EOF
        while (continue_reading){
            memset(buf,0,BLOCK_SIZE);
            
            uint offset=block_num;
            //read one block from file
            int result=file_read(file_ino,offset,buf);
            if(result<0) break;
            
            int block_has_data=0;
            for (int i=0;i<BLOCK_SIZE;i++){
                if(buf[i]!='\0'){
                    block_has_data=1;//Entire block is zero
                    break;
                }}

            if(!block_has_data)
                break;
            
            for(int i=0;i<BLOCK_SIZE;i++){
                if(buf[i]=='\0'){
                    continue_reading=0;
                    break;
                }
                
                has_data=1;
                if(buf[i]=='\n'){
                    total_lines++;
                    last_char=1;
                } 
                else{
                    last_char=0;
                }}
            block_num++;
        }

        if(has_data && !last_char){
            total_lines++;
        }}
    
    printf("%d\n",total_lines);
    return 0;
}
