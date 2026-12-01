
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <string.h>
#include <errno.h>
#include <spawn.h>
#define ITERATIONS 100
extern char **environ;

int record_time(char *method, int memory_size, double elapsed) {
    char *path = getenv("PROCESS_LOG");
    if (path == NULL) {
        return 0;
    }
    FILE *log = fopen(path, "a");
    if (log == NULL) {
        perror("log file");
        return 1;
    }
    if (fprintf(log, "%s,%d,%.6f\n",
                method, memory_size, elapsed) < 0) {
        perror("fprintf");
        fclose(log);
        return 1;
    }
    if (fclose(log) == EOF) {
        perror("fclose");
        return 1;
    }
    return 0;
}

int fork_exec(int memory_size) {
    struct timespec start, end;
    pid_t pid;
    int status;
    pid_t result;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        pid = fork();
        if (pid == -1) {
            perror("fork");
            return 1;
        }
        if (pid == 0) {
            execl("/bin/true", "true", (char *)NULL);
            _exit(127);
        }
        do {
            result = waitpid(pid, &status, 0);
        } while (result == -1 && errno == EINTR);
        if (result == -1) {
            perror("waitpid");
            return 1;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            printf("Child process failed\n");
            return 1;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;
    printf("Process creation (fork + exec)\n");
    printf("Parent memory: %d MiB\n", memory_size);
    printf("Process creations: %d\n", ITERATIONS);
    printf("Total execution time: %.6f ms\n", elapsed);
    printf("Average per process: %.6f ms\n",
           elapsed / ITERATIONS);
    return record_time("fork", memory_size, elapsed);
}

int vfork_exec(int memory_size) {
    struct timespec start, end;
    pid_t pid;
    int status;
    pid_t result;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        pid = vfork();
        if (pid == -1) {
            perror("vfork");
            return 1;
        }
        if (pid == 0) {
            execl("/bin/true", "true", (char *)NULL);
            _exit(127);
        }
        do {
            result = waitpid(pid, &status, 0);
        } while (result == -1 && errno == EINTR);
        if (result == -1) {
            perror("waitpid");
            return 1;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            printf("Child process failed\n");
            return 1;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;
    printf("Process creation (vfork + exec)\n");
    printf("Parent memory: %d MiB\n", memory_size);
    printf("Process creations: %d\n", ITERATIONS);
    printf("Total execution time: %.6f ms\n", elapsed);
    printf("Average per process: %.6f ms\n",
           elapsed / ITERATIONS);
    return record_time("vfork", memory_size, elapsed);
}


int spawn_exec(int memory_size) {
    struct timespec start, end;
    pid_t pid;
    int status;
    pid_t result;
    int spawn_result;
    char *args[] = {"true", NULL};
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (int i = 0; i < ITERATIONS; i++) {
        spawn_result = posix_spawn(&pid, "/bin/true", NULL, NULL, args, environ);
        if (spawn_result != 0) {
            errno = spawn_result;
            perror("posix_spawn");
            return 1;
        }
        do {
            result = waitpid(pid, &status, 0);
        } while (result == -1 && errno == EINTR);
        if (result == -1) {
            perror("waitpid");
            return 1;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            printf("Child process failed\n");
            return 1;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;
    printf("Process creation (posix_spawn)\n");
    printf("Parent memory: %d MiB\n", memory_size);
    printf("Process creations: %d\n", ITERATIONS);
    printf("Total execution time: %.6f ms\n", elapsed);
    printf("Average per process: %.6f ms\n",
           elapsed / ITERATIONS);
    return record_time("spawn", memory_size, elapsed);
}

int main(int argc, char *argv[]) {
    int memory_size;
    int result;
    size_t bytes;
    volatile char *memory = NULL;
    if (argc != 3) {
        printf("Usage: process_creation method memory_size\n");
        return 1;
    }
    if (strcmp(argv[2], "0") != 0 &&
        strcmp(argv[2], "10") != 0 &&
        strcmp(argv[2], "100") != 0) {
        printf("Memory size must be 0, 10, or 100\n");
        return 1;
    }
    memory_size = atoi(argv[2]);
    bytes = (size_t)memory_size * 1024 * 1024;
    if (bytes > 0) {
        memory = malloc(bytes);
        if (memory == NULL) {
            perror("malloc");
            return 1;
        }
        long page_size = sysconf(_SC_PAGESIZE);
        if (page_size <= 0) {
            printf("Unable to determine page size\n");
            free((void *)memory);
            return 1;
        }
        for (size_t i = 0; i < bytes; i += page_size) {
            memory[i] = 1;
        }
    }
    if (strcmp(argv[1], "fork") == 0) {
        result = fork_exec(memory_size);
    }
    else if (strcmp(argv[1], "vfork") == 0) {
    result = vfork_exec(memory_size);
	}
	else if (strcmp(argv[1], "spawn") == 0) {
    result = spawn_exec(memory_size);
	}	
    else {
        printf("Invalid process creation method\n");
        result = 1;
    }
    free((void *)memory);
    return result;
}

