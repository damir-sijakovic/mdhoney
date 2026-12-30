# Changelog

## [0.8.0] - 2026-12-30

### Added

- Images from the web. They download in the background, with a spinner in their place, into
  a folder in `/tmp` that is deleted when mdhoney closes. This needs `curl`. "Load web images" in the right-click menu turns it off, and
  `--web-images` and `--no-web-images` override it for one run. If a download fails, a box
  with "Can't download image" is shown.

### Changed

- Missing images and formats that can't be shown are replaced by their alt text. Before, they left
  a gap.

## [0.7.0] - 2026-12-29

### Added

- A System theme that follows the desktop's light/dark setting. It is the default.
- `--light` and `--system` options.

### Changed

- What you choose in the right-click menu is remembered: the theme and Grayscale. So is the
  theme set with `t`.
- Emoji in a document's heading are left out of the window title.
- Building now needs the D-Bus development package.

## [0.6.0] - 2026-12-29

The first numbered version.

### Added

- `make install` and `make uninstall`, for one user or system-wide.
- An app icon and desktop entry, so mdhoney shows up in the applications menu and under
  "Open with" for Markdown files.
- A man page.
- `generate-deb.sh` and `generate-rpm.sh`, which make Debian/Ubuntu and Fedora packages.
- `--version`.
- Smoke tests (`make check`), and automatic builds on GitHub.

### Changed

- The build uses plain `make` instead of CMake.
- Mistyped options are reported as errors. Before, they were taken as file names.
- `--png` exits with an error code when the image can't be written.

### Fixed

- A crash when `--zoom` or `--scroll` was given something other than a number.

[0.8.0]: https://github.com/damir-sijakovic/mdhoney/releases/tag/v0.8.0
[0.7.0]: https://github.com/damir-sijakovic/mdhoney/releases/tag/v0.7.0
[0.6.0]: https://github.com/damir-sijakovic/mdhoney/releases/tag/v0.6.0
