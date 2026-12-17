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
        echo "Install the required Red Hat packages as root or install sudo." >&2
        exit 1
    fi
}

if command -v dnf >/dev/null 2>&1; then
    PACKAGE_MANAGER=dnf
elif command -v yum >/dev/null 2>&1; then
    PACKAGE_MANAGER=yum
else
    echo "This installer requires a Red Hat-family distribution with dnf or yum." >&2
    exit 1
fi

run_as_root "$PACKAGE_MANAGER" install -y \
    doxygen python3 python3-pip \
    latexmk texlive-collection-latexrecommended \
    texlive-collection-latexextra texlive-collection-fontsrecommended

python3 -m venv "$PROJECT_ROOT/.venv"
"$PROJECT_ROOT/.venv/bin/python" -m pip install -r "$PROJECT_ROOT/docs/requirements.txt"

echo "Sphinx and Breathe are installed in $PROJECT_ROOT/.venv."
echo "Doxygen is installed system-wide."
echo "Build HTML docs with: make docs"
echo "Build PDF docs with:  make docs-pdf"
