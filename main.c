#define _POSIX_C_SOURCE 199309L

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    char *characters;
    size_t len;
    size_t head_idx;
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

void render(char *grid, struct winsize w) {
    for (int row = 0; row < w.ws_row; row++) {
        for (int col = 0; col < w.ws_col; col++) {
            putchar(grid[row * w.ws_col + col]);
        }

        if (row != w.ws_row - 1) {
            putchar('\n');
        }
    }
}

void setup_grid(char *grid, Trail *trails, struct winsize w) {
    for (size_t col = 0; col < w.ws_col; col += 2) {
        Trail trail = trails[col / 2];

        size_t head = trail.head_idx;
        size_t tail = head >= trail.len - 1 ? head - (trail.len - 1) : 0;

        size_t end = head < w.ws_row ? head : w.ws_row - 1;

        if (tail >= w.ws_row) {
            continue;
        }

        for (size_t row = tail; row <= end; row++) {
            size_t char_idx = row - (head >= trail.len - 1 ? head - (trail.len - 1) : 0);

            grid[row * w.ws_col + col] = trail.characters[char_idx];
        }
    }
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

    enter_alt_screen();

    struct winsize w;
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);

    char *grid = NULL;

    srand(time(NULL));

    Trail *trails = NULL;
    size_t n_trail;
    size_t grid_size;

    while (keep_running) {
        if (resized) {
            resized = 0;

            ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);

            if (w.ws_row == 0 || w.ws_col == 0) {
                continue;
            }

            grid_size = (size_t)w.ws_row * w.ws_col;

            char *new_grid = realloc(grid, grid_size);

            if (new_grid == NULL) {
                free(grid);
                return 1;
            }

            grid = new_grid;

            memset(grid, ' ', grid_size);

            n_trail = w.ws_col / 2;
            Trail *new_trails;
            new_trails = realloc(trails, sizeof(*trails) * n_trail);

            if (new_trails == NULL) {
                free(trails);
                free(grid);
                return 1;
            }
            trails = new_trails;

            // // Generate random trails
            for (size_t i = 0; i < n_trail; i++) {
                size_t col_len = w.ws_row;
                size_t len = rand() % (15 - 3) + 3;

                trails[i].characters = malloc(col_len * sizeof(char));
                trails[i].head_idx = rand() % w.ws_row;

                if (trails[i].characters == NULL || len > 0) {
                    // Handle allocation failure
                }

                trails[i].len = len;

                fill_col_rand(trails[i].characters, col_len);
            }
            setup_grid(grid, trails, w);
        }

        memset(grid, ' ', grid_size);
        setup_grid(grid, trails, w);

        for (size_t col = 0; col < n_trail; col++) {
            if (trails[col].head_idx < w.ws_row) {
                trails[col].head_idx++;
            }
        }

        // Render
        render(grid, w);

        fflush(stdout);

        if (keep_running && !resized) {
            nanosleep(&(struct timespec){.tv_nsec = 1e8}, NULL);
        }
        printf("\033[0;0H");
    }

    free(grid);
    for (size_t i = 0; i < n_trail; i++) {
        free(trails[i].characters);
    }
    free(trails);
    exit_alt_screen();
    return 0;
}
