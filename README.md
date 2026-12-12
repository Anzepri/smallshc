
# Enhanced UNIX Shell & Systems Performance

A Study of File I/O and Process Creation Performance in Linux

**Author:** Nicolai Lapuz  
**Course:** COSC 430-100 Systems Programming II  
**Instructor:** Dr. Ruth Agada  
**Project:** CURE Project  
**Date:** December 11, 2026

## Project Overview

This project was divided into two phases:

### Phase 1: Enhanced UNIX Shell

The original smallsh.c program was modified to support:

- Signal handling
- Process groups
- Foreground and background process management
- Job tracking
- Additional built-in commands: jobs, bg, fg, and kill

The enhanced shell was compiled into an executable named smallshc.

### Phase 2: Systems Performance Research

The enhanced shell was used to investigate the performance of different file I/O and process creation methods.

File I/O methods:
- Unbuffered I/O (read/write)
- Buffered I/O (fread/fwrite)
- Memory-mapped I/O (mmap)
- Zero-copy file transfer (sendfile)

Process creation methods:
- fork() + exec()
- vfork() + exec()
- posix_spawn()

Hyperfine and CLOCK_MONOTONIC were used to measure overall and internal execution times respectively.

Additional diagnostic experiments were conducted to investigate system calls, CPU time, page faults, memory management, CPU affinity, CPU contention, and cache residency.

## Experimental Environment

| Specification | Value |
|---|---|
| Virtualization software | Oracle VirtualBox |
| Operating system | Ubuntu 26.10 |
| Processor | Intel Core i5-12400F |
| Architecture | x86_64 |
| Virtual CPUs | 2 |
| Usable system memory | 7.2 GiB |
| Memory page size | 4096 bytes |
| Compiler | GCC 15.3.0 |
| Controlled CPU | CPU 0 |

## Repository Structure

```text
smallshc/
├── smallsh.c
├── smallsh.h
├── build.sh
├── setup.sh
├── README.md
├── .gitignore
└── phase2/
    ├── file_io.c
    ├── process_creation.c
    ├── scripts/
    ├── results/
    └── diagnostics/
        └── repeated/
```

Generated test files, compiled executables, and temporary diagnostic workspaces are excluded from the repository.

## Setup and Compilation

Clone the repository into an Ubuntu environment:

```bash
git clone https://github.com/Anzepri/smallshc.git
cd smallshc
```

### Initial Setup

Run the setup script:

```bash
sh setup.sh
```

The setup script performs the following operations:

- Installs the required packages for the original benchmarking experiments.
- Creates the necessary project directories.
- Generates randomly filled test files of 1, 10, and 100 MiB.
- Preserves existing test files.
- Verifies that each test file has the correct size.

### Compilation

After completing the initial setup, run:

```bash
sh build.sh
```

The build script automatically compiles all three C programs using GCC.

| Source file | Executable | C standard |
|---|---|---|
| smallsh.c | smallshc | GNU11 |
| phase2/file_io.c | phase2/file_io | C11 |
| phase2/process_creation.c | phase2/process_creation | C11 |

The following compiler commands are used:

```bash
gcc -Wall -Wextra -std=gnu11 smallsh.c -o smallshc
gcc -Wall -Wextra -std=c11 phase2/file_io.c -o phase2/file_io
gcc -Wall -Wextra -std=c11 phase2/process_creation.c -o phase2/process_creation
```

No explicit compiler optimization flags were used during compilation.

The build script also grants execution permissions to all shell scripts located in phase2/scripts/.

Once compilation is completed, launch the enhanced UNIX shell:

