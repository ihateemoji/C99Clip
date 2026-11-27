# C99Clip

Minimal C99 CLAP soft clipper with a lightweight X11 GUI.

![screenshot](imgs/C99Clip.jpeg?raw=true)

## Build

All you need is:

- C99 compiler (`gcc` or `clang`)
- X11 development headers (`libx11-dev` on Debian/Ubuntu)

CLAP is included as a git submodule, so all you need is to clone this repository:
```bash
git clone --recurse-submodules https://github.com/ihateemoji/C99Clip
```
and then simply build the code with 
```bash
make            
```
which will produce a `C99Clip.clap` binary. You could install this binary manually or let make copy it for you into `~/.clap/C99Clip.clap` via 
```bash
make install
```
Then rescan plugins in any CLAP host (Bitwig, Reaper, Ardour, …).

PS: If you are like me and forget `--recurse-submodules` 9/10 times, you can just cd into the cloned directory and
```bash
git submodule update --init --recursive
```

## Theming

Colours are simple `#define`s in `src/clipper.h`.  
Pre-made themes live in `themes/` as patches (Amber CRT, Nord, Vintage Green, Gruvbox Dark, Dracula).  
See `THEMING.md` for how to apply them and how to create new ones.
