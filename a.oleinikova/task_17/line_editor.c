#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>

#define MAX_LINE 40
#define BUF_SIZE 4096

static struct termios orig;
static int last_lines = 0;

static int z_flag = 0;
static int z_pos = 0;

static void raw_mode(void);
static void not_raw_mode(void);
static void redraw(const char *buf, int pos);
static void del_one(int *pos);
static void clear_line(int *pos);
static void del_last_w(const char *buf, int *pos);
static void return_last_w(int *pos);

int main(void) {
    raw_mode();

    char buffer[BUF_SIZE];
    int pos = 0;
    char c;

    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 4 && pos == 0) {
            break;
        }
        else if (c == 3) {
            break;
        }
        else if (c == orig.c_cc[VERASE] || c == 127 || c == 8) {
            del_one(&pos);
            z_flag = 0;
        }
        else if (c == orig.c_cc[VKILL]) {
            clear_line(&pos);
            z_flag = 0;
        }
        else if (c == 23) {
            del_last_w(buffer, &pos);
        }
        else if (c == 26) {
            if (z_flag) {
                return_last_w(&pos);
            } else {
                putchar('\a');
            }
        }
        else if (c == '\n' || c == '\r') {
            putchar('\n');
            fflush(stdout);
            pos = 0;
            last_lines = 0;
            z_flag = 0;
            z_pos = 0;
            continue;
        }
        else if (isprint((unsigned char)c)) {
            if (pos < BUF_SIZE - 1) {
                buffer[pos++] = c;
                z_flag = 0;
            } else {
                putchar('\a');
            }
        }
        else {
            putchar('\a');
        }

        redraw(buffer, pos);
    }

    printf("\nExiting...\n");
    return 0;
}

static void not_raw_mode(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig);
}

static void raw_mode(void) {
    if (tcgetattr(STDIN_FILENO, &orig) == -1) {
        perror("tcgetattr");
        exit(1);
    }
    struct termios raw = orig;
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN]  = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }

    atexit(not_raw_mode);
}

static void del_one(int *pos) {
    if (*pos > 0) {
        (*pos)--;
    }
}

static void clear_line(int *pos) {
    *pos = 0;
}

static void del_last_w(const char *buf, int *pos) {
    if (*pos == 0) {
        return;
    }
    z_flag = 1;
    z_pos = 0;
    while (*pos > 0 && isspace((unsigned char)buf[*pos - 1])) {
        z_pos++;
        (*pos)--;
    }
    while (*pos > 0 && !isspace((unsigned char)buf[*pos - 1])) {
        (*pos)--;
        z_pos++;
    }
}

static void return_last_w(int *pos) {
    if (z_flag) {
        (*pos) += z_pos;
        z_flag = 0;
        z_pos = 0;
    }
}

static void redraw(const char *buf, int pos) {
    printf("\r\033[K");
    for (int line = 0; line < last_lines; line++) {
        printf("\033[A\r\033[K");
    }

    int col = 0;
    int lines = 0;
    int i = 0;

    while (i < pos) {
        int start = i;
        while (i < pos && !isspace((unsigned char)buf[i])) {
            i++;
        }
        int word_len = i - start;

        if (col > 0 && col + word_len > MAX_LINE) {
            printf("\n\033[K");
            col = 0;
            lines++;
        }

        for (int k = start; k < i; k++) {
            if (col >= MAX_LINE) {
                printf("\n\033[K");
                col = 0;
                lines++;
            }
            putchar(buf[k]);
            col++;
        }

        while (i < pos && isspace((unsigned char)buf[i])) {
            if (col >= MAX_LINE) {
                printf("\n\033[K");
                col = 0;
                lines++;
            }
            putchar(buf[i]);
            col++;
            i++;
        }
    }

    last_lines = lines;
    fflush(stdout);
}
