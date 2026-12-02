#include <sys/types.h> // системне типы данных
#include <stdio.h> //
#include <unistd.h> // ситемные вызовы
#include <wait.h> // завершение процессов
#include "shell.h"

char *infile, *outfile, *appfile;
// < --откуда читать
// > -- куда писать 
// >> -- куда дописывать конец
struct command cmds[MAXCMDS]; // структура из shell.h
char bkgrnd; // флаг фоового режима (если &)

main(int argc, char *argv[]){
    register int i; //счетчик хранить в регистре
    char line[1024]; // буфер для строки  
    int ncmds; // кол во команл в строке
    char prompt[50]; // вывод пользовател


    sprintf(prompt,"[%s] ", argv[0]); //приглашение к вводу


    //REPL (read-eval-print-loop)
    while (promptline(prompt, line, sizeof(line)) > 0){
        if ((ncmds = parseline(line)) <= 0) continue; // команд нет
        
        #ifdef DEBUG
        {
            for (int i = 0; i < ncmds; i++) { // перебор команд
                //перебор аргументов
                for (int j = 0; cmds[i].cmdargs[j] != (char *) NULL; j++)
                    fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",i, j, cmds[i].cmdargs[j]);
                fprintf(stderr, "cmds[%d].cmdflag = %o\n", i,
            cmds[i].cmdflag);
            }

            //задать флаги
            if (infile != NULL)
                fprintf(stderr, "infile = %s\n", infile);
            if (outfile != NULL)
                fprintf(stderr, "outfile = %s\n", outfile);
            if (appfile != NULL)
                fprintf(stderr, "appfile = %s\n", appfile);
            fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
        }
        #endif
        for (i = 0; i < ncmds; i++) {
                }

    } 
}
