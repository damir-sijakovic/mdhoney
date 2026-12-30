# mdhoney

A small, fast Markdown reader for Linux. No Electron, no web view.

Markdown is converted to HTML by [md4c](https://github.com/mity/md4c), laid out by
[litehtml](https://github.com/litehtml/litehtml), and drawn by
[NanoVGX](third_party/nanovgx) with OpenGL ES 3. NanoVGX is a fork of
[NanoVG](https://github.com/memononen/nanovg) with multi-stop gradients, a grayscale mode and
leak fixes.

![mdhoney in the light and dark themes](resources/screenshot.png)

## Build

You need GNU Make, pkg-config, a C++17 compiler, and the development packages for GLFW,
OpenGL ES, fontconfig and D-Bus.

On Debian or Ubuntu:

```sh
sudo apt install make pkg-config g++ libglfw3-dev libgles-dev libfontconfig-dev \
    libdbus-1-dev
```

On Fedora:

```sh
sudo dnf install make gcc-c++ 'pkgconfig(glfw3)' 'pkgconfig(glesv2)' 'pkgconfig(fontconfig)' \
    'pkgconfig(dbus-1)'
```

Then:

```sh
make -j$(nproc)
./build/mdhoney samples/sample.md
```

All other dependencies are included in `third_party/`, so a fresh clone builds as is.
`make clean` removes the build output.

`make check` runs the tests: it checks the command line options and renders the samples. Without a
display it uses `xvfb-run`. GitHub runs the same tests on Ubuntu and Fedora for every push to `main`
and every pull request.

## Install

Build first, then:

```sh
make install         # for you only, in ~/.local
sudo make install    # for all users, in /usr/local
```

This installs the program, a man page (`man mdhoney`), and a desktop entry with an icon, so
mdhoney appears in your applications menu and under "Open with" for Markdown files.

Set `PREFIX` to install somewhere else. To uninstall, run `make uninstall` with the same `sudo`
or `PREFIX` you installed with.

Keep the source folder if you can: a copy installed this way loads its last-resort fonts from
there when no system fonts are found. The packages below include their own copy.

## Packages

Both scripts write to `packages/` and take the version from the `VERSION` file.

| Script | Makes | Needs |
|---|---|---|
| `./generate-deb.sh` | `.deb` for Debian and Ubuntu | the build packages above and `dpkg-dev` |
| `./generate-rpm.sh` | `.rpm` for Fedora | podman or docker, or `rpm-build` on Fedora itself |

- **Compatibility:** a package needs a system at least as new as the one it was built on. The RPM
  is built in a container of the latest Fedora. To target an older release, set the image:
  `RPM_IMAGE=registry.fedoraproject.org/fedora:<release> ./generate-rpm.sh`.
- **Maintainer:** the `.deb` stores your git name and email. Set `DEB_MAINTAINER="Name <email>"`
  to use something else.

To release a new version, update `VERSION`, `CHANGELOG.md` and the `<releases>` list in
`resources/io.github.damir_sijakovic.mdhoney.metainfo.xml`. `make check` fails if they don't match.

## Usage

```
mdhoney [file.md[#heading]] [--light|--dark|--system] [--grayscale] [--serif]
        [--web-images|--no-web-images] [--zoom F] [--find TEXT] [--size WxH] [--scroll PX] [--png out.png]
mdhoney --help | --version
```

With no file, mdhoney shows a welcome page with the key list. You can also drop a file onto the
window. `file.md#heading` opens the file at that heading. `--png` renders one frame to an image
and exits, which is handy for scripts and tests.

| Key | Action |
|---|---|
| Space, PgDn / Shift+Space, PgUp | Page down / up |
| ↓ `j` / ↑ `k`, mouse wheel | Scroll (smooth) |
| Home `g` / End `G` | Top / bottom |
| Backspace, Alt+← / Alt+→, mouse back/forward buttons | History back / forward |
| Ctrl+F (or F3), then Enter / Shift+Enter | Find in page, next / previous match; Esc closes |
| Drag / double click / triple click / Shift+click | Select text / a word / a paragraph / extend |
| Ctrl+C / Ctrl+A | Copy selection / select all |
| Right click | Menu: Light, Dark, System, Grayscale, Load web images |
| Ctrl + / Ctrl − / Ctrl 0, Ctrl+wheel | Zoom in / out / reset |
| `t` | Light / dark theme (remembered) |
| `f` | Sans / serif body font |
| `r` | Reload |
| `q` | Quit |
| Esc | Close the menu or find bar, clear the selection, or quit |

You can also drag the scrollbar.

## Features

- **Markdown:** CommonMark plus GitHub extensions: tables (with column alignment), task lists,
  strikethrough and autolinks. Inline HTML such as `<kbd>` and `<mark>` works too.
- **Links:**
  - `#heading` links jump within the page. Headings get GitHub-style ids.
  - Relative links to `.md` files open in mdhoney, with back/forward history.
  - Web links and other files open with `xdg-open`.
- **Live reload:** the file reloads when it changes on disk, keeping your scroll position. You
  can keep it open next to your editor.
- **Themes:** "honey" light and dark themes, a centred reading column, and zoom that keeps
  your place.
- **Menu:** right-click opens a small menu with Light, Dark, System, Grayscale and Load web
  images.
  System follows your desktop's light/dark setting, and switches when it does. What you
  choose here is remembered in `~/.config/mdhoney/settings`. `--light`, `--dark`, `--system`,
  `--grayscale`, `--web-images` and `--no-web-images` apply to one run only. `--png` ignores the remembered choices, so scripts always
  get the same image.
  Grayscale is done in the NanoVGX shader, so images turn grey too.
- **Selection and copy:**
  - Drag to select. When you drag past the top or bottom edge, the page scrolls.
  - Double-click selects a word, triple-click a paragraph, and Shift+click extends the
    selection.
  - Copied text keeps the page structure: wrapped lines join with spaces, paragraphs and code
    lines are separate lines, and table cells are separated by tabs.
  - A plain click still follows links. A drag that starts on a link selects text instead.
- **Find in page:** case-insensitive, and the search updates as you type. All matches are
  highlighted, the current one in orange, with an "n / m" counter. Text you've selected becomes
  the starting search.
- **Fonts:** your system fonts through fontconfig, with automatic fallback fonts for symbols
  and CJK text. Monitor scaling is taken into account.
- **Images:** local images, with paths relative to the Markdown file, and images from the web.
  - Web images download in the background with `curl`, with a spinner in their place until they
    arrive. They go into a private folder in `/tmp`, which is deleted when mdhoney closes.
  - If a download fails, a box with "Can't download image" takes its place, linked to the image.
  - Other images that can't be shown are replaced by their alt text: missing files, formats mdhoney
    can't read, and web images when they are turned off.
  - The server of a web image can see your IP address and when you opened the page. To stop that,
    turn off "Load web images" in the right-click menu.
  - With `--png`, web images are only loaded if you add `--web-images`.

## Project layout

```
src/main.cpp              window, input, navigation, history, live reload, scrollbar, menu, find bar
src/textindex.cpp         text runs from the litehtml layout: hit testing, selection, copy, search
src/container_nanovg.cpp  litehtml drawing container: fonts, text, boxes, borders, images, gradients
src/markdown.cpp          md4c -> HTML, heading ids, task list boxes
src/fonts.cpp             fontconfig font discovery
src/settings.cpp          remembers what was chosen in the menu
src/web_images.cpp        downloads images from the web
src/system_theme.cpp      the desktop's light/dark preference, over D-Bus
src/theme.h               light and dark stylesheets
samples/                  sample documents
resources/                app icon, desktop entry, software centre metadata, man page, screenshot
tests/                    smoke tests, run by "make check"
Makefile                  build and install
generate-deb.sh           makes the Debian/Ubuntu package
generate-rpm.sh           makes the Fedora package
VERSION                   version number for the packages and man page
third_party/md4c          md4c 0.5.2, unmodified
third_party/litehtml      litehtml, unmodified
third_party/nanovgx       NanoVGX, our NanoVG fork (see its README)
```

## How links are handled

1. **Click:** litehtml works out which link was clicked and calls the container's
   `on_anchor_click`, which passes the `href` to mdhoney.
2. **Click or drag:** a plain click follows the link. A drag that starts on a link selects text
   instead, and the click is cancelled.
3. **Deferred:** the link is stored and handled on the next pass of the main loop, not inside
   litehtml's click handler. Handling it immediately would replace the page while litehtml is
   still processing the click.
4. **By type** (`handle_link` in `src/main.cpp`):
   - `#heading` scrolls to the element with that id (or the heading whose anchor matches) and
     adds a history entry, so Backspace returns you.
   - `http://`, `https://` and `mailto:` open in your default app through `xdg-open`. It's
     started directly, not through a shell, so characters in a URL can't run commands.
   - Relative paths and `file://` links to Markdown files (`.md`, `.markdown`, `.mdown`, `.mkd`,
     `.txt`) open in mdhoney, relative to the current file, with back/forward history. A
     `#heading` part jumps to that heading, and `%20`-style escapes are decoded.
   - Any other local file opens with `xdg-open`.
5. **Files dropped** on the window go through the same path as a `file://` link.

**Caution:** the last rule means a Markdown file can link to a local script or `.desktop`
file. Clicking it hands that file to your desktop's default app, which on some desktops can run
it. Only one click is needed, so be careful with links in Markdown from untrusted sources.

## How selection works

litehtml lays out text but has no notion of selection. After each layout, mdhoney walks
litehtml's element tree in reading order. litehtml keeps one element per word and per space, so
each one is recorded with its position, font and enclosing block. The selection highlight, the
copied text and find-in-page all use that index. Character positions inside a word are measured
with the same font NanoVGX draws it with.

## Not supported yet

- **Syntax highlighting in code blocks.**
- **SVG and WebP images**, which includes most README badges. Their alt text is shown.
- **Colour emoji:** the font rasteriser (stb_truetype) can't draw colour glyphs.
- **Complex scripts:** no text shaping, so Arabic and Indic scripts don't render correctly.
- **Wide code lines** wrap instead of scrolling sideways.

## Licences

mdhoney is released under the MIT licence, see [LICENSE](LICENSE). That covers the code in
`src/`. It includes these third-party libraries, each under its own licence:

| Library | Licence | File |
|---|---|---|
| md4c | MIT | `third_party/md4c/LICENSE.md` |
| litehtml | BSD 3-clause | `third_party/litehtml/LICENSE` |
| gumbo (part of litehtml) | Apache 2.0 | `third_party/litehtml/src/gumbo/LICENSE` |
| NanoVG / NanoVGX | zlib (NanoVGX is marked as an altered version) | `third_party/nanovgx/LICENSE.txt` |
| Roboto fonts (fallback only) | SIL Open Font License | `third_party/nanovgx/example/LICENSE_OFL.txt` |

The app icon (`resources/icon.svg`) is in the public domain.
