# GQview

A small, fast image viewer for Linux and X11: single-click browsing, thumbnails,
zoom, full screen, slideshows, collections and duplicate search.

This is an unofficial continuation of GQview 2.1.5 by John Ellis, whose last
release was in December 2006. It runs on GTK3, and has many fixes and additions.

![GQview main window](.github/screenshot.png)

## Features

- Folder list or tree, with files as a list or as thumbnails
- Copy, move, rename and delete, including several files at once
- Full screen, slideshow, and zoom with panning
- Compare two to four images side by side, moving and zooming together
- Animated GIF and WebP images
- Histogram
- Collections: saved sets of images from any folder
- Find duplicates by name, size, date, dimensions or similar content, also when
  one copy is rotated
- Search by name, size, date, dimensions, similarity or keywords
- Color profiles, embedded in the image or chosen by you (optional)
- EXIF display, and the embedded JPEG previews in raw files
- Pan view: a whole folder as a timeline, calendar or grid
- Printing, and your own commands for external editors
- LIRC remote control (optional)

## Building

You need GTK 3.22 or newer, a C compiler, autoconf, automake, gettext and
pkg-config. On Debian and Ubuntu:

```sh
sudo apt install build-essential autoconf automake gettext pkg-config libgtk-3-dev
sudo apt install liblcms2-dev   # optional, for color profiles
sudo apt install liblirc-dev    # optional, for remote control
```

Then, in a clone of this repository:

```sh
autoreconf -fi
./configure
make
sudo make install
```

Skip `autoreconf` when building from a release tarball. `make uninstall` removes
the program again. Translations and the built-in help only work once GQview is
installed.

| Option | Effect |
|---|---|
| `--prefix=DIR` | Install somewhere other than `/usr/local` |
| `--disable-lirc` | Build without remote control, even if LIRC is installed |
| `--without-lcms` | Build without color profiles |

Color profiles are off by default. Turn them on with the color button at the
bottom of the window, and set your screen's profile in Preferences > Advanced.
GQview reads the profile embedded in JPEG, TIFF, PNG, WebP, AVIF and HEIC files;
other formats use the input profile you choose.

## More image formats

GQview opens every format your system has a gdk-pixbuf plug-in for. JPEG, PNG,
TIFF, GIF and BMP usually work out of the box. For others, install the plug-in;
GQview finds it at the next start, no rebuild needed. On Ubuntu 24.04:

| Format | Packages |
|---|---|
| WebP | `webp-pixbuf-loader` |
| AVIF | `libavif-gdk-pixbuf` |
| HEIC (iPhone photos, camera HIF files) | `heif-gdk-pixbuf libheif-plugin-libde265` |
| SVG | `librsvg2-common` |

Package names differ in other distributions. EXIF data and
embedded color profiles are read from all of these except SVG. HDR images in
AVIF and HEIC files (PQ and HLG) are converted to normal brightness and color.

Raw files need no plug-in: GQview shows the JPEG that the camera stored inside.
It does not develop the raw data itself, so a file without such a JPEG is not
shown. Read are CR2, CR3, CRW, NEF, NRW, RAF, ARW, SR2, RW2, RWL, SRW, 3FR, ERF,
ORF, PEF and DNG files.

## Using it

```sh
gqview                    # current folder
gqview ~/Pictures         # a folder or an image
gqview --help             # all options
```

| Key | Action | Key | Action |
|---|---|---|---|
| Page Down / Page Up | Next / previous image | `F` | Full screen |
| `=` / `-` | Zoom in / out | `S` | Slideshow |
| `Z` / `X` | Original size / fit window | `D` | Find duplicates |
| `Ctrl+I` / `Ctrl+L` | Thumbnails / list | `F3` | Search |
| `Ctrl+E` | EXIF sidebar | `Ctrl+J` | Pan view |
| `M` | Compare images | `G` | Histogram |

The full list is in [README](README) and under Help > Keyboard shortcuts. To
change a shortcut, edit `~/.gqview/accels` while GQview is closed.

For remote controls, see [README.lirc](README.lirc). The manual is in [doc](doc).

## Changed since 2.1.5

- GTK3 instead of GTK2
- "Set as wallpaper" is gone
- Shortcuts can no longer be changed by pressing a key over a menu item

[ChangeLog](ChangeLog) has the details. Settings, collections and shortcuts from
2.1.5 are kept in the same place, `~/.gqview`.

Not yet tried on Wayland, with a real remote control, or on real HiDPI and
multi-monitor setups. Reports are welcome.

## Credits and license

GQview was written by John Ellis, with many translators and contributors listed
in [README](README). LIRC support is based on a patch by Matteo Beniamino.

Released under the GNU General Public License, see [COPYING](COPYING). There is
no warranty of any kind.
