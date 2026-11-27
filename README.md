# C99Clip

Minimal C99 CLAP soft clipper with a lightweight X11 GUI.

Shows live gain reduction in dB based on the current threshold and ceiling.

## Parameters

- **Threshold** (dB) — the level where soft clipping begins.  
  Anything below this is left completely untouched.  
  Lower the threshold to start softening peaks earlier.

- **Ceiling** (dB) — the absolute maximum output level.  
  The soft curve approaches this value asymptotically and never exceeds it.  
  This is the hard upper bound of the processed signal.

- **Reduction** (dB) — live display of how much the current peaks are being reduced.  
  Calculated from how far the signal goes over the threshold and how much the peak is actually lowered. Display only.

## Build

All you need is:

- C99 compiler (`gcc` or `clang`)
- X11 development headers (`libx11-dev` on Debian/Ubuntu)

CLAP headers are included under `third_party/`.

```bash
make
```

This produces `C99Clip.clap`. Install it with:

```bash
make install
```

Then rescan plugins in any CLAP host (Bitwig, Reaper, Ardour, …).

## GUI

Minimal dark X11 floating window:

- Live reduction meter and numeric readout
- Threshold and Ceiling values (drag vertically on the labels to adjust)
- Stays open until you explicitly close it (clicking other windows does not close it)
- Same visual language as C99Gonio

## Theming

Colours are simple `#define`s in `src/clipper.h`. Edit them and rebuild.  
See `THEMING.md` for details.

## Disclaimer

Inspired by the style of [C99Gonio](https://github.com/ihateemoji/C99Gonio).  
Very small, no oversampling, fixed soft curve. Use it as a starting point or a transparent peak tamer.
