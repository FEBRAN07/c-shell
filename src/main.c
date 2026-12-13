#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef DEBUG
#define DEBUG_PRINT(...)                                                       \
    do {                                                                       \
        fprintf(stderr, "[%s:%d] ", __FILE__, __LINE__);                       \
        fprintf(stderr, __VA_ARGS__);                                          \
    } while (0)
#else
#define DEBUG_PRINT(...) ((void)0)
#endif
#define STR_ARRAY_INIT_CAPACITY 16

typedef struct {
    char **data;
    size_t size;
    size_t capacity;
} str_array_t;

str_array_t *str_array_init() {
    str_array_t *array = malloc(sizeof(str_array_t));
    if (!array)
        return NULL;
    array->data = malloc(sizeof(*array->data) * STR_ARRAY_INIT_CAPACITY);
    if (!array->data) {
        free(array);
        return NULL;
    }
    array->capacity = STR_ARRAY_INIT_CAPACITY;
    array->size = 0;
    array->data[array->size] = NULL;
    return array;
}

bool str_array_append(str_array_t *array, const char *str) {
    if (array->size + 1 >= array->capacity) {
        char **temp =
            realloc(array->data, (array->capacity * 2) * sizeof(*array->data));
        if (!temp)
            return false;
        array->data = temp;
        array->capacity *= 2;
    }
    size_t len = strlen(str);
    char *copy = malloc(len + 1);
    if (!copy)
        return false;
    memcpy(copy, str, len + 1);
    array->data[array->size++] = copy;
    array->data[array->size] = NULL;
    return true;
}

void str_array_free(str_array_t *array) {
    if (!array)
        return;
    for (size_t i = 0; i < array->size; i++) {
        free(array->data[i]);
    }
    free(array->data);
    free(array);
}

str_array_t *tokenizer(char *input) {
    if (!input) {
        return NULL;
    }
    str_array_t *tokens = str_array_init();
    if (!tokens) {
        fprintf(stderr, "[tokenizer] ERROR: Could not allocate tokens array\n");
        return NULL;
    }

    char *token = strtok(input, "\t\n ");
    while (token) {
        bool ret = str_array_append(tokens, token);
        if (!ret) {
            fprintf(stderr,
                    "[tokenizer] ERROR: Could not append token to array\n");
            str_array_free(tokens);
            return NULL;
        }
        token = strtok(NULL, "\t\n ");
    }

    return tokens;
}

bool launch_process(char **args) {
    pid_t pid = fork();
    if (pid == -1) {
        perror("[launch_processes] ERROR: fork");
        return false;
    } else if (pid == 0) {
        if (execvp(args[0], args) == -1) {
            perror("[launch_processes] ERROR: execvp");
            _exit(EXIT_FAILURE);
        }
    } else {
        while (true) {
            int status;
            pid_t wpid = waitpid(pid, &status, 0);
            if (wpid == -1) {
                if (errno == EINTR) {
                    continue;
                } else {
                    perror("[launch_processes] ERROR: waitpid");
                    return false;
                }
            } else {
                if (WIFEXITED(status)) {
                    DEBUG_PRINT("[launch_processes] Child exit status: %d\n",
                                WEXITSTATUS(status));
                } else if (WIFSIGNALED(status)) {
                    DEBUG_PRINT(
                        "[launch_processes] Child terminating signal: %d\n",
                        WTERMSIG(status));
                }
            }
            break;
        }
    }

    return true;
}

void cd(char **args) {
    if (!args[1]) {
        fprintf(stderr, "ERROR: Expected argument to \"cd\"\n");
        return;
    }
    if (args[2]) {
        fprintf(stderr, "ERROR: Too many arguments to \"cd\"\n");
        return;
    }
    if (chdir(args[1]) == -1) {
        perror("[cd] ERROR: chdir");
    }
}

bool execute(char **args) {
    if (!args) {
        DEBUG_PRINT("[execute] ERROR: empty args\n");
        return false;
    }

    const char *command = args[0];
    if (!command) {
        DEBUG_PRINT("[execute] ERROR: NULL pointer in args");
        return false;
    }
    if (strcmp(command, "cd") == 0) {
        cd(args);
    } else if (strcmp(command, "exit") == 0) {
        if (args[1]) {
            fprintf(stderr, "ERROR: Too many arguments for exit\n");
            return false;
        } else {
            return true;
        }
    } else {
        bool ret = launch_process(args);
        if (!ret)
            DEBUG_PRINT("[execute] ERROR: Could not launch processes\n");
    }

    return false;
}

int main(void) {
    char *buf = NULL;
    size_t size = 0;
    int exit = EXIT_SUCCESS;

    while (true) {
        printf("> ");
        ssize_t read = getline(&buf, &size, stdin);
        if (read == -1) {
            if (feof(stdin)) {
                DEBUG_PRINT("\nEnd of file reached. Exiting...\n");
                break;
            } else if (ferror(stdin)) {
                perror("ERROR: getline");
                exit = EXIT_FAILURE;
                break;
            }
        } else {
            DEBUG_PRINT("Printing buffer: %s", buf);
            str_array_t *tokens = tokenizer(buf);
            if (!tokens) {
                fprintf(stderr,
                        "ERROR: Could not allocate memory within tokenizer\n");
            } else if (tokens->size == 0) {
                DEBUG_PRINT("Empty tokens array\n");
                str_array_free(tokens);
            } else {
                DEBUG_PRINT("Printing tokens:\n");
                for (size_t i = 0; i < tokens->size; i++) {
                    DEBUG_PRINT("token %zu (len: %zu): %s\n", i,
                                strlen(tokens->data[i]), tokens->data[i]);
                }
                DEBUG_PRINT("Executing...\n");
                bool should_exit = execute(tokens->data);
                str_array_free(tokens);
                if (should_exit)
                    break;
            }
        }
    }

    free(buf);

    return exit;
}
