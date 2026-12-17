#!/bin/sh
set -eu

PACKAGE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$PACKAGE_DIR/.." && pwd)
VERSION=$(sed -n '1p' "$PACKAGE_DIR/VERSION")

for tool in rpmbuild rpm tar make; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Required packaging tool not found: $tool" >&2
        exit 1
    fi
done

BUILD_DIR=$(mktemp -d)
trap 'rm -rf "$BUILD_DIR"' EXIT HUP INT TERM
mkdir -p "$BUILD_DIR/BUILD" "$BUILD_DIR/BUILDROOT" "$BUILD_DIR/RPMS" \
    "$BUILD_DIR/SOURCES" "$BUILD_DIR/SPECS" "$BUILD_DIR/SRPMS"

OUTPUT_DIR="$PACKAGE_DIR/RPM"
mkdir -p "$OUTPUT_DIR"

tar -czf "$BUILD_DIR/SOURCES/lfds-$VERSION.tar.gz" \
    -C "$PROJECT_ROOT" \
    --transform="s,^,lfds-$VERSION/," \
    Makefile LICENSE README.md include src

rpmbuild -ba \
    --define "_topdir $BUILD_DIR" \
    --define "_version $VERSION" \
    --define "_target_cpu $(rpm --eval '%{_target_cpu}')" \
    "$PACKAGE_DIR/rpm/lfds.spec"

find "$BUILD_DIR/RPMS" -type f -name "lfds-$VERSION-*.rpm" \
    -exec cp '{}' "$OUTPUT_DIR/" \;
find "$BUILD_DIR/SRPMS" -type f -name "lfds-$VERSION-*.src.rpm" \
    -exec cp '{}' "$OUTPUT_DIR/" \;
echo "Created RPM package(s) in $OUTPUT_DIR/"
