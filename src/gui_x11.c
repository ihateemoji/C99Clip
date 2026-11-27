/*
 * C99Clip — minimal X11 GUI
 * Shows reduction, threshold and ceiling.
 * Drag vertically on the Threshold / Ceiling labels to adjust them.
 */

#include "clipper.h"

static unsigned long cl_col(int r, int g, int b) {
  /* Convert 8-bit RGB components into a 24-bit X11 pixel value.
    Inputs:
      <r,g,b> - red, green and blue components in the range 0..255
    Returns:
      <unsigned long> - packed colour suitable for
                                 XSetForeground / XFillRectangle */
    return ((unsigned long)r << 16) |
            ((unsigned long)g << 8) | (unsigned long)b;
}


static Drawable cl_dst(cl_plug_t *p) {
    /* Simple fallback to the window if the offscreen pixmap is missing.
        Inputs:
            <*cl_plug_t> - pointer to the instance of the plug in
        Outputs:
            <Drawable> - X11 Drawable object */
    /* if no offscreen pixmap we return the window itself */
    return p->back ? p->back : p->win;
}

static void cl_fill(cl_plug_t *p, int x, int y, int w, int h,
                                                    unsigned long col) {
    /* Draw a solid rectangle with specified position, dimensions, and colour.
        Inputs:
            <*cl_plug_t> - pointer to the instance of the plug in
            <int>        - x coordinate of the top-left corner
            <int>        - y coordinate of the top-left corner
            <int>        - width
            <int>        - height
            <long>       - rgb colour packed into unsigned long by cl_col */
    /* set the colour for the next draw call */
    XSetForeground(p->dpy, p->gc, col);
    /* draw the rectangle */
    XFillRectangle(p->dpy, cl_dst(p), p->gc, x, y, w, h);
}

static void cl_text(cl_plug_t *p, int x, int y, const char *s,
                                                unsigned long col) {
    /* Draw a null-terminated string at the given window coordinates.
       Inputs:
         <*cl_plug_t> - pointer to the instance of the plug in
         <int>        - x coordinate of the start of the string
         <int>        - y coordinate of the start of the string
         <*char>      - null-terminated string to draw
         <long>       - rgb colour packed into unsigned long by cl_col */
    /* set the colour for the next draw call */
    XSetForeground(p->dpy, p->gc, col);
    /* print out the string */
    XDrawString(p->dpy, cl_dst(p), p->gc, x, y, s, (int)strlen(s));
}

static void cl_ensure_back(cl_plug_t *p) {
    /* Routine that ensures that the offscreen pixmap is created.
        Drawing directly on a window at 60 fps creates nauseating flicker
        Inputs:
            <*cl_plug_t> - pointer to the instance of the plug-in */
    if (p->back && p->back_w == p->gui_w && p->back_h == p->gui_h)
        return;
    if (p->back)
        XFreePixmap(p->dpy, p->back);
    p->back   = XCreatePixmap(p->dpy, p->win, p->gui_w, p->gui_h,
                            DefaultDepth(p->dpy, DefaultScreen(p->dpy)));
    p->back_w = p->gui_w;
    p->back_h = p->gui_h;
}

