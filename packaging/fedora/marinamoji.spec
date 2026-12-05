# marinaMoji Fedora RPM (COPR / review scaffold).
#
# One SRPM → three binary packages matching Deb/Arch:
#   marinamoji-common, marinamoji (IBus), marinamoji-fcitx5
#
# Interim COPR builds may use network Bazel (like GitHub Linux CI).
# Official Fedora Package Review will need the offline/vendor path
# documented under packaging/debian/ — do not file a review until that works.
#
# Bump Version (and Source0 checksum) with each upstream release tag.
# 0.0.22 is the first tag this spec can build; v0.0.21 has no Fcitx5 target.

# Bazel's output carries no source paths that rpm can turn into debug packages.
%global debug_package %{nil}

Name:           marinamoji
Version:        0.0.22~rc3
Release:        1%{?dist}
Summary:        Japanese input method for classical and literary Japanese (IBus)

# Per-file detail: packaging/linux/data/copyright
License:        BSD-3-Clause AND BSD-2-Clause AND Apache-2.0 AND MIT AND ISC AND Zlib AND Unicode-3.0 AND NAIST-2003 AND LicenseRef-ICOT-Free-Software AND LicenseRef-Japan-Post-Postal-Code-Data AND LicenseRef-Fedora-Public-Domain
# Version cannot contain "-": 0.0.22~rc1 here is the tag v0.0.22-rc1.
%global upstream_version %(echo "%{version}" | sed "s/~/-/")
URL:            https://github.com/marinaMoji/marinaMoji
Source0:        %{url}/archive/refs/tags/v%{upstream_version}.tar.gz#/%{name}-%{upstream_version}.tar.gz

# Same arches as the Debian/Arch packages.
ExclusiveArch:  x86_64 aarch64

# Main package = IBus frontend (same name as Arch/Deb marinamoji).
Requires:       marinamoji-common = %{version}-%{release}
Requires:       ibus
Requires:       wl-clipboard

BuildRequires:  bazelisk
# Clang with LLD: on Fedora the default linker segfaults, with GCC or Clang.
BuildRequires:  clang
BuildRequires:  lld
BuildRequires:  gcc-c++
BuildRequires:  git-core
BuildRequires:  python3
BuildRequires:  unzip
BuildRequires:  zip
BuildRequires:  pkgconf
BuildRequires:  gettext
BuildRequires:  desktop-file-utils
BuildRequires:  qt6-qtbase-devel
BuildRequires:  ibus-devel
BuildRequires:  fcitx5-devel
BuildRequires:  gtk3-devel
BuildRequires:  librsvg2-devel
BuildRequires:  opencc-devel

# Do not Provide/Obsoletes stock mozc / fcitx5-mozc — parallel install is intentional.

%description
marinaMoji is a Mozc fork focused on classical, literary, and pre-reform
Japanese. This package provides the IBus engine. The conversion server and
GUI tools are in marinamoji-common; the Fcitx5 addon is marinamoji-fcitx5.


%package common
Summary:        marinaMoji conversion server and tools
License:        BSD-3-Clause AND BSD-2-Clause AND Apache-2.0 AND MIT AND ISC AND Zlib AND Unicode-3.0 AND NAIST-2003 AND LicenseRef-ICOT-Free-Software AND LicenseRef-Japan-Post-Postal-Code-Data AND LicenseRef-Fedora-Public-Domain AND GPL-2.0-or-later AND GPL-3.0-or-later AND CC-BY-4.0 AND CC-BY-SA-4.0 AND CC0-1.0 AND LicenseRef-GlyphWiki
Requires:       qt6-qtbase
Requires:       qt6-qtsvg
Requires:       opencc
Requires:       hicolor-icon-theme
Recommends:      google-noto-sans-cjk-fonts
Conflicts:      emacs-mozc
# Distinct from Fedora's mozc packages — no Provides: mozc.

%description common
Shared marinaMoji conversion server (mozc_server), GUI tools (mozc_tool),
renderer, sync helper, OpenCC tables, icons, and Emacs helper. Required by
the IBus and Fcitx5 frontends.


%package fcitx5
Summary:        Fcitx5 addon for marinaMoji
License:        BSD-3-Clause AND LGPL-2.0-or-later AND Apache-2.0 AND MIT AND Zlib AND CC-BY-4.0
Requires:       marinamoji-common = %{version}-%{release}
Requires:       fcitx5
Requires:       gtk3
Requires:       librsvg2
Requires:       hicolor-icon-theme

%description fcitx5
Fcitx5 input-method addon for marinaMoji (StatusArea / kimpanel actions and
optional floating GTK toolbar). Install alongside marinamoji-common; enable
marinaMoji in fcitx5-configtool and restart Fcitx5.


%prep
%autosetup -n marinaMoji-%{upstream_version}
# About and the update check read this; the tag carries an older value.
echo "%{upstream_version}" > src/marina_product_version.txt


%build
cd src
# Interim: Bazel fetches modules over the network (same as Arch PKGBUILD /
# GitHub Actions). Offline vendor mode for Fedora review tracks packaging/debian/.
export CC=clang
export CXX=clang++
# Bazel sets its own flags; the RPM ones are written for GCC.
unset CFLAGS CXXFLAGS LDFLAGS
bazelisk build //unix:package //unix:fcitx5_package \
  --config=release_build \
  --define=CHANNEL=stable \
  --copt=-fPIC \
  --linkopt=-fuse-ld=lld \
  --host_linkopt=-fuse-ld=lld


