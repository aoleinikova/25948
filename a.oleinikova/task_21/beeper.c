#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>

static volatile sig_atomic_t beep_count = 0;
static volatile sig_atomic_t quit_flag = 0;

static void ctrl_c (int sig);
static void ctrl_sl (int sig);

int main(void) {
    struct sigaction sa_int;
    struct sigaction sa_quit;
    
    //memset -- побайтовая запись, зачистка нулями адреса, 
    //по которому мы положим ....
    memset(&sa_int, 0, sizeof(sa_int));
    sa_int.sa_handler = ctrl_c;//поммещение функции по адресу 
    sigemptyset(&sa_int.sa_mask);//откулючение блокировок
    sa_int.sa_flags = 0;//стандартное поведение по умолчанию

    if (sigaction(SIGINT, &sa_int, NULL) == -1){//SIGINT -- ctrl+c
        perror("sigaction(SIGINT)");
        return EXIT_FAILURE;
    }

    // аналогично
    memset(&sa_quit, 0, sizeof(sa_quit));
    sa_quit.sa_handler = ctrl_sl;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;

    if (sigaction(SIGQUIT, &sa_quit, NULL) == -1) {
        perror("sigaction(SIGQUIT)");
        return EXIT_FAILURE;
    }

    printf("Пищалка запущена!\n");
    printf("Нажмите Ctrl+C — будет звуковой сигнал\n");
    printf("Нажмите Ctrl+\\ — программа завершится с подсчетом сигналов\n");
    printf("Ожидаю сигналов...\n");
    fflush(stdout);

    
    while (!quit_flag) {
        pause();
    }

   
    printf("\nВсего прозвучало сигналов: %d\n", (int)beep_count);
    printf("Программа завершена по SIGQUIT\n");

    return EXIT_SUCCESS;
}

static void ctrl_c (int sig){
    (void)sig;
    ssize_t res = write(STDOUT_FILENO, "\a", 1);
    (void)res;
    beep_count++;
}


static void ctrl_sl (int sig) {
    (void)sig;
    quit_flag = 1;
}
