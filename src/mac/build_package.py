# -*- coding: utf-8 -*-
# Copyright 2010-2021, Google Inc.
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are
# met:
#
#     * Redistributions of source code must retain the above copyright
# notice, this list of conditions and the following disclaimer.
#     * Redistributions in binary form must reproduce the above
# copyright notice, this list of conditions and the following disclaimer
# in the documentation and/or other materials provided with the
# distribution.
#     * Neither the name of Google Inc. nor the names of its
# contributors may be used to endorse or promote products derived from
# this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

"""Build a package for macOS (.pkg file).

This script creates a .pkg file with pkgbuild and productbuild
"""

import argparse
import os
import plistlib
import pwd
import re
import shutil
import tempfile
from typing import Optional

from build_tools import util


def ParseArguments():
  """Parses command line options."""
  parser = argparse.ArgumentParser()
  parser.add_argument('--input')
  parser.add_argument('--output')
  parser.add_argument('--oss', action='store_true')
  parser.add_argument(
      '--codesign_identity',
      default='-',
      # Note: '-' is used as a pseudo identity for /usr/bin/codesign.
      help='Code signing identity. Use "-" to skip codesigning.',
  )
  parser.add_argument('--keychain')
  parser.add_argument(
      '--branding',
      default='Mozc',
      help='OSS product name used for the inner .pkg filename.',
  )
  parser.add_argument(
      '--version_file',
      help=(
          'Path to marina_product_version.txt (or any file whose first '
          'non-comment line is the product version). Used for pkgbuild '
          '--version and distribution.xml. Omit only for legacy builds.'
      ),
  )
  return parser.parse_args()


def ReadProductVersion(version_file: Optional[str]) -> str:
  """Return the product version string, or '0' when no file is given."""
  if not version_file:
    return '0'
  with open(version_file, encoding='utf-8') as f:
    for line in f:
      line = line.strip()
      if not line or line.startswith('#'):
        continue
      return line
  raise SystemExit(f'error: {version_file} has no version line')


def ApplyDistributionVersion(path: str, version: str) -> None:
  """Replace pkg-ref version attributes in distribution.xml."""
  with open(path, encoding='utf-8') as f:
    text = f.read()
  updated = re.sub(
      r'(<pkg-ref\b[^>]*\bversion=")[^"]*(")',
      rf'\g<1>{version}\g<2>',
      text,
  )
  if updated == text and 'version="' not in text:
    raise SystemExit(f'error: no pkg-ref version= attribute in {path}')
  with open(path, 'w', encoding='utf-8') as f:
    f.write(updated)


def main():
  args = ParseArguments()

  if args.oss:
    identifier = 'org.mozc.pkg.JapaneseInput'
    pkg_name = f'{args.branding}.pkg'
  else:
    identifier = 'com.google.pkg.GoogleJapaneseInput'
    pkg_name = 'GoogleJapaneseInput.pkg'

  version = ReadProductVersion(args.version_file)
  output_path = os.path.abspath(args.output)

  with tempfile.TemporaryDirectory() as tmp_dir:
    # Use /usr/bin/ditto to extract symbolic links properly.
    util.RunOrDie(['/usr/bin/ditto', '-x', '-k', args.input, tmp_dir])
    os.chdir(os.path.join(tmp_dir, 'installer'))

    ApplyDistributionVersion('distribution.xml', version)

    # Generate a component property list from the root directory, then clear
    # BundleOverwriteAction to prevent atomic bundle replacement during
    # upgrades. With 'upgrade' (the default), the installer deletes the old
    # bundle and installs the new one atomically, which can invalidate the
    # macOS IME registration. With an empty action, the installer simply
    # overwrites files in place, preserving the existing registration.
    # https://github.com/google/mozc/issues/1439
    #
    # Also mark app bundles non-relocatable. If a previous scrub/move left the
    # IME on the Desktop, PackageKit would otherwise "helpfully" follow that
    # path and leave /Library/Input Methods/ empty.
    component_plist = 'component.plist'
    util.RunOrDie(
        ['/usr/bin/pkgbuild', '--analyze', '--root', 'root', component_plist]
    )
    with open(component_plist, 'rb') as f:
      components = plistlib.load(f)
    for component in components:
      component['BundleOverwriteAction'] = ''
      bundle_path = component.get('RootRelativeBundlePath', '') or ''
      if bundle_path.endswith('.app'):
        component['BundleIsRelocatable'] = False
    with open(component_plist, 'wb') as f:
      plistlib.dump(components, f)

    pkgbuild_commands = [
        '/usr/bin/pkgbuild',
        '--root',
        'root',
        '--component-plist',
        component_plist,
        '--identifier',
        identifier,
        '--version',
        version,
        '--scripts',
        'scripts/',
        pkg_name,  # pkg_name is configured in distribution.xml.
    ]
    util.RunOrDie(pkgbuild_commands)
    productbuild_commands = [
        '/usr/bin/productbuild',
        '--distribution',
        'distribution.xml',
    ]
    # marinaMoji builds have no installer plugins (see tweak_installer_files.py),
    # and productbuild fails if --plugins names a directory that does not exist.
    if os.path.isdir('Plugins'):
      productbuild_commands += ['--plugins', 'Plugins/']
    productbuild_commands += [
        '--resources',
        'Resources/',
        'package.pkg',  # this name is only used within this script.
    ]
    util.RunOrDie(productbuild_commands)

    # codesign the package and copy it to the output path.
    if args.codesign_identity == '-':
      shutil.copyfile('package.pkg', output_path)
    else:
      # HOME is absent from Bazel's scrubbed action environment; fall back
      # to the user database.
      home = os.getenv('HOME') or pwd.getpwuid(os.getuid()).pw_dir
      keychain_path = os.path.join(home, 'Library/Keychains', args.keychain)
      codesign_commands = [
          '/usr/bin/productsign',
          '--sign',
          args.codesign_identity,
          '--keychain',
          keychain_path,
          'package.pkg',
          output_path,
      ]
      util.RunOrDie(codesign_commands)


if __name__ == '__main__':
  main()
