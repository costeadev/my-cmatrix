#define _POSIX_C_SOURCE 199309L

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define TRAIL_LEN_MIN 3
#define TRAIL_LEN_MAX 15

typedef struct {
    char *characters;
    size_t len;
    size_t head_idx;
    int active;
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
            char c = grid[row * w.ws_col + col];

            if (row + 1 < w.ws_row && grid[(row + 1) * w.ws_col + col] == ' ') {
                printf("\033[37m"); // White
            } else {
                printf("\033[38;5;82m"); // Hacker green
            }

            putchar(c);
        }

        if (row != w.ws_row - 1) {
            putchar('\n');
        }
    }
}

void setup_grid(char *grid, Trail *trails, struct winsize w) {
    for (size_t col = 0; col < w.ws_col - 1; col += 2) {
        for (size_t i = 0; i < 2; i++) {
            Trail trail = trails[col / 2 * (i + 1)];

            size_t start = (trail.head_idx < trail.len) ? 0 : trail.head_idx - trail.len + 1;

            size_t end = (trail.head_idx <= w.ws_row) ? trail.head_idx : w.ws_row;

            for (size_t row = start; row < end; row++) {
                grid[row * w.ws_col + col] = trail.characters[row];
            }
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
    size_t trails_per_row = w.ws_col / 2;
    size_t grid_size = (size_t)w.ws_row * w.ws_col;
    size_t trails_per_col = 2;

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

            trails_per_row = w.ws_col / 2;
            Trail *new_trails;
            new_trails = realloc(trails, sizeof(*trails) * trails_per_row * trails_per_col);

            if (new_trails == NULL) {
                free(trails);
                free(grid);
                return 1;
            }
            trails = new_trails;

            // // Generate random trails
            for (size_t i = 0; i < trails_per_col * trails_per_row; i++) {
                size_t col_len = w.ws_row;
                size_t len = rand() % (TRAIL_LEN_MAX - TRAIL_LEN_MIN + 1) + TRAIL_LEN_MIN;

                trails[i].characters = malloc(col_len * sizeof(char));
                trails[i].head_idx = rand() % w.ws_row - 1;

                if (trails[i].characters == NULL || len > 0) {
                    // Handle allocation failure
                }

                trails[i].len = len;
                fill_col_rand(trails[i].characters, col_len);

                trails[i].active = 0;
            }
        }

        memset(grid, ' ', grid_size);
        setup_grid(grid, trails, w);

        for (size_t i = 0; i < trails_per_row * trails_per_col; i++) {
            if (trails[i].head_idx >= w.ws_row + trails[i].len) {
                trails[i].active = 0;
                trails[i].head_idx = 0;
                trails[i].len = rand() % (TRAIL_LEN_MAX - TRAIL_LEN_MIN + 1) + TRAIL_LEN_MIN;

                fill_col_rand(trails[i].characters, w.ws_row);
            } else if (trails[i].active) {
                trails[i].head_idx++;
            } else {
                // Activate in a 1/7 probability
                int random = rand() % 7;
                if (random == 0) {
                    trails[i].active = 1;
                }
            }
        }

        // Render
        render(grid, w);

        fflush(stdout);

        if (keep_running && !resized) {
            nanosleep(&(struct timespec){.tv_nsec = 5e7}, NULL);
        }

        printf("\033[0;0H");
    }

    free(grid);
    for (size_t i = 0; i < trails_per_row * trails_per_col; i++) {
        free(trails[i].characters);
    }
    free(trails);
    exit_alt_screen();
    return 0;
}
