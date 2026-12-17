#!/bin/sh
set -eu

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

run_as_root "$PACKAGE_MANAGER" install -y gcc make rpm-build rpm tar dpkg

echo "RPM and DEB package build tools are installed."
echo "Build packages with: make package-rpm or make package-deb"
