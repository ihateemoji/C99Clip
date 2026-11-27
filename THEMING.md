# Theming C99Clip

All colours used by the X11 GUI live in `src/clipper.h` as simple `#define`s.

Change the RGB values, recompile, and you have a new theme.

## Colour constants

| Constant     | Default RGB   | Used for                     |
|--------------|---------------|------------------------------|
| `CL_BG_*`    | 18, 20, 24    | Window background            |
| `CL_FG_*`    | 230, 234, 240 | Main text                    |
| `CL_ACC_*`   | 70, 200, 220  | Accent / low reduction       |
| `CL_RED_*`   | 220, 90, 90   | Reduction bar & high GR      |
| `CL_BAR_*`   | 28, 30, 36    | Meter background             |
| `CL_DIM_*`   | 90, 96, 110   | Secondary text               |

All values are 8-bit (0–255).

After editing, rebuild with `make clean && make`.
