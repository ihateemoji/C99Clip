/*
 * C99Clip — minimal X11 GUI
 * Shows reduction, threshold and ceiling.
 * Drag vertically on the Threshold / Ceiling labels to adjust them.
 */

#include "clipper.h"

static unsigned long cl_col(int r, int g, int b) {
    return ((unsigned long)r << 16) | ((unsigned long)g << 8) | (unsigned long)b;
}

static Drawable cl_dst(cl_plug_t *p) {
    return p->back ? p->back : p->win;
}

static void cl_fill(cl_plug_t *p, int x, int y, int w, int h, unsigned long col) {
    XSetForeground(p->dpy, p->gc, col);
    XFillRectangle(p->dpy, cl_dst(p), p->gc, x, y, w, h);
}

static void cl_text(cl_plug_t *p, int x, int y, const char *s, unsigned long col) {
    XSetForeground(p->dpy, p->gc, col);
    XDrawString(p->dpy, cl_dst(p), p->gc, x, y, s, (int)strlen(s));
}

static void cl_ensure_back(cl_plug_t *p) {
    if (p->back && p->back_w == p->gui_w && p->back_h == p->gui_h)
        return;
    if (p->back)
        XFreePixmap(p->dpy, p->back);
    p->back   = XCreatePixmap(p->dpy, p->win, p->gui_w, p->gui_h, DefaultDepth(p->dpy, DefaultScreen(p->dpy)));
    p->back_w = p->gui_w;
    p->back_h = p->gui_h;
}

static void cl_gui_paint(cl_plug_t *p) {
    if (!p->dpy || !p->win) return;

    cl_ensure_back(p);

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
        XCopyArea(p->dpy, p->back, p->win, p->gc, 0, 0, p->gui_w, p->gui_h, 0, 0);
    XFlush(p->dpy);
}

void cl_gui_redraw(cl_plug_t *p) {
    if (p->gui_visible)
        cl_gui_paint(p);
}

/* ---- GUI extension ----------------------------------------------------- */

static bool gui_is_api_supported(const clap_plugin_t *plugin, const char *api, bool is_floating) {
    (void)plugin;
    return !strcmp(api, CLAP_WINDOW_API_X11) && is_floating;
}

static bool gui_get_preferred_api(const clap_plugin_t *plugin, const char **api, bool *is_floating) {
    (void)plugin;
    *api = CLAP_WINDOW_API_X11;
    *is_floating = true;
    return true;
}

static bool gui_create(const clap_plugin_t *plugin, const char *api, bool is_floating) {
    (void)api; (void)is_floating;
    cl_plug_t *p = plugin->plugin_data;
    if (p->gui_created) return true;

    p->dpy = XOpenDisplay(NULL);
    if (!p->dpy) return false;

    int screen = DefaultScreen(p->dpy);
    p->win = XCreateSimpleWindow(p->dpy, RootWindow(p->dpy, screen),
                                 100, 100, p->gui_w, p->gui_h, 0,
                                 BlackPixel(p->dpy, screen),
                                 cl_col(CL_BG_R, CL_BG_G, CL_BG_B));

    /* Tell the window manager we want to handle the close button ourselves */
    Atom wm_delete = XInternAtom(p->dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(p->dpy, p->win, &wm_delete, 1);

    /* Make it a normal / utility window so it stays open when other windows
       are clicked (does not behave like a modal dialog that closes on focus loss). */
    Atom wm_type = XInternAtom(p->dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom wm_type_utility = XInternAtom(p->dpy, "_NET_WM_WINDOW_TYPE_UTILITY", False);
    if (wm_type != None && wm_type_utility != None) {
        XChangeProperty(p->dpy, p->win, wm_type, XA_ATOM, 32,
                        PropModeReplace, (unsigned char *)&wm_type_utility, 1);
    }

    XStoreName(p->dpy, p->win, "C99Clip");
    XSelectInput(p->dpy, p->win,
                 ExposureMask | ButtonPressMask | ButtonReleaseMask |
                 PointerMotionMask | StructureNotifyMask | FocusChangeMask);
    p->gc = XCreateGC(p->dpy, p->win, 0, NULL);

    p->xfd = ConnectionNumber(p->dpy);
    if (p->host_fd)
        p->host_fd->register_fd(p->host, p->xfd, CLAP_POSIX_FD_READ);

    if (p->host_timer)
        p->host_timer->register_timer(p->host, 16, &p->timer_id);

    p->gui_created = 1;
    return true;
}

static void gui_destroy(const clap_plugin_t *plugin) {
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
    (void)plugin; (void)scale;
    return false;
}

static bool gui_get_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height) {
    const cl_plug_t *p = plugin->plugin_data;
    *width  = p->gui_w;
    *height = p->gui_h;
    return true;
}

static bool gui_can_resize(const clap_plugin_t *plugin) {
    (void)plugin;
    return false;
}

static bool gui_get_resize_hints(const clap_plugin_t *plugin, clap_gui_resize_hints_t *hints) {
    (void)plugin; (void)hints;
    return false;
}

static bool gui_adjust_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height) {
    (void)plugin;
    *width  = CL_GUI_W;
    *height = CL_GUI_H;
    return true;
}

