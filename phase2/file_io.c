
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sendfile.h>

#define BUFFER_SIZE 4096
int record_time(char *method, char *filename, double elapsed) {
    char *path = getenv("FILE_IO_LOG");
    if (path == NULL) {
        return 0;
    }
    FILE *log = fopen(path, "a");

    if (log == NULL) {
        perror("log file");
        return 1;
    }
    if (fprintf(log, "%s,%s,%.6f\n",
                method, filename, elapsed) < 0) {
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

int unbuffered(char *filename) {
    int source, destination;
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    ssize_t bytes_written;
    struct timespec start, end;
    
    source = open(filename, O_RDONLY);
    if (source == -1) {
        perror("source");
        return 1;
    }
    destination = open("phase2/output.dat",O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (destination == -1) {
        perror("destination");
        close(source);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    while ((bytes_read = read(source, buffer, BUFFER_SIZE)) > 0) {
        bytes_written = 0;
        while (bytes_written < bytes_read) {
            ssize_t result = write(destination, buffer + bytes_written,bytes_read - bytes_written);
            if (result <= 0) {
                perror("write");
                close(source);
                close(destination);
                return 1;
            }
            bytes_written += result;
        }
    }
    
    if (bytes_read == -1) {
        perror("read");
        close(source);
        close(destination);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;

    close(source);
    close(destination);

    printf("Unbuffered I/O (read/write)\n");
    printf("File: %s\n", filename);
    printf("Execution time: %.6f ms\n", elapsed);

    return record_time("unbuffered", filename, elapsed);
}

int buffered(char *filename) {
    FILE *source, *destination;
    char buffer[BUFFER_SIZE];
    size_t bytes_read;
    struct timespec start, end;

    source = fopen(filename, "rb");
    if (source == NULL) {
        perror("source");
        return 1;
    }

    destination = fopen("phase2/output.dat", "wb");
    if (destination == NULL) {
        perror("destination");
        fclose(source);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, source)) > 0) {
        if (fwrite(buffer, 1, bytes_read, destination) != bytes_read) {
            perror("fwrite");
            fclose(source);
            fclose(destination);
            return 1;
        }
    }

    if (ferror(source)) {
        perror("fread");
        fclose(source);
        fclose(destination);
        return 1;
    }

    if (fflush(destination) == EOF) {
        perror("fflush");
        fclose(source);
        fclose(destination);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;

    fclose(source);
    fclose(destination);

    printf("Buffered I/O (fread/fwrite)\n");
    printf("File: %s\n", filename);
    printf("Execution time: %.6f ms\n", elapsed);
    return record_time("buffered", filename, elapsed);
}

int mapped(char *filename) {
    int source, destination;
    struct stat info;
    struct timespec start, end;
    char *src_map, *dest_map;
    size_t size;

    source = open(filename, O_RDONLY);
    if (source == -1) {
        perror("source");
        return 1;
    }

    destination = open("phase2/output.dat", O_CREAT | O_RDWR | O_TRUNC, 0644);
    if (destination == -1) {
        perror("destination");
        close(source);
        return 1;
    }
    if (fstat(source, &info) == -1) {
        perror("fstat");
        close(source);
        close(destination);
        return 1;
    }
    size = info.st_size;
    clock_gettime(CLOCK_MONOTONIC, &start);
    
    if (ftruncate(destination, size) == -1) {
        perror("ftruncate");
        close(source);
        close(destination);
        return 1;
    }
    
    src_map = mmap(NULL, size, PROT_READ,MAP_PRIVATE, source, 0);
    if (src_map == MAP_FAILED) {
        perror("mmap source");
        close(source);
        close(destination);
        return 1;
    }
    
    dest_map = mmap(NULL, size, PROT_READ | PROT_WRITE,MAP_SHARED, destination, 0);

    if (dest_map == MAP_FAILED) {
        perror("mmap destination");
        munmap(src_map, size);
        close(source);
        close(destination);
        return 1;
    }

    memcpy(dest_map, src_map, size);
    munmap(src_map, size);
    munmap(dest_map, size);

    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;

    close(source);
    close(destination);

    printf("Memory-mapped I/O (mmap)\n");
    printf("File: %s\n", filename);
    printf("Execution time: %.6f ms\n", elapsed);
	return record_time("mmap", filename, elapsed);
}

int zerocopy(char *filename) {
    int source, destination;
    struct stat info;
    struct timespec start, end;
    off_t offset = 0;
    ssize_t bytes_sent;

    source = open(filename, O_RDONLY);
    if (source == -1) {
        perror("source");
        return 1;
    }

    destination = open("phase2/output.dat", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (destination == -1) {
        perror("destination");
        close(source);
        return 1;
    }
    if (fstat(source, &info) == -1) {
        perror("fstat");
        close(source);
        close(destination);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    while (offset < info.st_size) {
        bytes_sent = sendfile(destination, source,
                              &offset, info.st_size - offset);

        if (bytes_sent <= 0) {
            if (bytes_sent == -1) {
                perror("sendfile");
            } else {
                printf("Unexpected end of file\n");
            }
            close(source);
            close(destination);
            return 1;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;

    close(source);
    close(destination);

    printf("Zero-copy I/O (sendfile)\n");
    printf("File: %s\n", filename);
    printf("Execution time: %.6f ms\n", elapsed);
	return record_time("sendfile", filename, elapsed);
}

int main(int argc, char *argv[]) {
    char filename[256];

    if (argc != 3) {
        printf("Usage: file_io method size\n");
        return 1;
    }
    if (strcmp(argv[2], "1") != 0 &&
        strcmp(argv[2], "10") != 0 &&
        strcmp(argv[2], "100") != 0) {
        printf("File size must be 1, 10, or 100\n");
        return 1;
    }
    snprintf(filename, sizeof(filename),
             "phase2/testfiles/test%sMB.dat", argv[2]);
    if (strcmp(argv[1], "unbuffered") == 0) {
        return unbuffered(filename);
    }
    else if (strcmp(argv[1], "buffered") == 0) {
    return buffered(filename);
	}
	else if (strcmp(argv[1], "mmap") == 0) {
    return mapped(filename);
	}
	else if (strcmp(argv[1], "sendfile") == 0) {
    return zerocopy(filename);
	}

    printf("Invalid I/O method\n");
    return 1;
}

