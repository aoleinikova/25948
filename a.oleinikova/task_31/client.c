#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>

#define SOCKET_PATH "./socket"
#define NAME_SIZE 64 // ! максимальная длина имени клиента

static int connect_to_server(void);
static int write_all(int fd, const char *buf, size_t len);
static void send_messages(int sock_fd, const char *name); // ! добавлен параметр name

int main(void) {
    signal(SIGPIPE, SIG_IGN);

    // ! чтение имени клиента из терминала перед подключением
    char name[NAME_SIZE];
    printf("Введите имя клиента: ");
    fflush(stdout);
    if (fgets(name, sizeof(name), stdin) == NULL) {
        return EXIT_FAILURE;
    }
    name[strcspn(name, "\n")] = '\0'; // ! убираем перенос строки из имени
    if (name == '\0') {
        strcpy(name, "Client"); // ! имя по умолчанию, если нажали просто Enter
    }

    int sock_fd = connect_to_server();
    if (sock_fd == -1) {
        return EXIT_FAILURE;
    }

    printf("Подключено к серверу. Отправка сообщений...\n");
    send_messages(sock_fd, name); // ! передаем имя в функцию отправки

    printf("[CLIENT] Все сообщения отправлены. Закрытие соединения...\n");
    close(sock_fd);

    return EXIT_SUCCESS;
}

static int connect_to_server(void) {
    int sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);//слздать сокет
    if (sock_fd == -1) {
        perror("socket");
        return -1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(sock_fd);
        return -1;
    }

    return sock_fd;
}

static int write_all(int fd, const char *buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t written = write(fd, buf + total, len - total);
        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        total += (size_t)written;
    }
    return 0;
}

static void send_messages(int sock_fd, const char *name) {
    const char *messages[] = {
        "Hello World!\n",
        "This is a Test Message!!!\n",
        "Unix domain sockets are awesome.\n"
    };
    size_t count = sizeof(messages) / sizeof(messages);
    char packet[256]; // ! буфер для склейки имени клиента и заготовленного сообщения

    for (size_t i = 0; i < count; i++) {
        snprintf(packet, sizeof(packet), "[%s] %s", name, messages[i]); // ! подписываем сообщение именем
        printf("[CLIENT] Отправляю: %s", packet); // ! выводим подписанное сообщение
        if (write_all(sock_fd, packet, strlen(packet)) == -1) { // ! отправляем подписанную строку
            if (errno == EPIPE) {//сервер закрыл свой конец соеденения
                fprintf(stderr, "[CLIENT] Сервер разорвал соединение.\n");
            } 
            else {
                perror("write");
            }
            break;
        }
        usleep(100000); // ! небольшая пауза (0.1 сек), чтобы сообщения от двух клиентов успели перемешаться
    }
}
