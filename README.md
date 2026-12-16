# gallery-core-cpp

Portable **C++98** core of RetroGallery, a photo and video gallery for the Nokia 808 PureView (Symbian Belle). No Symbian headers and no platform code: it builds with plain `g++ -std=gnu++98` and with the old GCC (GCCE) from the S60 3.2 SDK. No STL (a tiny own `gl::Vec` / `gl::Str`).

## Modules (`core/`)

| File | What |
|---|---|
| `gtypes.h` | `gl::Vec`, small string and hash helpers, integer types. |
| `exif.*` | JPEG reader: size, orientation, date, and the camera's own preview (EXIF IFD1) so a 38 MP photo never has to be decoded for a thumbnail. |
| `exiftags.*` | Every EXIF tag (IFD0, Exif, GPS, Interop, IFD1) named and formatted for an "All EXIF" list. |
| `mp4info.*` | MP4 / 3GP / MOV header parser: duration, frame size and rotation, from the first bytes of a file. |
| `media.*` | The library of photos and videos: folders, dated sorting, albums (camera folders merged), favourites, album hide rules, a binary index file, grid layout in dated sections. |
| `thumbcache.*` | A disk cache of 96x96 RGB565 thumbnails in one file (one seek + one read), with an index. |
| `trash.*` | "Recently Deleted": 30-day trash index with days left. |
| `imgops.*`, `render.*`, `history.*` | Photo editing maths: adjustments, curves, colour mix, crop, rotate, straighten, strip renderer for big photos, undo/redo and copy/paste of edits. |
| `gesture.*` | Touch maths: fling, pinch and double-tap zoom, pan limits. |
| `aa.*` | Anti-aliased shapes for a software painter. |

All of them take bytes or plain structs in and give structs out; the file and screen code is yours.

## Tests

```
sh tests/run.sh
```

Builds each `tests/test_<module>.cpp` with `-Wall -Wextra` and AddressSanitizer / UBSan. All 11 suites pass (aa 73, exif 56, exiftags 60, gesture 80, history 29, imgops 148, media 164, mp4info 23, render 45, thumbcache 49, trash 40 checks). The JPEG and MP4 fixtures in `tests/data/` are made up (`tools/make_test_jpegs.py`; the GPS values and dates in them are synthetic).

## Status

Used by RetroGallery, **verified on a real Nokia 808** inside that app. The core itself is unit-tested on a PC only. Not tested on other phones.

## Build for Symbian

Same toolchain as the other Symbian projects: S60 3.2 SDK + GCCE, see [symbian-s60v3-toolchain](https://github.com/RetroSym/symbian-s60v3-toolchain). Add the `core/*.cpp` files to an `.mmp`.

## Credit

If you build on this, a link back to this repository is appreciated.

## Licence

MIT, see `LICENSE`.