static bool gui_set_size(const clap_plugin_t *plugin, uint32_t width, uint32_t height) {
    (void)plugin; (void)width; (void)height;
    return true;
}

static bool gui_set_parent(const clap_plugin_t *plugin, const clap_window_t *window) {
    (void)plugin; (void)window;
    return false; /* floating only for simplicity */
}

static bool gui_set_transient(const clap_plugin_t *plugin, const clap_window_t *window) {
    (void)plugin; (void)window;
    return false;
}

static void gui_suggest_title(const clap_plugin_t *plugin, const char *title) {
    cl_plug_t *p = plugin->plugin_data;
    if (p->dpy && p->win)
        XStoreName(p->dpy, p->win, title);
}

static bool gui_show(const clap_plugin_t *plugin) {
    cl_plug_t *p = plugin->plugin_data;
    if (!p->gui_created) return false;
    XMapWindow(p->dpy, p->win);
    p->gui_visible = 1;
    cl_gui_paint(p);
    return true;
}

static bool gui_hide(const clap_plugin_t *plugin) {
    cl_plug_t *p = plugin->plugin_data;
    /* Only hide if we have already decided to close (via WM_DELETE_WINDOW).
       Clicking other windows must not unmap us. */
    if (!p->gui_visible && p->dpy && p->win)
        XUnmapWindow(p->dpy, p->win);
    return true;
}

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

/* ---- FD + timer -------------------------------------------------------- */

static void gui_on_fd(const clap_plugin_t *plugin, int fd, clap_posix_fd_flags_t flags) {
    (void)fd; (void)flags;
    cl_plug_t *p = plugin->plugin_data;
    if (!p->dpy || !p->gui_created) return;

    while (XPending(p->dpy)) {
        XEvent ev;
        XNextEvent(p->dpy, &ev);

        /* User clicked the window close button — this is the only way to close */
        if (ev.type == ClientMessage) {
            Atom wm_delete = XInternAtom(p->dpy, "WM_DELETE_WINDOW", False);
            if ((Atom)ev.xclient.data.l[0] == wm_delete) {
                /* Tell the host the GUI was closed by the user */
                if (p->host_gui && p->host_gui->closed)
                    p->host_gui->closed(p->host, false);
                /* Hide ourselves; the host will usually call gui_destroy */
                p->gui_visible = 0;
                if (p->win)
                    XUnmapWindow(p->dpy, p->win);
                return;
            }
        }
        /* Ignore focus changes — clicking another window should just raise that
           window, not close this one. */
        else if (ev.type == FocusIn || ev.type == FocusOut) {
            /* do nothing */
        }
        else if (ev.type == Expose && ev.xexpose.count == 0) {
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
    (void)timer_id;
    cl_plug_t *p = plugin->plugin_data;
    if (!p->gui_created || !p->gui_visible || !p->dpy || !p->win)
        return;
    cl_gui_paint(p);
}

const clap_plugin_posix_fd_support_t cl_posix_fd_ext = {
    .on_fd = gui_on_fd,
};

const clap_plugin_timer_support_t cl_timer_ext = {
    .on_timer = gui_on_timer,
};
