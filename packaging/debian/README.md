# Debian source packaging (archive readiness)

This directory is the Debian *source* package for marinaMoji
([#161](https://github.com/marinaMoji/marinaMoji/issues/161)).

It is **not** the path that ships today’s GitHub Releases `.deb` or the
third-party apt repo — those stay in [`../linux/`](../linux/).

## Status

| Item | Issue | Status |
| --- | --- | --- |
| `debian/` scaffold | #52 | Done |
| Offline build with Debian's Bazel and `-dev` packages | #53 | Done on sid, amd64 and arm64 |
| Maintainer QA (Docker smoke, sbuild notes) | #55 | Docker path; sbuild untried |
| `+ds1` orig + `orig-thirdparty` component | #52/#53 | Done, see [DFSG.md](DFSG.md) |
| Split: common, IBus, Fcitx5 | #59 | Done |
| AppStream screenshots | #58 | Optional later |
| Sponsor / NEW | #61 | Later |

Remaining archive issues are listed in [DFSG.md](DFSG.md).

## How to use

```bash
bash packaging/debian/qa/docker_qa.sh
```

See [README.source](README.source) for the individual steps.

## Related

* [DFSG.md](DFSG.md): orig layout, build approach, open issues
* [third_party/](third_party/): Bazel stand-ins for system libraries
* [qa/](qa/): maintainer QA
* [offline/](offline/): older Bazel vendor-mode scripts, no longer used here
* [../linux/](../linux/): third-party apt `.deb` (unchanged)
