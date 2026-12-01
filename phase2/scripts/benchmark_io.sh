
#!/bin/sh

set -e
export FILE_IO_LOG=phase2/results/final_internal_raw.csv
echo "method,file,time_ms" > "$FILE_IO_LOG"

hyperfine -N --warmup 5 --runs 30 \
    --export-csv phase2/results/final_file_io.csv \
    --export-json phase2/results/final_file_io.json \
    ./phase2/scripts/unbuffered1.sh \
    ./phase2/scripts/buffered1.sh \
    ./phase2/scripts/mmap1.sh \
    ./phase2/scripts/sendfile1.sh \
    ./phase2/scripts/unbuffered10.sh \
    ./phase2/scripts/buffered10.sh \
    ./phase2/scripts/mmap10.sh \
    ./phase2/scripts/sendfile10.sh \
    ./phase2/scripts/unbuffered100.sh \
    ./phase2/scripts/buffered100.sh \
    ./phase2/scripts/mmap100.sh \
    ./phase2/scripts/sendfile100.sh

# make sure each condition has 35 runs
awk -F, '
NR > 1 {
    count[$1 "," $2]++
}
END {
    for (key in count) {
        if (count[key] != 35)
            exit 1
    }

    if (length(count) != 12)
        exit 1
}' "$FILE_IO_LOG"

# Remove the 5 warm-ups from each condition
awk -F, '
BEGIN {
    print "method,file,trial,time_ms"
}
NR > 1 {
    key = $1 "," $2
    count[key]++

    if (count[key] > 5) {
        print $1 "," $2 "," count[key]-5 "," $3
    }
}' "$FILE_IO_LOG" > phase2/results/final_internal.csv

echo "File I/O benchmarking complete."
echo "Results saved in phase2/results/"

