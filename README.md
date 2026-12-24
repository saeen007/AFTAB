# AFTAB

Custom firmware for the M-VAVE FM-1: a Roland S-1 / SH-101 style groovebox (synth with 2-7 voice unison, a bass lane, FM or a drone, drums,
sequencer, arpeggiator, FX, live mutes and FX on the lanes page, 16 song slots, 30 factory sounds plus a minimal bank). *Aftab* means "sun".

## Cheat sheet
[One-page PDF](https://saeen007.github.io/AFTAB/AFTAB-cheatsheet.pdf) of the controls (page: `docs/cheatsheet.html`).

## Intro video
[Watch the 40 second intro](https://saeen007.github.io/AFTAB/aftab_intro.mp4) (also embedded on the project page).

## Project page
Live emulator, screenshots and manual: https://saeen007.github.io/AFTAB/ (docs in `docs/`, manual in `docs/MANUAL.md`).
AFTAB Studio, to see your FM-1 live and record video, WAV or MP3: https://saeen007.github.io/AFTAB/studio/
To enable it: Settings -> Pages -> Deploy from a branch -> `main` / `/docs`.

## What's new
See [CHANGELOG.md](CHANGELOG.md).

## Compatibility
AFTAB keeps its own sounds and sequences. It does not read projects or samples made by other firmwares.

## Releases
`./release.sh X.Y.Z` builds, stores the build and publishes a GitHub Release with the CHANGELOG notes.

## Staying in sync
    git clone https://github.com/saeen007/AFTAB ~/AFTAB
    ~/AFTAB/sync.sh build      # pull the latest source into ~/fm1-base/aftab and build it

## Build
AFTAB lives in the `aftab/` folder and builds on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal.

    git clone --recursive https://github.com/charlesvestal/fm1-base ~/fm1-base
    git clone <this repo> /tmp/aftab-src && cp -r /tmp/aftab-src/aftab ~/fm1-base/
    cd ~/fm1-base
    JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK python3 tools/build.py aftab
    python3 tools/build.py aftab --host     # host simulator

Test `aftab.fwsc` in the fm1-base browser emulator before flashing. **Back up your stock firmware first and flash an
older unit first; newer-flash units may brick. Use at your own risk.**

## Licence
The firmware as a whole is distributed under **GPL-3.0** (`LICENSE`). Files that came from fm1-base keep their
`SPDX-License-Identifier: MPL-2.0` header and stay under MPL-2.0 (`LICENSES/MPL-2.0.txt`); MPL-2.0 section 3.3 allows
them to be combined into a GPL larger work. fm1-base's own licensing and credits are in its repository.

## Download
The latest tested build is `releases/aftab.fwsc`. Back up your stock firmware first and flash an older unit first.
