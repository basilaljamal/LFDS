Name:           lfds
Version:        %{_version}
Release:        1%{?dist}
Summary:        C11 lock-free data structures library
License:        MIT
URL:            https://github.com/basilaljamal/LFDS
Source0:        lfds-%{version}.tar.gz
BuildArch:      %{_target_cpu}

%description
LFDS provides concurrent queues, stacks, maps, and related data structures
for C11 applications.

%prep
%setup -q

%build
make lib/liblfds.a lib/liblfds.so

%install
make install DESTDIR=%{buildroot} LIB_INSTALL_DIR=%{_libdir}

%files
%license %{_docdir}/lfds/LICENSE
%doc README.md
%{_libdir}/liblfds.a
%{_libdir}/liblfds.so
%{_includedir}/lfds.h

%changelog
* Thu Dec 17 2026 LFDS maintainers <noreply@example.invalid> - 0.1.0-1
- Initial LFDS package
