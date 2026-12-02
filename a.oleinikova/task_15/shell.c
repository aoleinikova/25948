#include <sys/types.h> // системне типы данных
#include <stdio.h> //
#include <stdlib.h>
#include <unistd.h> // ситемные вызовы
#include <fcntl.h>
#include <sys/wait.h> // завершение процессов
#include "shell.h"

char *infile, *outfile, *appfile;
// < --откуда читать
// > -- куда писать 
// >> -- куда дописывать конец
struct command cmds[MAXCMDS]; // структура из shell.h
char bkgrnd; // флаг фоового режима (если &)

int main(int argc, char *argv[]){
    register int i; //счетчик хранить в регистре
    char line[1024]; // буфер для строки  
    int ncmds; // кол во команл в строке
    char prompt[50]; // вывод пользовател
    pid_t pid;
    int status;
    int fd;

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
        for (i = 0; i < ncmds; i++) { //перевобор команд
            pid = fork(); //создание провецса
            if (pid < 0){ //ошибака в создании процесса
                perror("fork");
                continue;
            }

            if (pid == 0){ // ребенок
                //подмена страндатрного ввода на файлы 
                //через дескрипторы
                if (i == 0 && infile != NULL){
                    fd = open(infile, O_RDONLY);
                    if (fd < 0) {
                        perror(infile);
                        _exit(1);
                    }
                    if (dup2(fd, STDIN_FILENO) < 0) {
                        perror("dup2");
                        _exit(1);
                    }
                    close(fd);
                }
                // fаналогично в выводом
                if (i == ncmds - 1 && outfile != NULL){
                    fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (fd < 0) {
                        perror(outfile);
                        _exit(1);
                    }
                    if (dup2(fd, STDOUT_FILENO) < 0) {
                        perror("dup2");
                        _exit(1);
                    }
                    close(fd);
                }
                // аналогично если нужно дописывать вконце
                if (i == ncmds - 1 && appfile != NULL) {
                    fd = open(appfile, O_WRONLY | O_CREAT | O_APPEND, 0644);
                    if (fd < 0) {
                        perror(appfile);
                        _exit(1);
                    }
                    if (dup2(fd, STDOUT_FILENO) < 0) {
                        perror("dup2");
                        _exit(1);
                    }
                    close(fd);
                }
                //превращенеи в целевую программу
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            } 
            
            else{ //родитель
                if (bkgrnd != 0){ //фоновый режим
                    printf("[%d]\n", pid);
                } 
                else {
                    if (waitpid(pid, &status, 0) < 0) {// ждем ребенка
                        perror("waitpid");
                    } 
                    else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                        fprintf(stderr, "Command exited with status %d\n", WEXITSTATUS(status));
                    }//закончилась сама
                    else if (WIFSIGNALED(status)) {
                        fprintf(stderr, "Command terminated by signal\n");
                    }//ребека убили
                }
            }
        }

    } 
    return 0;
}
