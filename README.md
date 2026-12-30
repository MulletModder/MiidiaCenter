# Mii-dia Center

Books, comics, films and music in a revolving 3D room, for the Nintendo 3DS. One file runs on the New 3DS and the older models.

![The room, the storage screen and the TV](docs/screens.png)

## Install

Scan this code in FBI (Remote Install > Scan QR Code) on a 3DS with custom firmware:

![Install QR code](docs/install_qr.png)

It downloads `MiidiaCenter.cia` from the [`install`](../../tree/install) branch.

## Add your files

The [website](https://mulletmodder.github.io/MiidiaCenter/) takes books, comics, videos and songs, shrinks videos to 3DS size, writes subtitles, and sends everything over Wi-Fi in a queue. On the 3DS open Shelf > Add > Start Wi-Fi adding. Files can also be copied to `/3ds/MiidiaCenter` on the SD card.

- Books: epub, pdf, docx, txt, html, md, rtf, odt, fb2
- Comics: cbz, zip, pdf, or a folder of pictures
- Videos: mp4 (the website converts mkv, webm and mov)
- Music: mp3, m4a, ogg, opus, flac, wav

[How to use it](docs/HOW_TO_USE.txt) covers everything else.

## Branches

- `main`: the source code of the app and the website
- `install`: the install file that the QR code downloads
- `web`: the published website, made by `online/build.py`

## Build

`tools/build_libs.sh`, then `make` in the devkitpro/devkitarm Docker image, then `tools/make_cia.sh`.
Art and examples: `art/room.py` (Blender's Python module), `tools/mkassets.py`, `tools/books.py`, `tools/comics.py`, `tools/music.py`, `tools/logo.py`.
Web pages: `romfs/web` is what the 3DS serves while Wi-Fi adding is on, `online` is the page for a web host (`online/build.py`). Both write subtitles in the browser with `subs.js`, which fetches transformers.js, ONNX Runtime Web, Silero VAD and Whisper base from the npm registry. The `online` page also shrinks videos: `online/shrink.js` with Mediabunny (npm registry) and x264 (`online/x264`, GPL 2 or later, built by `build.sh`).
PC test build: `host/build.sh`.

## Licence

Mii-dia Center is licensed under the GNU AGPL v3 or later, because it includes MuPDF. The licences of the other parts and the credits for the example media are in `romfs/legal/NOTICES.txt`.