static void cl_gui_paint(cl_plug_t *p) {
    /* Procedure that draws one full frame of the UI.
        Inputs:
          <*cl_plug_t> - pointer to the instance of the plug in */
    if (!p->dpy || !p->win) return;
    cl_ensure_back(p);
    /* define the list of colours */
    const unsigned long bg  = cl_col(CL_BG_R, CL_BG_G, CL_BG_B);
    const unsigned long fg  = cl_col(CL_FG_R, CL_FG_G, CL_FG_B);
    const unsigned long acc = cl_col(CL_ACC_R, CL_ACC_G, CL_ACC_B);
    const unsigned long red = cl_col(CL_RED_R, CL_RED_G, CL_RED_B);
    const unsigned long bar = cl_col(CL_BAR_R, CL_BAR_G, CL_BAR_B);
    const unsigned long dim = cl_col(CL_DIM_R, CL_DIM_G, CL_DIM_B);
    /* background */
    cl_fill(p, 0, 0, p->gui_w, p->gui_h, bg);
    /* title */
    cl_text(p, 16, 24, "C99Clip", fg);
    cl_text(p, 16, 42, "soft clipper", dim);
    /* reduction readout */
    char buf[64];
    float gr = p->reduction_db;
    snprintf(buf, sizeof(buf), "Reduction  %.1f dB", -gr);
    cl_text(p, 16, 78, buf, gr > 0.1f ? red : acc);
    /* reduction bar (0..12 dB scale) */
    int bar_y = 92;
    int bar_h = 16;
    int bar_w = p->gui_w - 32;
    cl_fill(p, 16, bar_y, bar_w, bar_h, bar);
    float frac = gr / 12.0f;
    if (frac > 1.0f) frac = 1.0f;
    if (frac < 0.0f) frac = 0.0f;
    int filled = (int)(frac * bar_w);
    if (filled > 0)
        cl_fill(p, 16, bar_y, filled, bar_h, red);
    /* threshold / ceiling */
    snprintf(buf, sizeof(buf), "Threshold  %.1f dB", p->st.threshold_db);
    cl_text(p, 16, 140, buf, fg);

    snprintf(buf, sizeof(buf), "Ceiling    %.1f dB", p->st.ceiling_db);
    cl_text(p, 16, 164, buf, fg);
    cl_text(p, 16, p->gui_h - 16, "drag labels to adjust", dim);
    /* blit */
    if (p->back)
        XCopyArea(p->dpy, p->back, p->win, p->gc,
                            0, 0, p->gui_w, p->gui_h, 0, 0);
    XFlush(p->dpy);
}

void cl_gui_redraw(cl_plug_t *p) {
    /* Request a full repaint if the GUI is currently visible.
        Inputs:
          <*cl_plug_t> - plugin instance
        Called after any state change that should be reflected on screen. */
    if (p->gui_visible)
        cl_gui_paint(p);
}

static bool gui_is_api_supported(const clap_plugin_t *plugin,
                            const char *api, bool is_floating) {
    /* CLAP GUI extension – report whether a given windowing API is supported.
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
         <*api>           - windowing API name string
         <is_floating>    - true when the host wants a floating window
       Returns:
         <bool> - true only for CLAP_WINDOW_API_X11 */
    (void)plugin;
    (void)is_floating;
    return !strcmp(api, CLAP_WINDOW_API_X11);
}

static bool gui_get_preferred_api(const clap_plugin_t *plugin,
                                    const char **api, bool *is_floating) {
    /* CLAP GUI extension – return the preferred windowing API.
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
         <**api>          - out parameter that receives the API name
         <*is_floating>   - out parameter that receives the
                                                    floating preference
       Returns:
         <bool> - always true;
            sets *api to CLAP_WINDOW_API_X11 and *is_floating to false */
    (void)plugin;
    *api = CLAP_WINDOW_API_X11;
    *is_floating = false;   /* embedded, same as C99Gonio */
    return true;
}

