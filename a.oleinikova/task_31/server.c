#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <poll.h> // ! добавлена библиотека для poll()
#include <signal.h> // ! добавлена библиотека для обработки Ctrl+C

#define SOCKET_PATH "./socket"
#define BUF_SIZE 1024
#define MAX_CLIENTS 64 // ! максимальное число одновременных клиентов

static volatile sig_atomic_t running = 1; // ! флаг работы бесконечного цикла сервера

static void handle_sigint(int sig); // ! прототип обработчика Ctrl+C для корректного удаления сокета
static int setup_server(void);//создать + открыть сокет
static void accept_new_client(int server_fd, struct pollfd *fds, nfds_t *nfds); // ! функция принятия нового клиента в массив poll
static int handle_client(int client_fd);//прием текста // ! тип изменен на int (0 — клиент ушел, 1 — активен)

int main(void) {
    // ! настройка перехвата Ctrl+C, чтобы сервер перед выходом успел удалить файл ./socket
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

    int server_fd = setup_server();
    if (server_fd == -1) {
        return EXIT_FAILURE;
    }

    // ! массив отслеживаемых дескрипторов: под индексом [0] всегда стоит главный сокет сервера
    struct pollfd fds[MAX_CLIENTS + 1];
    fds[0].fd = server_fd;
    fds[0].events = POLLIN;
    nfds_t nfds = 1;

    printf("Сервер запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    fflush(stdout);

    // ! основной цикл мультиплексирования вместо одиночного accept()
    while (running) {
        int ready = poll(fds, nfds, -1); // ! ждем событие на любом из сокетов
        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }

        // ! если пришло событие на главный сокет — подключаем нового клиента
        if (fds[0].revents & POLLIN) {
            accept_new_client(server_fd, fds, &nfds);
        }

        // ! проверяем всех уже подключенных клиентов (начиная с индекса 1)
        for (nfds_t i = 1; i < nfds; i++) {
            if (fds[i].revents & (POLLIN | POLLHUP | POLLERR)) {
                if (handle_client(fds[i].fd) == 0) { // ! если клиент отключился
                    printf("Клиент отключился!\n");
                    fflush(stdout);
                    close(fds[i].fd);
                    fds[i] = fds[nfds - 1]; // ! заменяем ушедшего клиента последним из списка
                    nfds--;
                    i--; // ! сдвигаем индекс назад, чтобы проверить перемещенный элемент
                }
            }
        }
    }

    // ! закрываем всех оставшихся клиентов при остановке сервера
    for (nfds_t i = 1; i < nfds; i++) {
        close(fds[i].fd);
    }
    close(server_fd);
    unlink(SOCKET_PATH);//удление файла сокета

    return EXIT_SUCCESS;
}

// ! обработчик Ctrl+C для плавного выхода из while (running)
static void handle_sigint(int sig) {
    (void)sig;
    running = 0;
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

// ! новая функция: вызов accept() перенесен сюда и добавляет клиента в массив fds
static void accept_new_client(int server_fd, struct pollfd *fds, nfds_t *nfds) {
    int client_fd = accept(server_fd, NULL, NULL);// дескриптор
    if (client_fd == -1) {
        if (errno != EINTR) {
            perror("accept");
        }
        return;
    }

    if (*nfds >= MAX_CLIENTS + 1) {
        close(client_fd);
        return;
    }

    fds[*nfds].fd = client_fd;
    fds[*nfds].events = POLLIN;
    (*nfds)++;

    printf("Клиент подключился!\n");
    fflush(stdout);
}

// ! изменено: убран бесконечный цикл, функция читает одну порцию данных и возвращает 1 (жив) или 0 (отключился)
static int handle_client(int client_fd) {
    char buffer[BUF_SIZE];
    ssize_t bytes_read;

    while (1) {
        bytes_read = read(client_fd, buffer, sizeof(buffer));
        if (bytes_read == -1){ // сигнал ошибкаи
            if (errno == EINTR) {
                continue;
            }
            perror("read");
            return 0; // ! вместо break возвращаем 0
        }
        if (bytes_read == 0){//сигнал разрыва связи
            return 0; // ! вместо break возвращаем 0
        }

        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        if (write(STDOUT_FILENO, buffer, (size_t)bytes_read) == -1){//печать на экран сервера
            perror("write");
            return 0; // ! вместо break возвращаем 0
        }
        return 1; // ! порция прочитана, возвращаем управление в poll() к остальным клиентам
    }
}
