/* So, basicly, this is Simplefied Text Editor what means that,
 * this is text editor made to be very simple, really very simple.
 * No junk bullshit or any other motherfucking shits that other
 * dumb cunt's who use Linux larp about. This is just simple as it
 * can be. If other people like it, i don't care, that can alway's
 * fork it or fuck it off.
 */

/*
 * Simplefied Text Editor (ste) for Lavander Kernel
 * by Dragomir Pavlovic - GNU LICENCE 2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "ste.h"
#include "fs.h"

static const char *ste_skip_spaces(const char *s)
{
    while (s != NULL && (*s == ' ' || *s == '\t'))
        s++;
    return s;
}

static const char *ste_next_token(const char *s, char *out, size_t out_size)
{
    size_t n = 0;

    if (out_size == 0)
        return s;

    s = ste_skip_spaces(s);
    while (*s != '\0' && *s != ' ' && *s != '\t') {
        if (n + 1 < out_size)
            out[n++] = *s;
        s++;
    }
    out[n] = '\0';
    return s;
}

static const char *ste_base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    return (slash != NULL) ? slash + 1 : path;
}

static int ste_read_line(const char *prompt, char *out, size_t out_size)
{
    size_t len;

    printf("%s", prompt);
    fflush(stdout);

    if (fgets(out, (int)out_size, stdin) == NULL)
        return -1;

    len = strlen(out);
    while (len > 0 && (out[len - 1] == '\n' || out[len - 1] == '\r'))
        out[--len] = '\0';

    return 0;
}

static void ste_help(void)
{
    printf(" ----------------------------------------------------------\n");
    printf("  a          add a line at the end\n");
    printf("  i N        insert a line before line N\n");
    printf("  r N        replace line N\n");
    printf("  d N        delete line N\n");
    printf("  p          print the file with line numbers\n");
    printf("  w          save\n");
    printf("  wq         save and quit\n");
    printf("  q          quit without saving\n");
    printf("  h          this help\n");
    printf(" ----------------------------------------------------------\n");
}

int ste_open(const char *arg)
{
    char native[FS_MAX_PATH];
    char display[FS_MAX_PATH + 2];
    char (*lines)[STE_MAX_LINE] = NULL;
    char buffer[STE_MAX_LINE + 8];
    char text[STE_MAX_LINE];
    char token[32];
    const char *rest;
    int count = 0;
    int dirty = 0;
    int running = 1;
    int exists = 0;
    int i;
    FILE *f;

    if (fs_resolve_file(arg, native, sizeof(native),
                        display, sizeof(display), &exists) != 0) {
        return 1;
    }

    lines = (char (*)[STE_MAX_LINE])malloc((size_t)STE_MAX_LINES * STE_MAX_LINE);
    if (lines == NULL) {
        printf("[STE] Out of memory.\n");
        return 1;
    }

    if (exists) {
        f = fopen(native, "r");
        if (f == NULL) {
            printf("[STE] Cannot open file: %s\n", arg);
            free(lines);
            return 1;
        }

        while (fgets(buffer, sizeof(buffer), f) != NULL) {
            size_t len = strlen(buffer);
            int truncated = (len > 0 && buffer[len - 1] != '\n');

            while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r'))
                len--;
            buffer[len] = '\0';

            if (truncated) {
                printf("[STE] Line %d is longer than %d characters.\n",
                       count + 1, STE_MAX_LINE - 1);
                fclose(f);
                free(lines);
                return 1;
            }

            if (count >= STE_MAX_LINES) {
                printf("[STE] File has too many lines (max %d).\n", STE_MAX_LINES);
                fclose(f);
                free(lines);
                return 1;
            }

            memcpy(lines[count], buffer, len + 1);
            count++;
        }
        fclose(f);
    }

    printf(" ----------------------------------------------------------\n");
    printf(" SIMPLE TEXT EDITOR (ste) - by Dragomir Pavlovic (GPL 2.0)\n");
    printf(" FILE: %s  (%d line%s%s)\n", display, count, count == 1 ? "" : "s",
           exists ? "" : ", new file");
    printf(" Type 'h' for commands\n");
    printf(" ----------------------------------------------------------\n");

    while (running) {
        int number = 0;
        char *end_ptr = NULL;

        printf("ste:%s%s> ", ste_base_name(display), dirty ? " *" : "");
        fflush(stdout);

        if (ste_read_line("", text, sizeof(text)) != 0)
            break;

        rest = ste_next_token(text, token, sizeof(token));
        rest = ste_skip_spaces(rest);

        if (token[0] == '\0')
            continue;

        if (strcmp(token, "h") == 0 || strcmp(token, "?") == 0 ||
            strcmp(token, "help") == 0) {
            ste_help();
            continue;
        }

        if (strcmp(token, "p") == 0) {
            if (count == 0) {
                printf(" (empty file)\n");
            } else {
                for (i = 0; i < count; i++)
                    printf(" %4d | %s\n", i + 1, lines[i]);
            }
            continue;
        }

        if (strcmp(token, "q") == 0) {
            if (dirty) {
                char answer[16];
                if (ste_read_line(" Unsaved changes. Quit anyway? (y/n) ",
                                  answer, sizeof(answer)) != 0)
                    break;
                if (answer[0] != 'y' && answer[0] != 'Y')
                    continue;
            }
            running = 0;
            continue;
        }

        if (strcmp(token, "w") == 0 || strcmp(token, "wq") == 0) {
            f = fopen(native, "w");
            if (f == NULL) {
                printf("[STE] Cannot write file: %s\n", arg);
                continue;
            }

            for (i = 0; i < count; i++)
                fprintf(f, "%s\n", lines[i]);

            if (fclose(f) != 0) {
                printf("[STE] Error while saving: %s\n", arg);
                continue;
            }

            dirty = 0;
            exists = 1;
            printf("[STE] Saved %d line%s to %s\n", count,
                   count == 1 ? "" : "s", display);

            if (strcmp(token, "wq") == 0)
                running = 0;
            continue;
        }

        if (strcmp(token, "a") == 0) {
            if (count >= STE_MAX_LINES) {
                printf("[STE] Line limit reached (%d).\n", STE_MAX_LINES);
                continue;
            }
            if (ste_read_line(" text> ", text, sizeof(text)) != 0)
                break;
            memcpy(lines[count], text, strlen(text) + 1);
            count++;
            dirty = 1;
            continue;
        }

        if (strcmp(token, "i") == 0 || strcmp(token, "r") == 0 ||
            strcmp(token, "d") == 0) {
            if (*rest == '\0') {
                printf(" Usage: %s N\n", token);
                continue;
            }

            number = (int)strtol(rest, &end_ptr, 10);
            if (end_ptr == rest) {
                printf("[STE] Expected a line number.\n");
                continue;
            }

            if (strcmp(token, "d") == 0) {
                if (number < 1 || number > count) {
                    printf("[STE] No line %d (file has %d lines).\n", number, count);
                    continue;
                }
                for (i = number - 1; i < count - 1; i++)
                    memcpy(lines[i], lines[i + 1], strlen(lines[i + 1]) + 1);
                count--;
                dirty = 1;
                printf("[STE] Deleted line %d.\n", number);
                continue;
            }

            if (strcmp(token, "i") == 0) {
                if (count >= STE_MAX_LINES) {
                    printf("[STE] Line limit reached (%d).\n", STE_MAX_LINES);
                    continue;
                }
                if (number < 1 || number > count + 1) {
                    printf("[STE] Insert position must be 1..%d.\n", count + 1);
                    continue;
                }
            } else {
                if (count == 0 || number < 1 || number > count) {
                    printf("[STE] No line %d (file has %d lines).\n", number, count);
                    continue;
                }
            }

            if (ste_read_line(" text> ", text, sizeof(text)) != 0)
                break;

            if (strcmp(token, "i") == 0) {
                for (i = count; i > number - 1; i--)
                    memcpy(lines[i], lines[i - 1], strlen(lines[i - 1]) + 1);
                memcpy(lines[number - 1], text, strlen(text) + 1);
                count++;
            } else {
                memcpy(lines[number - 1], text, strlen(text) + 1);
            }

            dirty = 1;
            continue;
        }

        printf("[STE] Unknown command. Type 'h' for help.\n");
    }

    free(lines);
    return 1;
}

