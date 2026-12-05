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

"""Script to make a zip file of Mozc built files."""

import argparse
import glob
import os
import shutil
import tempfile
from typing import List
import zipfile

# marinaMoji curated OpenCC runtime (shin→kyū), installed beside mozc_server.
MARINA_OPENCC_FILES = (
    'marinaShin2Kyu.json',
    'marinaShin2KyuPhrases.ocd2',
    'marinaShin2KyuCharacters.ocd2',
    'marinaShin2KyuVariants.ocd2',
)


# Character composer data (GPL-2.0-or-later, see data/character_composer/README.md),
# installed as plain files beside mozc_server and read by mozc_tool at run time.
CHARACTER_COMPOSER_FILES = (
    'ids_table.tsv',
    'radical_forms.tsv',
    'stroke_counts.tsv',
    'LICENSE.GPL-2.0',
    'LICENSE.Unicode',
    'README.md',
    # GlyphWiki stroke data for drawing composed glyphs (data/kage).
    'kage_glyphs.tsv',
    'kage_layout.tsv',
    'kage_subtrees.tsv',
    'LICENSE.GlyphWiki',
    'README.kage.md',
    # Unihan display metadata (data/character_info).
    'char_info.tsv',
    'char_info_mj.tsv',
    'UNICODE_NOTICE.txt',
)


# Fcitx5 looks icons up by name in the icon theme. Maps members of icons.zip to
# the names unix/fcitx5 asks for.
FCITX5_ICONS = {
    'mozc.svg': 'fcitx_marinamoji.svg',
    **{
        f'{name}.svg': f'fcitx_marinamoji_{name}.svg'
        for name in (
            'alpha_full',
            'alpha_half',
            'dictionary',
            'direct',
            'hiragana',
            'katakana_full',
            'katakana_half',
            'properties',
            'tool',
        )
    },
}
FCITX5_ICON_DIR = '/usr/share/icons/hicolor/scalable/apps'


