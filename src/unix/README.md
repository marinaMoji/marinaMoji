# unix

Directory for the Linux clients and packages.

## Directories

*   [emacs](emacs/): Emacs client and a helper binary to
    communicate with the Mozc converter server process.
*   [ibus](ibus/): Linux client and configuration files
    for [Ibus](https://github.com/ibus/ibus) input method framework
    (official packaged frontend).
*   [fcitx5](fcitx5/): [Fcitx5](https://fcitx-im.org/) addon
    (`fcitx5-marinamoji.so`) with floating GTK toolbar, shipped as
    `//unix:fcitx5_package` → `marinamoji-fcitx5` (Depends on `marinamoji`
    + `fcitx5`). Notes:
    [docs/FCITX5_SPIKE.md](../../docs/FCITX5_SPIKE.md),
    [docs/FCITX5_COMMANDS.md](../../docs/FCITX5_COMMANDS.md),
    [docs/GTK_TOOLBAR.md](../../docs/GTK_TOOLBAR.md).
