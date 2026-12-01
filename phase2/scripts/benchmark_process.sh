
#!/bin/sh

set -e

export PROCESS_LOG=phase2/results/final_process_internal_raw.csv

echo "method,memory_mib,time_ms" > "$PROCESS_LOG"

hyperfine -N --warmup 5 --runs 30 \
    --export-csv phase2/results/final_process.csv \
    --export-json phase2/results/final_process.json \
    ./phase2/scripts/fork0.sh \
    ./phase2/scripts/vfork0.sh \
    ./phase2/scripts/spawn0.sh \
    ./phase2/scripts/fork10.sh \
    ./phase2/scripts/vfork10.sh \
    ./phase2/scripts/spawn10.sh \
    ./phase2/scripts/fork100.sh \
    ./phase2/scripts/vfork100.sh \
    ./phase2/scripts/spawn100.sh

# verify number of recorded runs
awk -F, '
NR > 1 {
    count[$1 "," $2]++
}
END {
    for (key in count) {
        if (count[key] != 35)
            exit 1
    }

    if (length(count) != 9)
        exit 1
}' "$PROCESS_LOG"

# exclude warm-up measurements
awk -F, '
BEGIN {
    print "method,memory_mib,trial,time_ms"
}
NR > 1 {
    key = $1 "," $2
    count[key]++

    if (count[key] > 5) {
        print $1 "," $2 "," count[key]-5 "," $3
    }
}' "$PROCESS_LOG" > phase2/results/final_process_internal.csv

echo "Process creation benchmarking complete."
echo "Results saved in phase2/results/"