class Packager:
  """Packager to locate the build targets to the install paths."""

  def __init__(self, args):
    self.fcitx5 = args.fcitx5
    self.mozc_icons_dir = args.mozc_icons_dir
    self.ibus_icons_dir = args.ibus_mozc_install_dir
    self.location_rules = {
        'ibus_mozc': args.ibus_mozc_path,
        'icons.zip': '/tmp/icons.zip',
        'mozc.xml': os.path.join(args.ibus_component_dir, 'mozc.xml'),
        'marinamoji.xml': os.path.join(args.ibus_component_dir,
                                        'marinamoji.xml'),
        'mozc_server': os.path.join(args.mozc_dir, 'mozc_server'),
        'mozc_tool': os.path.join(args.mozc_dir, 'mozc_tool'),
        'mozc_renderer': os.path.join(args.mozc_dir, 'mozc_renderer'),
        'mozc_sync': os.path.join(args.mozc_dir, 'mozc_sync'),
        'marinamoji-sync.service': os.path.join(
            args.mozc_dir, 'marinamoji-sync.service'),
        'mozc_emacs_helper': os.path.join(args.emacs_helper_dir,
                                          'mozc_emacs_helper'),
        'mozc.el': os.path.join(args.emacs_client_dir, 'mozc.el'),
        # Fcitx5: .so stages under marinamoji/; build_deb.sh / Arch PKGBUILDs
        # move it to the distro addon dir (Debian multiarch or /usr/lib/fcitx5).
        'fcitx5-marinamoji.so': os.path.join(
            args.mozc_dir, 'fcitx5', 'fcitx5-marinamoji.so'),
        'marinamoji_toolbar': os.path.join(args.mozc_dir, 'marinamoji_toolbar'),
        'marinamoji-addon.conf': '/usr/share/fcitx5/addon/marinamoji.conf',
        'marinamoji.conf': '/usr/share/fcitx5/inputmethod/marinamoji.conf',
        'org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml.in': (
            '/usr/share/metainfo/'
            'org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml'),
    }
    # Preferences > About links to this file (SystemUtil::GetDocumentDirectory).
    self.location_rules['credits_en.html'] = os.path.join(
        args.mozc_dir, 'documents', 'credits_en.html')
    opencc_dir = os.path.join(args.mozc_dir, 'opencc')
    for filename in MARINA_OPENCC_FILES:
      self.location_rules[filename] = os.path.join(opencc_dir, filename)
    composer_dir = os.path.join(args.mozc_dir, 'character_composer')
    for filename in CHARACTER_COMPOSER_FILES:
      self.location_rules[filename] = os.path.join(composer_dir, filename)

  def PackageFiles(self, inputs: List[str], output: str) -> None:
    with tempfile.TemporaryDirectory() as tmp_dir:
      self.LocateFiles(tmp_dir, inputs)
      basename = os.path.splitext(output)[0]
      shutil.make_archive(basename, format='zip', root_dir=tmp_dir)

  def GetDestName(self, src: str) -> str:
    basename = os.path.basename(src)
    # Toolbar and logo SVGs (//unix/ibus:toolbar_icons) go to IBus install dir
    # so the GTK toolbar can load them. Route every SVG there: a name missing
    # from location_rules would otherwise be installed at the filesystem root.
    if basename.endswith('.svg'):
      return os.path.join(self.ibus_icons_dir, basename)
    return self.location_rules.get(basename, basename)

  def JoinTopDir(self, top_dir: str, path: str) -> str:
    return os.path.join(top_dir, path.lstrip('/'))

  def LocateFiles(self, top_dir: str, files: List[str]) -> None:
    """Locate files to install directories."""
    for src in files:
      if self.fcitx5 and src.endswith('icons.zip'):
        self.LocateFcitx5Icons(top_dir, src)
        continue
      if src.endswith('.mo'):
        self.LocateTranslation(top_dir, src)
        continue

      dest_name = self.GetDestName(src)
      dest_path = self.JoinTopDir(top_dir, dest_name)
      os.makedirs(os.path.dirname(dest_path), exist_ok=True)
      shutil.copy(src, dest_path)

      if src.endswith('icons.zip'):
        self.LocateIconFiles(top_dir, src)

  def LocateFcitx5Icons(self, top_dir: str, icons_zip: str) -> None:
    """Installs the Fcitx5 icons into the hicolor theme."""
    icon_dir = self.JoinTopDir(top_dir, FCITX5_ICON_DIR)
    os.makedirs(icon_dir, exist_ok=True)
    with zipfile.ZipFile(icons_zip) as icons:
      for member, name in FCITX5_ICONS.items():
        with open(os.path.join(icon_dir, name), 'wb') as f:
          f.write(icons.read(member))

  def LocateTranslation(self, top_dir: str, src: str) -> None:
    """Installs fcitx5-marinamoji-<lang>.mo into the locale directory."""
    lang = os.path.basename(src)[len('fcitx5-marinamoji-') : -len('.mo')]
    dest = self.JoinTopDir(
        top_dir, f'/usr/share/locale/{lang}/LC_MESSAGES/fcitx5-marinamoji.mo')
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    shutil.copy(src, dest)

  def LocateIconFiles(self, top_dir: str, icons_zip: str) -> None:
    """Locate icon files archived in icons.zip."""
    mozc_icons_dir = self.JoinTopDir(top_dir, self.mozc_icons_dir)
    ibus_icons_dir = self.JoinTopDir(top_dir, self.ibus_icons_dir)
    # Extract icons.zip to mozc_icons_dir.
    with zipfile.ZipFile(icons_zip) as icons:
      icons.extractall(mozc_icons_dir)

    # Copy mozc_icons_dir/*.png to ibus_icons_dir.
    os.makedirs(ibus_icons_dir, exist_ok=True)
    for icon in glob.glob(os.path.join(mozc_icons_dir, '*.png')):
      shutil.copy(icon, ibus_icons_dir)

    # Rename mozc.png to product_icon.png in ibus_icons_dir.
    shutil.move(os.path.join(ibus_icons_dir, 'mozc.png'),
                os.path.join(ibus_icons_dir, 'product_icon.png'))


def ParseArguments() -> argparse.Namespace:
  """Parse command line options."""
  parser = argparse.ArgumentParser()
  parser.add_argument('--inputs', nargs='+')
  # Lay out the marinamoji-fcitx5 package instead of the main one.
  parser.add_argument('--fcitx5', action='store_true')
  # For mozc_server, mozc_tool, mozc_renderer
  parser.add_argument('--mozc_dir', default='/usr/lib/marinamoji')
  # For icons
  parser.add_argument('--mozc_icons_dir', default='/usr/share/icons/marinamoji')
  # For marinamoji.xml (IBus component)
  parser.add_argument(
      '--ibus_component_dir', default='/usr/share/ibus/component'
  )
  # For ibus-engine-marinamoji. It's not dir but a file path.
  parser.add_argument(
      '--ibus_mozc_path',
      default='/usr/lib/ibus-marinamoji/ibus-engine-marinamoji'
  )
  # For ibus icons.
  parser.add_argument(
      '--ibus_mozc_install_dir', default='/usr/share/ibus-marinamoji'
  )
  # For mozc_emacs_helper
  parser.add_argument('--emacs_helper_dir', default='/usr/bin')
  # For mozc.el
  parser.add_argument(
      '--emacs_client_dir', default='/usr/share/emacs/site-lisp/emacs-mozc'
  )
  parser.add_argument('--output')
  return parser.parse_args()


def main():
  args = ParseArguments()
  packager = Packager(args)
  packager.PackageFiles(args.inputs, args.output)


if __name__ == '__main__':
  main()
