# Native packages

`VERSION` holds the package version. The Debian build script creates packages
in `packages/DEB/`, and the RPM build script creates packages in
`packages/RPM/`. The package contains the shared and static
libraries, public header, license, and README.

Build both packages with `make package`. Or build one format:

```sh
make package-deb
make package-rpm
```

Debian builds require `dpkg-deb`, `dpkg`, and `make`. RPM builds require
`rpmbuild`, `rpm`, `tar`, and `make`. Packages target the current host
architecture. The generated DEB and RPM packages are not checked into source
control.

Install both package toolchains with `sh scripts/install-package-tools-ubuntu.sh`
for an apt-based system or `sh scripts/install-package-tools-redhat.sh` for a
Red Hat-family system. This allows either package format to be created on
either system, targeting the host architecture.
