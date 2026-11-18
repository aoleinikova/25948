#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/wait.h>

#define BUF_SIZE 1024

static void child_process(int pipefd[2]);
static void parent_process(int pipefd[2]);

int main(void) {
    int pipefd[2];


    //pipe(pipefd) -- системный вызов, создающий неименованный програмный канад
    //одностороней связи работает по fifo
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return EXIT_FAILURE;
    }

    if (pid == 0){
        child_process(pipefd);
    }
    else {
        parent_process(pipefd);
    }

    return EXIT_SUCCESS;
}

static void child_process(int pipefd[2]) {
    close(pipefd[1]);//закрыть не нужный конец

    printf("[CHILD] Запущен. Ожидаю данные от родителя...\n");
    fflush(stdout);//принуительно в терминал

    char buffer[BUF_SIZE];
    ssize_t bytes_read;

    // read -- чтение данных из трубы
    while ((bytes_read = read(pipefd[0], buffer, sizeof(buffer) - 1)) > 0){
        buffer[bytes_read] = '\0';

        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        printf("[CHILD] Получено и преобразовано: %s", buffer);
        fflush(stdout);
    }

    if (bytes_read == -1) {
        perror("read");
        close(pipefd[0]);
        exit(EXIT_FAILURE);
    }

    close(pipefd[0]);
    exit(EXIT_SUCCESS);
}

static void parent_process(int pipefd[2]) {
    close(pipefd[0]);

    printf("[PARENT] Связь через канал установлена!\n");
    printf("[PARENT] Введите текст (пустая строка или Ctrl+D — выход):\n");
    fflush(stdout);

    char input[BUF_SIZE];

    while (1) {
        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\n[PARENT] Получен EOF — завершаю ввод.\n");
            break;
        }

        if (input[0] == '\n') {
            printf("[PARENT] Пустая строка — завершаю ввод.\n");
            break;
        }

        size_t len = strlen(input);
        if (write(pipefd[1], input, len) == -1) {
            perror("write");
            break;
        }
    }

    close(pipefd[1]);
    wait(NULL);

    printf("[PARENT] Потомок завершился. Родитель тоже завершает работу.\n");
}
