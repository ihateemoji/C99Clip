/*
 * C99Clip — minimal C99 CLAP soft clipper
 * =======================================
 * Soft-clips peaks above a threshold, never exceeding a ceiling.
 * GUI shows live peak reduction in dB.
 *
 * Style deliberately matches C99Gonio (pure C99 + lightweight X11).
 *
 * Parameters
 * ----------
 * Threshold (dB) — the level at which soft clipping begins. Signals
 *                  below this pass through unchanged.
 * Ceiling   (dB) — the absolute maximum output level. The soft curve
 *                  asymptotically approaches this value and never
 *                  exceeds it.
 * Reduction (dB) — display-only. Shows how much the current peaks are
 *                  being reduced relative to the threshold/ceiling.
 */

#ifndef CLIPPER_DOT_H
#define CLIPPER_DOT_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

#include <clap/clap.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846264338327950288
#endif

/* ---- identity ---------------------------------------------------------- */

#define CL_MAGIC        0x434C5031u  /* "CLP1" */
#define CL_VERSION      1u

#define CL_GUI_W        280
#define CL_GUI_H        220

/* ---- colours (RGB 0-255) ---------------------------------------------- */

#define CL_BG_R    18
#define CL_BG_G    20
#define CL_BG_B    24
#define CL_FG_R   230
#define CL_FG_G   234
#define CL_FG_B   240
#define CL_ACC_R   70
#define CL_ACC_G  200
#define CL_ACC_B  220
#define CL_RED_R  220
#define CL_RED_G   90
#define CL_RED_B   90
#define CL_BAR_R   28
#define CL_BAR_G   30
#define CL_BAR_B   36
#define CL_DIM_R   90
#define CL_DIM_G   96
#define CL_DIM_B  110

/* ---- parameters -------------------------------------------------------- */

enum {
    PARAM_THRESHOLD = 0,
    PARAM_CEILING,
    PARAM_COUNT
};

/* ---- state ------------------------------------------------------------- */

typedef struct {
    uint32_t magic;
    uint32_t version;
    float    threshold_db;   /* where soft clip begins */
    float    ceiling_db;     /* hard maximum           */
} cl_state_t;

/* ---- plugin instance --------------------------------------------------- */

typedef struct {
    clap_plugin_t plugin;
    const clap_host_t *host;
    const clap_host_log_t *host_log;
    const clap_host_params_t *host_params;
    const clap_host_state_t *host_state;
    const clap_host_gui_t *host_gui;
    const clap_host_posix_fd_support_t *host_fd;
    const clap_host_timer_support_t *host_timer;

    cl_state_t st;
    double     sr;
    int        active;
    int        processing;

    /* smoothed peak reduction for the GUI (dB, positive = reduction) */
    volatile float reduction_db;

    /* parameter change notification to host */
    int        param_dirty;

    /* X11 */
    Display   *dpy;
    Window     win;
    GC         gc;
    Pixmap     back;
    int        back_w, back_h;
    int        gui_w, gui_h;
    int        gui_created;
    int        gui_visible;
    int        xfd;
    clap_id    timer_id;

    /* simple drag state */
    int        dragging;     /* 0=none, 1=threshold, 2=ceiling */
    int        drag_y0;
    float      drag_v0;
} cl_plug_t;

void cl_state_default(cl_state_t *st);
void cl_clamp(cl_state_t *st);

extern const clap_plugin_gui_t cl_gui_ext;
extern const clap_plugin_posix_fd_support_t cl_posix_fd_ext;
extern const clap_plugin_timer_support_t cl_timer_ext;
void cl_gui_redraw(cl_plug_t *plug);

/* linear <-> dB helpers */
static inline float db_to_lin(float db) {
    return powf(10.0f, db * 0.05f);
}
static inline float lin_to_db(float lin) {
    if (lin < 1e-12f) return -120.0f;
    return 20.0f * log10f(lin);
}

#endif /* CLIPPER_DOT_H */
