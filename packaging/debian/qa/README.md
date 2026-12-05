# Debian QA (#55)

## Docker smoke test

From the repository root, with Docker running and your changes committed:

```bash
bash packaging/debian/qa/docker_qa.sh
```

It runs the whole chain in a clean `debian:sid` container: source package,
Build-Depends from `debian/control`, `dpkg-buildpackage` with the network
disconnected, install / purge of the three packages (using
`packaging/linux/install_test_deb.sh`, which also checks that Fcitx5 does not
pull in IBus), and `lintian`. Artefacts land in
`dist/debian-qa/built/`. Only the host's own architecture is built.

## sbuild + piuparts (Debian host)

```bash
bash packaging/debian/build_source_package.sh --with-dpkg-source
sbuild -d unstable dist/debian-source/marinamoji_*.dsc
sudo piuparts marinamoji*.deb
```

This path has not been tried yet.

## CI

`.github/workflows/debian.yml` runs the same script, on amd64 or arm64. It is
**started by hand only** (Actions tab, "Debian package (manual)", "Run
workflow"). It is not part of normal CI or of releases: no push, pull request,
tag or schedule triggers it, and nothing depends on it.
