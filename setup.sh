
#!/bin/sh

set -e

cd "$(dirname "$0")"
echo "Installing required packages..."
sudo apt update
sudo apt install build-essential hyperfine python3 python3-matplotlib python3-numpy git

echo
echo "Creating project directories..."

mkdir -p phase2/testfiles
mkdir -p phase2/results
mkdir -p phase2/graphs

echo
echo "Generating test files..."

for size in 1 10 100
do
    file="phase2/testfiles/test${size}MB.dat"

    if [ ! -e "$file" ]; then
        dd if=/dev/urandom of="$file" bs=1M count="$size"
    else
        echo "$file already exists. Skipping."
    fi

    expected=$((size * 1024 * 1024))

    if [ "$(stat -c %s "$file")" -ne "$expected" ]; then
        echo "Error: Incorrect file size for $file" >&2
        exit 1
    fi
done

echo
echo "Verifying test files..."

ls -lh phase2/testfiles

echo
echo "Setup completed successfully."
echo "Run sh build.sh to compile all programs."