```bash
./smallshc
``
### Additional Diagnostic Tools

The additional diagnostic experiments require packages that are not installed by setup.sh.

```bash
sudo apt update
sudo apt install strace time valgrind gdb stress-ng sysstat vmtouch util-linux
sudo apt install linux-tools-common linux-tools-generic
```

The installed version of perf must be compatible with the Linux kernel.

The additional diagnostic packages are only necessary when reproducing the diagnostic experiments. They are not required for running the enhanced UNIX shell or conducting the original benchmarking experiments.
## Running Phase 1

Launch the enhanced UNIX shell:

```bash
./smallshc
```

The following prompt will appear:

```text
Command>
```

Available job management commands:

| Command | Description |
|---|---|
| jobs | Displays tracked processes |
| bg PID | Resumes a process in the background |
| fg PID | Transfers a process to the foreground |
| kill PID | Requests process termination |
| Ctrl+C | Interrupts a foreground process |
| Ctrl+Z | Suspends a foreground process |
| Ctrl+D | Exits the shell |

The PID used in the commands should correspond to a process tracked by the shell.

## Running Phase 2

The following commands can be executed through smallshc from the project directory.

### File I/O

Command format:

```bash
./phase2/file_io METHOD SIZE
```

Available methods:

- unbuffered
- buffered
- mmap
- sendfile

Available file sizes: 1, 10, and 100 MiB.

Examples:

```bash
./phase2/file_io unbuffered 1
./phase2/file_io buffered 10
./phase2/file_io mmap 100
./phase2/file_io sendfile 100
```

### Process Creation

Command format:

```bash
./phase2/process_creation METHOD MEMORY
```

Available methods:

- fork
- vfork
- spawn

Available additional parent memory sizes: 0, 10, and 100 MiB.

Each execution performs 100 sequential process creations using /bin/true.

Examples:

```bash
./phase2/process_creation fork 0
./phase2/process_creation vfork 10
./phase2/process_creation spawn 100
```

## Original Automated Benchmarking

The original benchmarking scripts can be executed through smallshc:

```bash
./phase2/scripts/benchmark_io.sh
./phase2/scripts/benchmark_process.sh
```

Each experimental condition uses 5 warm-up runs and 30 measured trials.

| Experiment | Conditions | Measured trials |
|---|---:|---:|
| File I/O | 12 | 360 |
| Process creation | 9 | 270 |
| Total | 21 | 630 |

WARNING: Running these scripts again may overwrite the original experimental results. Use a separate copy of the repository when reproducing experiments.

## Additional Diagnostic Experiments

The Python automation script was developed to conduct repeated diagnostic experiments while preserving the original benchmarking data.

Example commands:

```bash
python3 phase2/scripts/run_diagnostics.py strace
python3 phase2/scripts/run_diagnostics.py perf
python3 phase2/scripts/run_diagnostics.py memory
python3 phase2/scripts/run_diagnostics.py valgrind
python3 phase2/scripts/run_diagnostics.py gdb
python3 phase2/scripts/run_diagnostics.py cpu
python3 phase2/scripts/run_diagnostics.py cache
python3 phase2/scripts/run_diagnostics.py boundary
```

The default settings use 3 repetitions per condition. CPU, cache, and boundary-case experiments use 3 benchmarking blocks per condition, with 3 warm-up runs and 10 measured trials per block.

The perf experiment requires sudo authorization. Cache experiments require successful verification of source file cache residency.

An alternate diagnostic script, run_diagnostics_fixed.py, is also preserved in the repository.

## Experimental Results

### Original Benchmarking Data

The original results are stored in phase2/results/.

| File | Description |
|---|---|
| final_file_io.csv | File I/O Hyperfine statistics |
| final_file_io.json | Detailed file I/O Hyperfine results |
| final_internal.csv | Measured internal file I/O results |
| final_internal_raw.csv | Internal file I/O results including warm-ups |
| final_process.csv | Process creation Hyperfine statistics |
| final_process.json | Detailed process creation Hyperfine results |
| final_process_internal.csv | Measured internal process creation results |
| final_process_internal_raw.csv | Internal process creation results including warm-ups |

### Diagnostic Results

The completed diagnostic experiments are stored in phase2/diagnostics/repeated/.

| Experiment | Directory | Executions |
|---|---|---:|
| strace | 20261206_195314_908369 | 21 |
| perf | 20261206_200408_645115 | 30 |
| GNU Time | 20261206_201536_166295 | 9 |
| Valgrind | 20261206_202315_370059 | 21 |
| GDB | 20261206_203320_418400 | 3 |
| CPU affinity and load | 20261206_203911_697720 | 90 |
| Cache control | 20261206_205915_106941 | 60 |
| Boundary-case exploration | 20261206_210530_221169 | 360 |
| Total | | 594 |

The diagnostic directories contain supporting measurements, statistical summaries, experimental settings, and raw diagnostic logs.

## Research Summary

A total of 1,224 measured benchmark and diagnostic executions were completed, excluding preliminary tests, warm-up runs, and unsuccessful experimental sessions.

Major findings:

- Sendfile achieved the lowest mean internal execution time across all three original file sizes.
- Buffered I/O did not reduce the number of read and write system calls compared to unbuffered I/O in the tested implementation.
- Memory-mapped I/O demonstrated performance advantages when copying larger files.
- Fork was considerably more affected by increasing parent process memory than vfork and posix_spawn.
- CPU affinity, competing CPU workloads, and cache residency affected execution time.

The complete analysis, graphs, discussion, and limitations are provided in the accompanying technical report.

## References

- Haviland, K., Gray, D., & Salama, B. (1998). UNIX System Programming: A Programmer's Guide to Software Development.
- Kerrisk, M. (2010). The Linux Programming Interface.
- Hyperfine: https://github.com/sharkdp/hyperfine
- Linux manual pages: https://man7.org/linux/man-pages/
- Valgrind: https://valgrind.org/
- GDB: https://sourceware.org/gdb/
- stress-ng: https://github.com/ColinIanKing/stress-ng
- vmtouch: https://hoytech.com/vmtouch/