%install
rm -rf %{buildroot}
mkdir -p %{buildroot}

# --- common + IBus from mozc.zip ---
# Subpackage %files lists own the split (IBus engine vs shared server/tools).
mozc_staging="%{_builddir}/marinamoji-mozc-staging"
rm -rf "${mozc_staging}"
mkdir -p "${mozc_staging}"
unzip -q src/bazel-bin/unix/mozc.zip -d "${mozc_staging}"
rm -rf "${mozc_staging}/tmp"

bash packaging/linux/install_desktop_metadata.sh \
  --root "${mozc_staging}" --version "%{upstream_version}"

cp -a "${mozc_staging}/usr" "%{buildroot}/usr"

chmod 755 "%{buildroot}/usr/lib/marinamoji/mozc_server" \
          "%{buildroot}/usr/lib/marinamoji/mozc_tool" \
          "%{buildroot}/usr/lib/marinamoji/mozc_renderer" \
          "%{buildroot}/usr/lib/marinamoji/mozc_sync" \
          "%{buildroot}/usr/bin/mozc_emacs_helper" \
          "%{buildroot}/usr/lib/ibus-marinamoji/ibus-engine-marinamoji"

# --- Fcitx5 from fcitx5.zip ---
# place_fcitx5_addon.sh --style fedora → %{_libdir}/fcitx5/ (lib64 on x86_64).
fcitx_staging="%{_builddir}/marinamoji-fcitx5-staging"
rm -rf "${fcitx_staging}"
mkdir -p "${fcitx_staging}"
unzip -q src/bazel-bin/unix/fcitx5.zip -d "${fcitx_staging}"
bash packaging/linux/place_fcitx5_addon.sh \
  --root "${fcitx_staging}" \
  --style fedora \
  --libdir "%{_libdir}"
cp -a "${fcitx_staging}/usr/." "%{buildroot}/usr/"
chmod 755 "%{buildroot}%{_libdir}/fcitx5/fcitx5-marinamoji.so" \
          "%{buildroot}/usr/lib/marinamoji/marinamoji_toolbar"


%post
# Refresh IBus component cache; never restart IBus from scriptlets.
if command -v ibus >/dev/null 2>&1; then
  ibus write-cache >/dev/null 2>&1 || \
    echo "marinamoji: ibus write-cache failed (non-fatal); run 'ibus write-cache' and restart IBus or re-login if marinaMoji does not appear." >&2
fi

%postun
if command -v ibus >/dev/null 2>&1; then
  ibus write-cache >/dev/null 2>&1 || true
fi

%post fcitx5
echo "marinamoji-fcitx5: restart Fcitx5 (e.g. killall fcitx5; fcitx5 -d) and enable marinaMoji in fcitx5-configtool." >&2

%postun fcitx5
echo "marinamoji-fcitx5: restart Fcitx5 after removal so the addon is unloaded." >&2


# IBus frontend (main package)
%files
%license LICENSE
%doc README.md
/usr/lib/ibus-marinamoji/
/usr/share/ibus/component/


# Shared server / tools / data (toolbar SVGs under ibus-marinamoji/ for GTK chrome)
%files common
%license LICENSE
%doc README.md
/usr/lib/marinamoji/
%exclude /usr/lib/marinamoji/marinamoji_toolbar
/usr/bin/mozc_emacs_helper
/usr/share/ibus-marinamoji/
/usr/share/icons/marinamoji/
/usr/share/icons/hicolor/*/apps/io.github.marinamoji.marinaMoji.*
/usr/share/applications/io.github.marinamoji.marinaMoji*.desktop
/usr/share/metainfo/io.github.marinamoji.marinaMoji.metainfo.xml
/usr/share/emacs/site-lisp/emacs-mozc/


# Fcitx5 addon (+ hicolor theme icons from fcitx5.zip)
%files fcitx5
%license LICENSE
%{_libdir}/fcitx5/fcitx5-marinamoji.so
/usr/lib/marinamoji/marinamoji_toolbar
/usr/share/fcitx5/addon/marinamoji.conf
/usr/share/fcitx5/inputmethod/marinamoji.conf
/usr/share/metainfo/org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml
/usr/share/locale/*/LC_MESSAGES/fcitx5-marinamoji.mo
/usr/share/icons/hicolor/scalable/apps/fcitx_marinamoji*


%changelog
* Sat Dec 05 2026 Daniel Patrick Morgan <daniel.morgan@college-de-france.fr> - 0.0.22~rc3-1
- Update to 0.0.22~rc3.

* Sat Dec 05 2026 Daniel Patrick Morgan <daniel.morgan@college-de-france.fr> - 0.0.22~rc2-1
- Update to 0.0.22~rc2.

* Sat Dec 05 2026 Daniel Patrick Morgan <daniel.morgan@college-de-france.fr> - 0.0.22~rc1-1
- Update to 0.0.22~rc1.

* Sat Dec 05 2026 Daniel Patrick Morgan <daniel.morgan@college-de-france.fr> - 0.0.22-1
- Initial Fedora COPR / Package Review scaffold (common + IBus + Fcitx5).
