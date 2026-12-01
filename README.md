# Smallsh — Systems Performance Research

## Project Overview

Operating Systems CURE project developed in an Ubuntu VirtualBox environment.

- **Phase 1:** Enhanced Unix shell with signal handling, process management, process groups, and job control (`jobs`, `bg`, `fg`, `kill`).
- **Phase 2 Part A:** File I/O performance comparison using unbuffered I/O, buffered I/O, mmap, and sendfile.
- **Phase 2 Part B:** Process creation performance comparison using fork + exec, vfork + exec, and posix_spawn.

## Setup

Install dependencies, create the required directories, and generate test files:

```bash
sh setup.sh
```

## Compilation

Compile all three C programs and set script permissions:

```bash
sh build.sh
```

## Launch Smallsh

From the project root directory:

```bash
./smallshc
```

## Run Benchmarks

Run the following commands inside smallsh.

### Part A — File I/O

Example individual test:

```bash
./phase2/file_io unbuffered 1
```

Available methods: `unbuffered`, `buffered`, `mmap`, `sendfile`.

Available file sizes: 1, 10, 100 MiB.

Final automated benchmark:

```bash
./phase2/scripts/benchmark_io.sh
```

### Part B — Process Creation

Example individual test:

```bash
./phase2/process_creation fork 0
```

Available methods: `fork`, `vfork`, `spawn`.

Available additional parent memory sizes: 0, 10, 100 MiB.

Each trial performs 100 sequential process creations.

Final automated benchmark:

```bash
./phase2/scripts/benchmark_process.sh
```

## Results

Benchmark results are stored in `phase2/results/` in CSV and JSON formats.

Both experiments use Hyperfine and CLOCK_MONOTONIC for performance measurements.

Running the automated benchmarks again overwrites the existing final results.

## Visualizations

Graphs and visualization files are stored in `phase2/graphs/`.

```bash
cd phase2/graphs
python3 make_graphs.py
```

## Environment

- Ubuntu Linux
- VirtualBox
- GCC
- Hyperfine
- Python 3
- Matplotlib

Compiled executables and generated test files are excluded from the repository and can be recreated using the setup and build scripts.
