# Theming C99Clip

All colours used by the X11 GUI live in `src/clipper.h` as simple `#define`s.

## Colour constants

| Constant   | Default RGB   | Used for                |
|------------|---------------|-------------------------|
| `CL_BG_*`  | 18, 20, 24    | Window background       |
| `CL_FG_*`  | 230, 234, 240 | Main text               |
| `CL_ACC_*` | 70, 200, 220  | Accent / low reduction  |
| `CL_RED_*` | 220, 90, 90   | Reduction bar & high GR |
| `CL_BAR_*` | 28, 30, 36    | Meter background        |
| `CL_DIM_*` | 90, 96, 110   | Secondary text          |

All values are 8-bit (0–255).

## Themes

Themes live in the `themes/` directory as unified diff patches against the default colour block in `src/clipper.h`. Apply one before building:

```bash
patch -p0 < themes/amber-crt.patch
make clean && make
```

To return to the default theme:

```bash
git checkout -- src/clipper.h
```

Other user-contributed themes are always welcome — open a PR that adds a
new `.patch` file under `themes/` (and a screenshot under `imgs/` with an appropriate change to `THEMING.md`).

### Amber CRT

![screenshot](imgs/C99Clip_AmberCRT.jpeg?raw=true)

```bash
patch -p0 < themes/amber-crt.patch
```

### Nord

![screenshot](imgs/C99Clip_Nord.jpeg?raw=true)

```bash
patch -p0 < themes/nord.patch
```

### Vintage Green

![screenshot](imgs/C99Clip_Vintage%20Green.jpeg?raw=true)

```bash
patch -p0 < themes/vintage-green.patch
```

### Gruvbox Dark

![screenshot](imgs/C99Clip_gruvbox-dark.jpeg?raw=true)

```bash
patch -p0 < themes/gruvbox-dark.patch
```

### Dracula

![screenshot](imgs/C99Clip_dracula.jpeg?raw=true)

```bash
patch -p0 < themes/dracula.patch
```

## How to create a new theme

1. Edit the `#define`s in `src/clipper.h`.
2. Generate a patch:
   ```bash
   git diff src/clipper.h > themes/my-theme.patch
   ```
3. Rebuild to test:
   ```bash
   make clean && make
   ```
4. Replace your old `C99Clip.clap` binary with the one you just built and rescan plugins in your DAW.
