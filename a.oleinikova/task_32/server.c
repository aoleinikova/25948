#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <fcntl.h> // !! добавлена библиотека для fcntl (O_NONBLOCK, O_ASYNC, F_SETOWN)
#include <signal.h>

#define SOCKET_PATH "./socket"
#define BUF_SIZE 1024
#define MAX_CLIENTS 64

static volatile sig_atomic_t running = 1;
static volatile sig_atomic_t io_ready = 0; // !! флаг того, что пришел сигнал SIGIO

static void handle_sigint(int sig);
static void handle_sigio(int sig); // !! обработчик сигнала асинхронного ввода-вывода SIGIO
static int set_async_nonblock(int fd); // !! перевод сокета в неблокирующий асинхронный режим
static int setup_server(void);//создать + открыть сокет
static void accept_new_clients(int server_fd, int *clients, int *nclients); // !! принятие всех накопившихся клиентов
static int handle_client(int client_fd);//прием текста

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

    // !! настройка обработчика сигнала SIGIO (на Solaris SIGIO == SIGPOLL)
    struct sigaction sa_io;
    memset(&sa_io, 0, sizeof(sa_io));
    sa_io.sa_handler = handle_sigio;
    sigemptyset(&sa_io.sa_mask);
    sa_io.sa_flags = 0;
    if (sigaction(SIGIO, &sa_io, NULL) == -1) {
        perror("sigaction(SIGIO)");
        return EXIT_FAILURE;
    }

    int server_fd = setup_server();
    if (server_fd == -1) {
        return EXIT_FAILURE;
    }

    // !! переводим главный сокет сервера в асинхронный неблокирующий режим
    if (set_async_nonblock(server_fd) == -1) {
        close(server_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    // !! вместо массива struct pollfd храним простой массив дескрипторов клиентов
    int clients[MAX_CLIENTS];
    int nclients = 0;

    // !! блокируем SIGIO на время проверки флага, чтобы избежать гонки перед sigsuspend
    sigset_t block_mask, empty_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGIO);
    sigprocmask(SIG_BLOCK, &block_mask, NULL);
    sigemptyset(&empty_mask);

    printf("Сервер запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    fflush(stdout);

    // !! главный цикл ожидания сигналов SIGIO вместо poll()
    while (running) {
        while (!io_ready && running) {
            sigsuspend(&empty_mask); // !! безопасно усыпляем процесс до прихода SIGIO или SIGINT
        }
        io_ready = 0; // !! сбрасываем флаг перед проверкой всех сокетов

        if (!running) {
            break;
        }

        // !! принимаем всех новых клиентов, которые успели постучаться
        accept_new_clients(server_fd, clients, &nclients);

        // !! проверяем каждого подключенного клиента (так как SIGIO не говорит, кто именно прислал данные)
        for (int i = 0; i < nclients; i++) {
            if (handle_client(clients[i]) == 0) {
                printf("Клиент отключился!\n");
                fflush(stdout);
                close(clients[i]);
                clients[i] = clients[nclients - 1];
                nclients--;
                i--;
            }
        }
    }

    for (int i = 0; i < nclients; i++) { // !! закрываем оставшихся клиентов из массива int
        close(clients[i]);
    }
    close(server_fd);
    unlink(SOCKET_PATH);//удление файла сокета

    return EXIT_SUCCESS;
}

static void handle_sigint(int sig) {
    (void)sig;
    running = 0;
}

// !! обработчик сигнала SIGIO: просто поднимает флаг готовности ввода-вывода
static void handle_sigio(int sig) {
    (void)sig;
    io_ready = 1;
}

// !! новая функция: назначает процесс владельцем сокета и включает O_NONBLOCK | O_ASYNC
static int set_async_nonblock(int fd) {
    if (fcntl(fd, F_SETOWN, getpid()) == -1) {
        perror("fcntl(F_SETOWN)");
        return -1;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        perror("fcntl(F_GETFL)");
        return -1;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK | O_ASYNC) == -1) {
        perror("fcntl(F_SETFL)");
        return -1;
    }

    return 0;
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

// !! изменено: в цикле принимаем всех клиентов до EAGAIN/EWOULDBLOCK и настраиваем каждому SIGIO
static void accept_new_clients(int server_fd, int *clients, int *nclients) {
    while (1) {
        int client_fd = accept(server_fd, NULL, NULL);// дескриптор
        if (client_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) { // !! очередь подключений пуста
                break;
            }
            if (errno != EINTR) {
                perror("accept");
            }
            break;
        }

        if (*nclients >= MAX_CLIENTS) {
            close(client_fd);
            continue;
        }

        if (set_async_nonblock(client_fd) == -1) { // !! включаем SIGIO и O_NONBLOCK для нового клиента
            close(client_fd);
            continue;
        }

        clients[*nclients] = client_fd; // !! сохраняем дескриптор в массив клиентов
        (*nclients)++;

        printf("Клиент подключился!\n");
        fflush(stdout);
    }
}

// !! изменено: читаем в цикле до тех пор, пока буфер сокета не опустеет (EAGAIN/EWOULDBLOCK)
static int handle_client(int client_fd) {
    char buffer[BUF_SIZE];
    ssize_t bytes_read;

    while (1) {
        bytes_read = read(client_fd, buffer, sizeof(buffer));
        if (bytes_read == -1){ // сигнал ошибкаи
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) { // !! все доступные данные от этого клиента прочитаны
                return 1;
            }
            perror("read");
            return 0;
        }
        if (bytes_read == 0){//сигнал разрыва связи
            return 0;
        }

        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        if (write(STDOUT_FILENO, buffer, (size_t)bytes_read) == -1){//печать на экран сервера
            perror("write");
            return 0;
        }
    }
}
