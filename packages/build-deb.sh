#!/bin/sh
set -eu

PACKAGE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$PACKAGE_DIR/.." && pwd)
VERSION=$(sed -n '1p' "$PACKAGE_DIR/VERSION")

for tool in dpkg-deb dpkg make; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Required packaging tool not found: $tool" >&2
        exit 1
    fi
done

ARCH=$(dpkg --print-architecture)
BUILD_DIR=$(mktemp -d)
trap 'rm -rf "$BUILD_DIR"' EXIT HUP INT TERM
ROOT="$BUILD_DIR/root"
CONTROL_DIR="$ROOT/DEBIAN"

make -C "$PROJECT_ROOT" lib/liblfds.a lib/liblfds.so
make -C "$PROJECT_ROOT" install DESTDIR="$ROOT"
mkdir -p "$CONTROL_DIR"
OUTPUT_DIR="$PACKAGE_DIR/DEB"
mkdir -p "$OUTPUT_DIR"
sed -e "s/@VERSION@/$VERSION/g" -e "s/@ARCH@/$ARCH/g" \
    "$PACKAGE_DIR/debian/control.in" > "$CONTROL_DIR/control"

dpkg-deb --build --root-owner-group "$ROOT" \
    "$OUTPUT_DIR/lfds_${VERSION}_${ARCH}.deb"
echo "Created $OUTPUT_DIR/lfds_${VERSION}_${ARCH}.deb"
