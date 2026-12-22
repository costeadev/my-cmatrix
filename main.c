#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    char *column;
    size_t len;
    uint8_t *indexes;
} Trail;

// Global flag to safely exit the loop on Ctrl+C
volatile sig_atomic_t keep_running = 1;
volatile sig_atomic_t resized = 1;

void handle_sigint(int sig) {
    (void)sig;
    keep_running = 0;
}

void handle_sigwinch(int sig) {
    (void)sig;
    resized = 1;
}

void enter_alt_screen(void) {
    printf("\033[?1049h"); // Switch to alternate screen buffer
    printf("\033[?25l");   // Hide cursor
    fflush(stdout);
}

void exit_alt_screen(void) {
    printf("\033[?25h");   // Show cursor
    printf("\033[?1049l"); // Restore main screen buffer
    fflush(stdout);
}

void fill_col_rand(char *col, size_t len) {
    for (size_t i = 0; i < len; i++) {
        col[i] = rand() % (122 - 33) + 33;
    }
}

int main(void) {
    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);
    signal(SIGWINCH, handle_sigwinch);

    // enter_alt_screen();

    struct winsize w;
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);

    char *grid;

    srand(time(NULL));

    int count = 0;
    int calc_i = 0;
    int calc_j = 0;

    Trail *trails = malloc(0);

    while (keep_running) {
        if (resized) {
            resized = 0;

            ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);

            if (w.ws_row == 0 || w.ws_col == 0) {
                continue;
            }

            size_t new_size = (size_t)w.ws_row * w.ws_col;

            char *new_grid = realloc(grid, new_size);

            if (new_grid == NULL) {
                free(grid);
                return 1;
            }

            grid = new_grid;

            memset(grid, ' ', new_size);

            size_t n_trail = w.ws_col / 2;
            trails = realloc(trails, sizeof(trails[0]) * n_trail);
            printf("ws_col: %c, trails %zu\n", w.ws_col, n_trail);

            // // Generate random trails
            // for (size_t i = 0; i < n_trail; i++) {
            //     size_t col_len = w.ws_row;
            //     char characters[col_len];
            //     fill_col_rand(characters, col_len);
            //
            //     size_t trail_len = rand() % 10;
            //     uint8_t indexes[trail_len];
            //
            //     for (size_t i = 0; i < trail_len; i++) {
            //         indexes[i] = i;
            //     }
            //
            //     trails[i] = (Trail){characters, trail_len, indexes};
            // }
            //
            // // Setup grid
            // for (size_t row = 0; row < w.ws_row; row++) {
            //     for (size_t col = 0; col < w.ws_col; col++) {
            //         if (row <= trails[col].len && col % 2 == 0) {
            //             char c = trails->column[trails[col].indexes[row]];
            //             grid[row * w.ws_col + col] = c;
            //         }
            //     }
            // }
        }

        calc_i = count % w.ws_row;
        calc_j = count / w.ws_row;

        // Render
        for (int row = 0; row < w.ws_row; row++) {
            for (int col = 0; col < w.ws_col; col++) {
                putchar(grid[row * w.ws_col + col]);
            }

            if (row != w.ws_row - 1) {
                putchar('\n');
            }
        }

        fflush(stdout);

        count += 1;
        while (keep_running && !resized) {
            usleep(100000);
        }
        printf("\033[0;0H");
    }
    // exit_alt_screen();
    return 0;
}
