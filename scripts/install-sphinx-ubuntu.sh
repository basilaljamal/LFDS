#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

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
run_as_root apt-get install -y \
    doxygen python3 python3-pip python3-venv \
    latexmk texlive-latex-recommended texlive-latex-extra texlive-fonts-recommended

python3 -m venv "$PROJECT_ROOT/.venv"
"$PROJECT_ROOT/.venv/bin/python" -m pip install -r "$PROJECT_ROOT/docs/requirements.txt"

echo "Sphinx and Breathe are installed in $PROJECT_ROOT/.venv."
echo "Doxygen is installed system-wide."
echo "Build HTML docs with: make docs"
echo "Build PDF docs with:  make docs-pdf"
