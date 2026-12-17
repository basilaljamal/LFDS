#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
DOCS_FORMAT=${1:-html}
if [ -n "${SPHINXBUILD:-}" ]; then
    SPHINX_BUILD_COMMAND=$SPHINXBUILD
elif [ -x "$PROJECT_ROOT/.venv/bin/sphinx-build" ]; then
    SPHINX_BUILD_COMMAND=$PROJECT_ROOT/.venv/bin/sphinx-build
else
    SPHINX_BUILD_COMMAND=sphinx-build
fi

if ! command -v doxygen >/dev/null 2>&1; then
    echo "Required documentation tool not found: doxygen" >&2
    exit 1
fi

mkdir -p "$PROJECT_ROOT/docs/build/doxygen"
(CDPATH= cd -- "$PROJECT_ROOT/docs" && doxygen Doxyfile)

case "$DOCS_FORMAT" in
    html)
        "$SPHINX_BUILD_COMMAND" -b html \
            "$PROJECT_ROOT/docs/source" \
            "$PROJECT_ROOT/docs/build/html"
        ;;
    latexpdf)
        "$SPHINX_BUILD_COMMAND" -M latexpdf \
            "$PROJECT_ROOT/docs/source" \
            "$PROJECT_ROOT/docs/build"
        ;;
    *)
        echo "Usage: $0 [html|latexpdf]" >&2
        exit 2
        ;;
esac