static bool gui_create(const clap_plugin_t *plugin, const char *api,
                                                        bool is_floating) {
    /* CLAP GUI extension – create the X11 window and associated resources.
       Inputs:
         <*clap_plugin_t> - the plugin instance
         <*api>           - requested windowing API (must be X11)
         <is_floating>    - ignored (always embedded)
       Returns:
         <bool> - true on success, false if the display cannot be opened or
                  the API is not X11
       Opens the default X display, creates a simple window of the default
       size, obtains a graphics context, selects the required event masks
       and registers the X11 file descriptor with the host so that events
       can be processed from the main thread. */
    (void)api; (void)is_floating;
    cl_plug_t *p = plugin->plugin_data;
    if (p->gui_created) return true;
    p->dpy = XOpenDisplay(NULL);
    if (!p->dpy) return false;
    int screen = DefaultScreen(p->dpy);
    unsigned long bg = cl_col(CL_BG_R, CL_BG_G, CL_BG_B);
    p->win = XCreateSimpleWindow(p->dpy, RootWindow(p->dpy, screen),
                                 0, 0, p->gui_w, p->gui_h, 0, bg, bg);
    /* backing store to reduce flicker */
    {
        XSetWindowAttributes wa;
        wa.backing_store = WhenMapped;
        XChangeWindowAttributes(p->dpy, p->win, CWBackingStore, &wa);
    }
    XStoreName(p->dpy, p->win, "C99Clip");
    XSelectInput(p->dpy, p->win,
                 ExposureMask | ButtonPressMask | ButtonReleaseMask |
                 PointerMotionMask | StructureNotifyMask);
    p->gc = XCreateGC(p->dpy, p->win, 0, NULL);
    p->xfd = ConnectionNumber(p->dpy);
    if (p->host_fd)
        p->host_fd->register_fd(p->host, p->xfd, CLAP_POSIX_FD_READ);
    if (p->host_timer)
        p->host_timer->register_timer(p->host, 16, &p->timer_id);
    p->gui_created = 1;
    p->gui_visible = 0;
    return true;
}

static void gui_destroy(const clap_plugin_t *plugin) {
    /* CLAP GUI extension – destroy the X11 window and free all resources.
       Inputs:
         <*clap_plugin_t> - the plugin instance
       Unregisters the CLAP timer and X11 fd, frees the GC / pixmap,
       destroys the window and closes the display.  All fields reset. */
    cl_plug_t *p = plugin->plugin_data;
    if (!p->gui_created) return;
    /* Unregister host callbacks *before* touching X11 resources */
    if (p->host_timer && p->timer_id) {
        p->host_timer->unregister_timer(p->host, p->timer_id);
        p->timer_id = 0;
    }
    if (p->host_fd && p->xfd >= 0) {
        p->host_fd->unregister_fd(p->host, p->xfd);
        p->xfd = -1;
    }
    if (p->dpy) {
        if (p->back) {
            XFreePixmap(p->dpy, p->back);
            p->back = 0;
        }
        if (p->gc) {
            XFreeGC(p->dpy, p->gc);
            p->gc = 0;
        }
        if (p->win) {
            XDestroyWindow(p->dpy, p->win);
            p->win = 0;
        }
        XCloseDisplay(p->dpy);
        p->dpy = NULL;
    }
    p->gui_created = 0;
    p->gui_visible = 0;
}

static bool gui_set_scale(const clap_plugin_t *plugin, double scale) {
    /* CLAP GUI extension – set a global UI scale factor.
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
         <scale>          - requested scale factor
       Returns:
         <bool> - always false */
    (void)plugin; (void)scale;
    return false;
}

static bool gui_get_size(const clap_plugin_t *plugin, uint32_t *width,
                                                        uint32_t *height) {
    /* CLAP GUI extension – report the current window size.
       Inputs:
         <*clap_plugin_t> - the plugin instance
         <*w,*h>          - out parameters that receive width and height
       Returns:
         <bool> - always true */
    const cl_plug_t *p = plugin->plugin_data;
    *width  = p->gui_w;
    *height = p->gui_h;
    return true;
}

static bool gui_can_resize(const clap_plugin_t *plugin) {
    /* CLAP GUI extension – indicate whether the window may be resized.
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
       Returns:
         <bool> - always false */
    (void)plugin;
    return false;
}

static bool gui_get_resize_hints(const clap_plugin_t *plugin,
                                    clap_gui_resize_hints_t *hints) {
    /* CLAP GUI extension – supply resize constraints to the host.
       Inputs:
         <*clap_plugin_t>          - the plugin instance (unused)
         <*clap_gui_resize_hints_t> - structure filled with the hints
       Returns:
         <bool> - always true
       Horizontal and vertical resizing are both allowed; aspect ratio is
       not enforced. */
    (void)plugin; (void)hints;
    return false;
}

