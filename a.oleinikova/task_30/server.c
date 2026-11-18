#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>

#define SOCKET_PATH "./socket"
#define BUF_SIZE 1024

static int setup_server(void);//создать + открыть сокет
static void handle_client(int client_fd);//прием текста

int main(void) {
    int server_fd = setup_server();
    if (server_fd == -1) {
        return EXIT_FAILURE;
    }

    printf("Сервер запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    fflush(stdout);

    int client_fd = accept(server_fd, NULL, NULL);// дескриптор
    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    printf("Клиент подключился!\n");
    fflush(stdout);

    handle_client(client_fd);

    printf("Клиент отключился. Завершение работы сервера.\n");
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);//удление файла сокета
    

    return EXIT_SUCCESS;
}

static int setup_server(void) {
    unlink(SOCKET_PATH);//удалить прошлый сокет

    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return -1;
    }

    struct sockaddr_un addr; //стуркутруа для лок сокета
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX; //указание семейства адресов (локальный файл)
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {//привязка сокета к файлу
        perror("bind");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, 5) == -1) {//режим ожидания входящх подклбчений
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return -1;
    }

    return server_fd;
}

static void handle_client(int client_fd) {
    char buffer[BUF_SIZE];
    ssize_t bytes_read;

    while (1) {
        bytes_read = read(client_fd, buffer, sizeof(buffer));
        if (bytes_read == -1){ // сигнал ошибкаи
            if (errno == EINTR) {
                continue;
            }
            perror("read");
            break;
        }
        if (bytes_read == 0){//сигнал разрыва связи
            break;
        }

        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        if (write(STDOUT_FILENO, buffer, (size_t)bytes_read) == -1){//печать на экран сервера
            perror("write");
            break;
        }
    }
}
