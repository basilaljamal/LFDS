#!/bin/sh
set -eu

run_as_root()
{
    if [ "$(id -u)" -eq 0 ]; then
        "$@"
    elif command -v sudo >/dev/null 2>&1; then
        sudo "$@"
    else
        echo "Install the required Ubuntu packages as root or install sudo." >&2
        exit 1
    fi
}

if ! command -v apt-get >/dev/null 2>&1; then
    echo "This installer requires Ubuntu or another apt-based distribution." >&2
    exit 1
fi

run_as_root apt-get update
run_as_root apt-get install -y build-essential dpkg rpm tar

echo "DEB and RPM package build tools are installed."
echo "Build packages with: make package-deb or make package-rpm"