static bool gui_adjust_size(const clap_plugin_t *plugin,
                                uint32_t *width, uint32_t *height) {
    /* CLAP GUI extension – clamp a proposed size to the minimums.
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
         <*w,*h>          - in/out size that may be adjusted
       Returns:
         <bool> - always true
       Unused as resizing is currently unsupported */
    (void)plugin;
    *width  = CL_GUI_W;
    *height = CL_GUI_H;
    return true;
}

static bool gui_set_size(const clap_plugin_t *plugin,
                            uint32_t width, uint32_t height) {
    /* CLAP GUI extension – apply a new window size.
       Inputs:
         <*clap_plugin_t> - the plugin instance
         <w,h>            - new width and height in pixels
       Returns:
         <bool> - always true
       Input parameters are ignored as resizing is not currently supported */
    (void)plugin; (void)width; (void)height;
    return true;
}

static bool gui_set_parent(const clap_plugin_t *plugin,
                                        const clap_window_t *window) {
    /* CLAP GUI extension – embed the plugin window into a host parent.
       Inputs:
         <*clap_plugin_t>   - the plugin instance
         <*clap_window_t>   - host-provided window handle
       Returns:
         <bool> - true on success, false if the API is not X11 or resources
                  are missing
       Reparents the plugin window under the given X11 parent and maps it. */
    cl_plug_t *p = plugin->plugin_data;
    if (!window || !p->dpy || !p->win) return false;
    if (strcmp(window->api, CLAP_WINDOW_API_X11) != 0) return false;
    /* Reparent into the host's window — same approach as C99Gonio */
    XReparentWindow(p->dpy, p->win, (Window)window->x11, 0, 0);
    XMapWindow(p->dpy, p->win);
    XFlush(p->dpy);
    return true;
}

static bool gui_set_transient(const clap_plugin_t *plugin,
                                    const clap_window_t *window) {
    /* CLAP GUI extension – set a transient parent (unused).
       Inputs:
         <*clap_plugin_t> - the plugin instance (unused)
         <*clap_window_t> - transient parent (unused)
       Returns:
         <bool> - always true */
    (void)plugin; (void)window;
    return true;
}

static void gui_suggest_title(const clap_plugin_t *plugin, const char *title) {
    /* CLAP GUI extension – suggest a window title to the X server.
       Inputs:
         <*clap_plugin_t> - the plugin instance
         <*title>         - null-terminated title string
       Stores the title with XStoreName when a display and window exist. */
    cl_plug_t *p = plugin->plugin_data;
    if (p->dpy && p->win)
        XStoreName(p->dpy, p->win, title);
}

static bool gui_show(const clap_plugin_t *plugin) {
    /* CLAP GUI extension – make the plugin window visible.
       Inputs:
         <*clap_plugin_t> - the plugin instance
       Returns:
         <bool> - true on success, false if the window does not exist
       Maps the window, records that it is visible and performs an initial
       paint. */
    cl_plug_t *p = plugin->plugin_data;
    if (!p->gui_created) return false;
    XMapWindow(p->dpy, p->win);
    p->gui_visible = 1;
    cl_gui_paint(p);
    return true;
}

static bool gui_hide(const clap_plugin_t *plugin) {
    /* CLAP GUI extension – hide the plugin window.
       Inputs:
         <*clap_plugin_t> - the plugin instance
       Returns:
         <bool> - always true
       Unmaps the window and clears the visible flag. */
    cl_plug_t *p = plugin->plugin_data;
    if (p->dpy && p->win)
        XUnmapWindow(p->dpy, p->win);
    p->gui_visible = 0;
    return true;
}

