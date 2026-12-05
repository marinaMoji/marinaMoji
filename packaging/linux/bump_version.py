#!/usr/bin/env python3
"""Move the Fedora spec and the Arch PKGBUILDs to a new release.

Before tagging, set the version everywhere and commit the result:

    packaging/linux/bump_version.py 0.0.22-rc1

After the GitHub release is published, fill in the checksums of what the
PKGBUILDs download:

    packaging/linux/bump_version.py 0.0.22-rc1 --checksums
"""

import argparse
import datetime
import hashlib
import pathlib
import re
import subprocess
import sys
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[2]
SPEC = ROOT / 'packaging/fedora/marinamoji.spec'
PKGBUILDS = sorted(ROOT.glob('packaging/arch/*/PKGBUILD'))


def set_line(text, pattern, line, path):
    text, count = re.subn(pattern, lambda _: line, text, flags=re.M)
    if count != 1:
        sys.exit(f'{path}: expected one line matching {pattern!r}, got {count}')
    return text


def git_config(key):
    return subprocess.run(['git', '-C', str(ROOT), 'config', key], check=True,
                          capture_output=True, text=True).stdout.strip()


def bump_spec(rpm_version):
    text = SPEC.read_text()
    text = set_line(text, r'^Version: .*$', f'Version:        {rpm_version}', SPEC)
    text = set_line(text, r'^Release: .*$', 'Release:        1%{?dist}', SPEC)
    if f' - {rpm_version}-1\n' not in text:
        # rpm wants English day and month names, whatever the locale.
        today = datetime.date.today()
        day = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'][today.weekday()]
        month = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep',
                 'Oct', 'Nov', 'Dec'][today.month - 1]
        entry = (f'* {day} {month} {today.day:02d} {today.year} '
                 f'{git_config("user.name")} <{git_config("user.email")}> '
                 f'- {rpm_version}-1\n- Update to {rpm_version}.\n\n')
        text = set_line(text, r'^%changelog\n', '%changelog\n' + entry, SPEC)
    SPEC.write_text(text)


def bump_pkgbuild(path, pkgver):
    text = path.read_text()
    text = set_line(text, r'^pkgver=.*$', f'pkgver={pkgver}', path)
    text = set_line(text, r'^pkgrel=.*$', 'pkgrel=1', path)
    # Checksums of another version are wrong; --checksums fills them again.
    text = re.sub(r"^(sha256sums\w*)=\(([^)]*)\)",
                  lambda m: array(m.group(1), ['SKIP'] * len(m.group(2).split())),
                  text, flags=re.M)
    path.write_text(text)


def array(name, values):
    indent = '\n' + ' ' * (len(name) + 2)
    return f'{name}=(' + indent.join(f"'{v}'" for v in values) + ')'


def sources(path, name):
    """The URLs of one source array, expanded by bash as makepkg would."""
    out = subprocess.run(
        ['bash', '-c', f'source "$1"; printf "%s\\n" "${{{name}[@]}}"', '-', str(path)],
        check=True, capture_output=True, text=True).stdout
    return [line.split('::', 1)[-1] for line in out.splitlines() if line]


def sha256(url, cache={}):
    if url not in cache:
        print(f'  {url}')
        digest = hashlib.sha256()
        with urllib.request.urlopen(url) as response:
            while chunk := response.read(1 << 20):
                digest.update(chunk)
        cache[url] = digest.hexdigest()
    return cache[url]


def fill_checksums(path):
    text = path.read_text()
    for name in re.findall(r'^sha256sums(\w*)=', text, flags=re.M):
        sums = [sha256(url) for url in sources(path, 'source' + name)]
        text = re.sub(rf'^sha256sums{name}=\([^)]*\)',
                      lambda _: array('sha256sums' + name, sums), text, flags=re.M)
    path.write_text(text)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument('version', help='such as 0.0.22 or 0.0.22-rc1')
    parser.add_argument('--checksums', action='store_true',
                        help='download the release files and record their sha256')
    args = parser.parse_args()
    match = re.fullmatch(r'v?(\d+\.\d+\.\d+)(?:-((?:rc|alpha|beta)\d+))?', args.version)
    if not match:
        sys.exit(f'not a release version: {args.version}')
    base, pre = match.groups()
    rpm_version = f'{base}~{pre}' if pre else base
    pkgver = base + (pre or '')

    if args.checksums:
        for path in PKGBUILDS:
            if f'\npkgver={pkgver}\n' not in path.read_text():
                sys.exit(f'{path} is not at {pkgver}; bump the version first')
        for path in PKGBUILDS:
            fill_checksums(path)
    else:
        bump_spec(rpm_version)
        for path in PKGBUILDS:
            bump_pkgbuild(path, pkgver)
    print('done')


if __name__ == '__main__':
    main()
