
#!/bin/sh

set -e

# Create an isolated testing environment
work=phase2/diagnostics/boundary

mkdir -p "$work/phase2/testfiles"

cp phase2/file_io "$work/phase2/file_io"
cp phase2/testfiles/test1MB.dat "$work/control.dat"

cd "$work"

# Test a 1 KiB file
echo "Testing 1 KiB file..."

dd if=/dev/urandom of=phase2/testfiles/test1MB.dat bs=1024 count=1

export FILE_IO_LOG=tiny_internal_raw.csv
echo "method,file,time_ms" > "$FILE_IO_LOG"

hyperfine -N --warmup 3 --runs 10 \
    --export-csv tiny.csv \
    './phase2/file_io unbuffered 1' \
    './phase2/file_io mmap 1'

# Test a 1 MiB file
echo "Testing 1 MiB file..."

cp control.dat phase2/testfiles/test1MB.dat

export FILE_IO_LOG=normal_internal_raw.csv
echo "method,file,time_ms" > "$FILE_IO_LOG"

hyperfine -N --warmup 3 --runs 10 \
    --export-csv normal.csv \
    './phase2/file_io unbuffered 1' \
    './phase2/file_io mmap 1'

echo "Boundary-case testing complete."