static void gui_on_fd(const clap_plugin_t *plugin, int fd,
                                        clap_posix_fd_flags_t flags) {
    /* CLAP POSIX FD support – process pending X11 events on the
       connection fd.  Timer-driven redraw is handled separately by
       gui_on_timer (CLAP_EXT_TIMER_SUPPORT).
       Inputs:
         <*clap_plugin_t>     - the plugin instance
         <fd>                 - file descriptor that became readable
         <clap_posix_fd_flags_t> - event flags
       Drains the X event queue.  Expose and ConfigureNotify trigger
       a full repaint.  ButtonPress is ignored (no interactive controls). */
    (void)fd; (void)flags;
    cl_plug_t *p = plugin->plugin_data;
    if (!p->dpy || !p->gui_created) return;
    while (XPending(p->dpy)) {
        XEvent ev;
        XNextEvent(p->dpy, &ev);
        if (ev.type == Expose && ev.xexpose.count == 0) {
            cl_gui_paint(p);
        }
        else if (ev.type == ButtonPress && ev.xbutton.button == 1) {
            int y = ev.xbutton.y;
            /* rough hit testing on the two label lines */
            if (y >= 125 && y <= 150) {
                p->dragging = 1;
                p->drag_y0  = y;
                p->drag_v0  = p->st.threshold_db;
            } else if (y >= 149 && y <= 175) {
                p->dragging = 2;
                p->drag_y0  = y;
                p->drag_v0  = p->st.ceiling_db;
            }
        }
        else if (ev.type == ButtonRelease) {
            p->dragging = 0;
        }
        else if (ev.type == MotionNotify && p->dragging) {
            int dy = p->drag_y0 - ev.xmotion.y;   /* up = increase */
            float delta = dy * 0.15f;
            if (p->dragging == 1) {
                p->st.threshold_db = p->drag_v0 + delta;
            } else if (p->dragging == 2) {
                p->st.ceiling_db = p->drag_v0 + delta;
            }
            cl_clamp(&p->st);
            p->param_dirty = 1;
            if (p->host_params)
                p->host_params->request_flush(p->host);
            cl_gui_paint(p);
        }
        else if (ev.type == DestroyNotify) {
            /* Window already gone – just mark ourselves dead */
            p->gui_visible = 0;
            p->win = 0;
        }
    }
}

static void gui_on_timer(const clap_plugin_t *plugin, clap_id timer_id) {
    /* CLAP timer-support – periodic redraw callback (~60 Hz).
        Inputs:
          <*clap_plugin_t> - the plugin instance
          <timer_id>       - id of the timer that fired
        Syncs window size from the host parent (if embedded) and paints. */
    (void)timer_id;
    cl_plug_t *p = plugin->plugin_data;
    if (!p->gui_created || !p->gui_visible || !p->dpy || !p->win)
        return;
    cl_gui_paint(p);
}

/* Static table of CLAP GUI extension entry points.
   Provides the host with all required callbacks for creating, sizing,
   showing and destroying the X11-based user interface. */
const clap_plugin_gui_t cl_gui_ext = {
    .is_api_supported   = gui_is_api_supported,
    .get_preferred_api  = gui_get_preferred_api,
    .create             = gui_create,
    .destroy            = gui_destroy,
    .set_scale          = gui_set_scale,
    .get_size           = gui_get_size,
    .can_resize         = gui_can_resize,
    .get_resize_hints   = gui_get_resize_hints,
    .adjust_size        = gui_adjust_size,
    .set_size           = gui_set_size,
    .set_parent         = gui_set_parent,
    .set_transient      = gui_set_transient,
    .suggest_title      = gui_suggest_title,
    .show               = gui_show,
    .hide               = gui_hide,
};

/* Static table of CLAP POSIX file-descriptor support.
   Allows the host to notify the plugin when the X11 connection becomes
   readable so that events can be processed on the main thread. */
const clap_plugin_posix_fd_support_t cl_posix_fd_ext = {
    .on_fd = gui_on_fd,
};

/* Static table of CLAP timer-support.
   Host-driven periodic timer used for continuous ~60 Hz GUI refresh. */
const clap_plugin_timer_support_t cl_timer_ext = {
    .on_timer = gui_on_timer,
};
