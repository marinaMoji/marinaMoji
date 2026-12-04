#!/usr/bin/env python3
"""Fetches the data Bazel would otherwise download, for the Debian source package.

Writes <out>/<name>/ for each repository below, laid out so debian/rules can
pass it to --override_repository. URLs and checksums are read from
src/MODULE.bazel, so they cannot drift from the other builds.
"""

import argparse
import ast
import hashlib
import io
import pathlib
import shutil
import urllib.request
import zipfile

ICONS = [
    f'material_icon_{name}_{kind}'
    for name in ('dictionary', 'properties', 'tool')
    for kind in ('png', 'svg')
]
ARCHIVES = ['ja_usage_dict', 'zip_code_jigyosyo', 'zip_code_ken_all']


def repo_rules(module_bazel: pathlib.Path) -> dict:
    """Returns {name: keyword arguments} for the http_* calls in MODULE.bazel."""
    tree = ast.parse(module_bazel.read_text(encoding='utf-8'))
    constants = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.value, ast.Constant):
            constants[node.targets[0].id] = node.value.value

    def value(node):
        # Handles literals, lists, NAME and "..." % NAME.
        return eval(compile(ast.Expression(node), 'MODULE.bazel', 'eval'),
                    {'__builtins__': {}}, constants)

    rules = {}
    for node in ast.walk(tree):
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
                and node.func.id in ('http_file', 'http_archive')):
            args = {}
            for keyword in node.keywords:
                if keyword.arg in ('name', 'url', 'urls', 'sha256',
                                   'strip_prefix', 'downloaded_file_path'):
                    args[keyword.arg] = value(keyword.value)
            rules[args['name']] = args
    return rules


def download(rule: dict) -> bytes:
    url = rule.get('url') or rule['urls'][0]
    print(f'fetching {url}')
    with urllib.request.urlopen(url) as response:
        data = response.read()
    digest = hashlib.sha256(data).hexdigest()
    if digest != rule['sha256']:
        raise SystemExit(f'checksum mismatch for {url}: got {digest}')
    return data


def main() -> None:
    root = pathlib.Path(__file__).resolve().parents[1]
    if root.name == 'packaging':
        root = root.parent
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--module', type=pathlib.Path,
                        default=root / 'src/MODULE.bazel')
    parser.add_argument('--out', type=pathlib.Path, default=root / 'thirdparty')
    args = parser.parse_args()
    rules = repo_rules(args.module)

    for name in ICONS + ARCHIVES:
        rule = rules[name]
        target = args.out / name
        shutil.rmtree(target, ignore_errors=True)
        target.mkdir(parents=True)
        (target / 'REPO.bazel').touch()
        data = download(rule)
        if name in ICONS:
            filename = rule['downloaded_file_path']
            (target / 'file').mkdir()
            (target / 'file' / filename).write_bytes(data)
            (target / 'file' / 'BUILD').write_text(
                'filegroup(\n    name = "file",\n'
                f'    srcs = ["{filename}"],\n'
                '    visibility = ["//visibility:public"],\n)\n')
            continue
        prefix = rule.get('strip_prefix', '')
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            for info in archive.infolist():
                path = pathlib.PurePosixPath(info.filename)
                if info.is_dir():
                    continue
                if prefix:
                    path = path.relative_to(prefix)
                if '..' in path.parts or path.is_absolute():
                    raise SystemExit(f'unsafe path in archive: {info.filename}')
                (target / path).parent.mkdir(parents=True, exist_ok=True)
                (target / path).write_bytes(archive.read(info))
        if name == 'ja_usage_dict':
            continue  # ships its own BUILD file
        csv = 'KEN_ALL.CSV' if name == 'zip_code_ken_all' else 'JIGYOSYO.CSV'
        (target / 'BUILD.bazel').write_text(f'exports_files(["{csv}"])\n')


if __name__ == '__main__':
    main()
