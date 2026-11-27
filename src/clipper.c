/*
 * C99Clip — soft clipper DSP + CLAP plugin
 */

#include "clipper.h"

void cl_state_default(cl_state_t *st) {
     /* Set the default state variables of the plug-in
         Inputs:
             <*cl_state_t> - pointer to the instance of the plug-in's state */
     /* set the magic and version */
    st->magic         = CL_MAGIC;
    st->version       = CL_VERSION;
    st->threshold_db  = -1.0f;
    st->ceiling_db    = -1.0f;
}

void cl_clamp(cl_state_t *st) {
    /* Force every field of a state structure into a legal range.
       Inputs:
         <*cl_state_t> - structure that may contain out-of-range values
       Outputs:
         All numeric fields are clamped or wrapped so that subsequent
         generation and playback code can assume valid data. */
    if (st->threshold_db > 0.0f)  st->threshold_db = 0.0f;
    if (st->threshold_db < -36.0f) st->threshold_db = -36.0f;
    if (st->ceiling_db   > 0.0f)  st->ceiling_db   = 0.0f;
    if (st->ceiling_db   < -18.0f) st->ceiling_db   = -18.0f;
    /* ceiling must not be below threshold */
    if (st->ceiling_db < st->threshold_db + 0.1f)
        st->ceiling_db = st->threshold_db + 0.1f;
}

static float soft_clip_sample(float x, float thresh, float ceil_lin) {
    /* Function that applies a soft knee between threshold and ceiling.
        Inputs:
          <float> - input sample
          <float> - linear threshold (clipping starts here)
          <float> - linear ceiling (never exceeded)
        Outputs:
          <float> - soft-clipped sample
        Below threshold the sample is returned unchanged.
        Above threshold a smooth asymptotic curve pulls the sample toward
        the ceiling. The curve is designed so that moderate overshoots
        produce audible but gentle saturation, while extreme peaks are
        firmly limited. */
    float ax = fabsf(x);
    if (ax <= thresh)
        return x;
    float range = ceil_lin - thresh;
    if (range < 1e-8f)
        return copysignf(ceil_lin, x);
    /* how far past the threshold (0 = just over, large = way over) */
    float over = (ax - thresh) / range;
    /* smooth asymptotic curve */
    float soft = 1.0f - 1.0f / (1.0f + over * over * 4.0f);
    float y = thresh + range * soft;
    if (y > ceil_lin) y = ceil_lin;
    return copysignf(y, x);
}

/* List the capabilities advertised by this plug-in.
    The NULL terminator is required by the CLAP plug-in format. */
static const char *s_features[] = {
    CLAP_PLUGIN_FEATURE_AUDIO_EFFECT,
    CLAP_PLUGIN_FEATURE_UTILITY,
    CLAP_PLUGIN_FEATURE_STEREO,
    NULL
};

/* Description of the plug-in presented to the host. */
static const clap_plugin_descriptor_t s_descriptor = {
    .clap_version = CLAP_VERSION_INIT,
    .id           = "com.ihateemoji.C99Clip",
    .name         = "C99Clip",
    .vendor       = "ihateemoji",
    .url          = "",
    .manual_url   = "",
    .support_url  = "",
    .version      = "1.0.0",
    .description  = "C99 Minimal soft clipper.",
    .features     = s_features,
};

static uint32_t params_count(const clap_plugin_t *plugin) {
    /* Function that returns the number of parameters exposed by the plug-in.
       Inputs:
        <*clap_plugin_t> - plug-in instance
       Returns:
        <uint32_t> - total number of plug-in parameters */
    (void)plugin;
    return PARAM_COUNT;
}

static bool params_get_info(const clap_plugin_t *plugin, uint32_t index,
                                                 clap_param_info_t *info) {
    /* Function that describes one of the plug-in's parameters.
       Inputs:
        <*clap_plugin_t>         - plug-in instance
        <uint32_t>               - requested parameter index
        <*clap_param_info_t>     - structure to fill with parameter
                                                            information
       Returns:
        <bool> - true if the requested parameter exists */
    (void)plugin;
    memset(info, 0, sizeof(*info));
    switch (index) {
    case PARAM_THRESHOLD:
        info->id            = PARAM_THRESHOLD;
        info->flags         = CLAP_PARAM_IS_AUTOMATABLE;
        info->min_value     = -36.0;
        info->max_value     = 0.0;
        info->default_value = -1.0;
        snprintf(info->name, sizeof(info->name), "Threshold");
        info->module[0] = '\0';
        return true;
    case PARAM_CEILING:
        info->id            = PARAM_CEILING;
        info->flags         = CLAP_PARAM_IS_AUTOMATABLE;
        info->min_value     = -18.0;
        info->max_value     = 0.0;
        info->default_value = -1.0;
        snprintf(info->name, sizeof(info->name), "Ceiling");
        info->module[0] = '\0';
        return true;
    default:
        return false;
    }
}

static bool params_get_value(const clap_plugin_t *plugin, clap_id id,
                                                            double *value) {
    /* Function that returns the current value of a plug-in parameter.
       Inputs:
        <*clap_plugin_t> - plug-in instance
        <clap_id>        - identifier of the requested parameter
        <*double>        - location to receive the parameter value
       Returns:
        <bool> - true after the current value has been written to out
                    otherwise false if the provided id did not match any 
                    of the plug-in parameters*/
    const cl_plug_t *p = plugin->plugin_data;
    switch (id) {
    case PARAM_THRESHOLD: *value = p->st.threshold_db; return true;
    case PARAM_CEILING:   *value = p->st.ceiling_db;   return true;
    default: return false;
    }
}

static bool params_value_to_text(const clap_plugin_t *plugin, clap_id id,
                                 double value, char *text, uint32_t size) {
    /* Function that converts a numeric parameter value into display text.
        Inputs:
         <*clap_plugin_t> - plug-in instance
         <clap_id>        - identifier of the parameter
         <double>         - numeric parameter value
         <char *>         - output text buffer
         <uint32_t>       - capacity of the output buffer
        Returns:
         <bool> - true if the value was converted successfully */
    (void)plugin;
    switch (id) {
    case PARAM_THRESHOLD:
    case PARAM_CEILING:
        snprintf(text, size, "%.1f dB", value);
        return true;
    default:
        return false;
    }
}

static bool params_text_to_value(const clap_plugin_t *plugin, clap_id id,
                                 const char *text, double *value) {
    /* Function that converts parameter text into a numeric value.
       Inputs:
        <*clap_plugin_t> - plug-in instance
        <clap_id>        - identifier of the parameter
        <const char*>    - text to convert
        <*double>        - location to receive the converted value
       Returns:
        <bool> - true if text was provided and converted */
    (void)plugin;
    (void)id;
    float v = 0;
    if (sscanf(text, "%f", &v) != 1) return false;
    *value = v;
    return true;
}

static void params_flush(const clap_plugin_t *plugin,
                         const clap_input_events_t *in,
                         const clap_output_events_t *out) {
    /* Function that flushes parameter changes.
        Inputs:
         <*clap_plugin_t>          - plug-in instance
         <*clap_input_events_t>    - host input event list
         <*clap_output_events_t>   - host output event list */
    cl_plug_t *p = plugin->plugin_data;
    (void)out;
    uint32_t n = in->size(in);
    for (uint32_t i = 0; i < n; ++i) {
        const clap_event_header_t *h = in->get(in, i);
        if (h->type == CLAP_EVENT_PARAM_VALUE) {
            const clap_event_param_value_t *ev =
                                (const clap_event_param_value_t *)h;
            switch (ev->param_id) {
            case PARAM_THRESHOLD: p->st.threshold_db = (float)ev->value; break;
            case PARAM_CEILING:   p->st.ceiling_db   = (float)ev->value; break;
            }
            cl_clamp(&p->st);
        }
    }
}

/* Interface used by the host to access plug-in parameters. */
static const clap_plugin_params_t s_params = {
    .count         = params_count,
    .get_info      = params_get_info,
    .get_value     = params_get_value,
    .value_to_text = params_value_to_text,
    .text_to_value = params_text_to_value,
    .flush         = params_flush,
};

static uint32_t audio_ports_count(const clap_plugin_t *plugin, bool is_input) {
    /* Function that returns the number of audio ports exposed by the plugin.
       Inputs:
        <*clap_plugin_t> - plugin instance
        <bool>           - whether the requested ports are inputs
       Returns:
        <uint32_t> - number of audio ports in the requested direction
       The plugin has one input and one output port -> very simple */
    (void)plugin; (void)is_input;
    return 1;
}

static bool audio_ports_get(const clap_plugin_t *plugin, uint32_t index,
                            bool is_input, clap_audio_port_info_t *info) {
    /* Function that describes one of the plugin's audio ports.
       Inputs:
        <*clap_plugin_t>             - plugin instance
        <uint32_t>                   - requested port index
        <bool>                       - whether the requested port is an input
        <*clap_audio_port_info_t>    - structure to fill with port information
       Returns:
        <bool>                       - true if the requested port exists */
    (void)plugin;
    if (index != 0) return false;
    info->id            = 0;
    snprintf(info->name, sizeof(info->name), is_input ? "Input" : "Output");
    info->flags         = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2;
    info->port_type     = CLAP_PORT_STEREO;
    info->in_place_pair = is_input ? 0 : CLAP_INVALID_ID;
    return true;
}

/* Interface used by the host to enumerate the plug-in's audio ports. */
static const clap_plugin_audio_ports_t s_audio_ports = {
    .count = audio_ports_count,
    .get   = audio_ports_get,
};

static bool write_all(const clap_ostream_t *os, const void *data,
                                                        uint32_t size) {
    /* Function that writes given number of bytes to CLAP output stream.
       Inputs:
        <*clap_ostream_t> - output stream supplied by CLAP host
        <*void>           - address of the data to write
        <uint32_t>        - number of bytes to write
       Returns:
        <int>             - 1 if all bytes were written successfully
                            0 if the stream reported an error */
    const uint8_t *p = data;
    while (size) {
        int64_t n = os->write(os, p, size);
        if (n <= 0) return false;
        p    += n;
        size -= (uint32_t)n;
    }
    return true;
}

static bool read_all(const clap_istream_t *is, void *data, uint32_t size) {
    /* Function that reads given number of bytes from CLAP input stream.
       Inputs:
        <*clap_istream_t> - input stream supplied by the host
        <*void>           - pointer to the destination memory
        <uint32_t>        - number of bytes to read
       Returns:
        <int>             - 1 if all bytes were read successfully
                            0 if the stream reported an error */
    uint8_t *p = data;
    while (size) {
        int64_t n = is->read(is, p, size);
        if (n <= 0) return false;
        p    += n;
        size -= (uint32_t)n;
    }
    return true;
}

static bool state_save(const clap_plugin_t *plugin, const clap_ostream_t *os) {
    /* Function that saves the plug-in state to the host stream.
        Inputs:
         <*clap_plugin_t>  - plug-in instance
         <*clap_ostream_t> - output stream supplied by the host
        Returns:
         <bool> - true if the complete state was written successfully */
    const cl_plug_t *p = plugin->plugin_data;
    return write_all(os, &p->st, sizeof(p->st));
}

static bool state_load(const clap_plugin_t *plugin, const clap_istream_t *is) {
    /* Function that loads and validates the plug-in state
                                            from the host stream.
       Inputs:
        <*clap_plugin_t>  - plug-in instance
        <*clap_istream_t> - input stream supplied by the host
       Returns:
        <bool> - true if the state was read, validated,
                                        and applied successfully */
    cl_plug_t *p = plugin->plugin_data;
    cl_state_t st;
    if (!read_all(is, &st, sizeof(st))) return false;
    if (st.magic != CL_MAGIC) return false;
    cl_clamp(&st);
    p->st = st;
    return true;
}

/* Interface used by the host to save and load plugin state. */
static const clap_plugin_state_t s_state = {
    .save = state_save,
    .load = state_load,
};

static void push_param(const clap_output_events_t *out, clap_id id,
                                                        double value) {
    /* Function that handles the CLAP parameter change event.
        Inputs:
         <clap_output_events_t*> - pointer to a clap event
         <clap_id> - id of the changed parameter
         <double> - value of the changed parameter */
    clap_event_param_value_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.header.size     = sizeof(ev);
    ev.header.time     = 0;
    ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    ev.header.type     = CLAP_EVENT_PARAM_VALUE;
    ev.header.flags    = 0;
    ev.param_id        = id;
    ev.value           = value;
    out->try_push(out, &ev.header);
}

static clap_process_status cl_process(const clap_plugin_t *plugin,
                                      const clap_process_t *process) {
    /* Function that processes one audio block.
       Inputs:
        <*clap_plugin_t>   - plug-in instance
        <*clap_process_t>  - current processing block
       Returns:
        <clap_process_status> - processing status returned to the host */
    cl_plug_t *p = plugin->plugin_data;
    /* handle parameter events from host */
    params_flush(plugin, process->in_events, process->out_events);
    /* if GUI changed a parameter, push the new value to the host */
    if (p->param_dirty && process->out_events) {
        push_param(process->out_events, PARAM_THRESHOLD, p->st.threshold_db);
        push_param(process->out_events, PARAM_CEILING,   p->st.ceiling_db);
        p->param_dirty = 0;
    }
    const uint32_t nframes = process->frames_count;
    if (nframes == 0) return CLAP_PROCESS_CONTINUE;
    /* Prefer 32-bit; fall back to 64-bit if that's all the host gave us */
    const bool use32 = process->audio_inputs[0].data32 != NULL
                    && process->audio_outputs[0].data32 != NULL;
    const float thresh = db_to_lin(p->st.threshold_db);
    const float ceil_l = db_to_lin(p->st.ceiling_db);
    float peak_in  = 0.0f;
    float peak_out = 0.0f;
    if (use32) {
        const float *inL  = process->audio_inputs[0].data32[0];
        const float *inR  = process->audio_inputs[0].data32[1];
        float       *outL = process->audio_outputs[0].data32[0];
        float       *outR = process->audio_outputs[0].data32[1];
        for (uint32_t i = 0; i < nframes; ++i) {
            float l = inL[i];
            float r = inR[i];
            float ol = soft_clip_sample(l, thresh, ceil_l);
            float or = soft_clip_sample(r, thresh, ceil_l);
            outL[i] = ol;
            outR[i] = or;

            float ai = fmaxf(fabsf(l), fabsf(r));
            float ao = fmaxf(fabsf(ol), fabsf(or));
            if (ai > peak_in)  peak_in  = ai;
            if (ao > peak_out) peak_out = ao;
        }
    } else if (process->audio_inputs[0].data64 &&
                                process->audio_outputs[0].data64) {
        const double *inL  = process->audio_inputs[0].data64[0];
        const double *inR  = process->audio_inputs[0].data64[1];
        double       *outL = process->audio_outputs[0].data64[0];
        double       *outR = process->audio_outputs[0].data64[1];
        for (uint32_t i = 0; i < nframes; ++i) {
            float l = (float)inL[i];
            float r = (float)inR[i];
            float ol = soft_clip_sample(l, thresh, ceil_l);
            float or = soft_clip_sample(r, thresh, ceil_l);
            outL[i] = (double)ol;
            outR[i] = (double)or;

            float ai = fmaxf(fabsf(l), fabsf(r));
            float ao = fmaxf(fabsf(ol), fabsf(or));
            if (ai > peak_in)  peak_in  = ai;
            if (ao > peak_out) peak_out = ao;
        }
    } else {
        return CLAP_PROCESS_CONTINUE;
    }
    /* Reduction = how much the peak was lowered (dB).
       Also credit any sample that went over the threshold even if the
       soft curve only shaved a little off the absolute peak. */
    float red = 0.0f;
    if (peak_in > thresh && peak_in > 1e-8f) {
        float over_db = lin_to_db(peak_in) - p->st.threshold_db;
        if (over_db < 0.0f) over_db = 0.0f;
        float peak_red = 0.0f;
        if (peak_out > 1e-10f && peak_in > peak_out)
            peak_red = lin_to_db(peak_in) - lin_to_db(peak_out);
        /* Show the larger of actual peak reduction 
                                    or a portion of the overshoot */
        red = fmaxf(peak_red, over_db * 0.35f);
    }
    /* Fast attack, slow decay */
    if (red > p->reduction_db)
        p->reduction_db = red;
    else {
        float decay = 
            (float)nframes / (float)(p->sr > 1.0 ? p->sr : 48000.0) * 6.0f;
        p->reduction_db -= decay;
        if (p->reduction_db < 0.0f) p->reduction_db = 0.0f;
    }
    return CLAP_PROCESS_CONTINUE;
}

static bool cl_init(const clap_plugin_t *plugin) {
    /* Function that initialises the instance of the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance to be initialised
       Outputs:
        <bool>           - whether or not the initialisation was successful */
    cl_plug_t *p = plugin->plugin_data;
    p->host_log    = p->host->get_extension(p->host, CLAP_EXT_LOG);
    p->host_params = p->host->get_extension(p->host, CLAP_EXT_PARAMS);
    p->host_state  = p->host->get_extension(p->host, CLAP_EXT_STATE);
    p->host_gui    = p->host->get_extension(p->host, CLAP_EXT_GUI);
    p->host_fd     =
                  p->host->get_extension(p->host, CLAP_EXT_POSIX_FD_SUPPORT);
    p->host_timer  = p->host->get_extension(p->host, CLAP_EXT_TIMER_SUPPORT);
    return true;
}

static void cl_destroy(const clap_plugin_t *plugin) {
    /* Function that destroys the instance of the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance to be destroyed */
    cl_plug_t *p = plugin->plugin_data;
    free(p);
}

static bool cl_activate(const clap_plugin_t *plugin, double sample_rate,
                                uint32_t min_frames, uint32_t max_frames) {
    /* Function that activates the plug-in and begins processing.
       Inputs:
        <double> - host sample rate
        <uint32_t> - minimum audio block size
        <uint32_t> - maximum audio block size
       Outputs:
        <bool>     - whether or not the activation was successful */
    (void)min_frames; (void)max_frames;
    cl_plug_t *p = plugin->plugin_data;
    p->sr     = sample_rate;
    p->active = 1;
    p->reduction_db = 0.0f;
    return true;
}

static void cl_deactivate(const clap_plugin_t *plugin) {
    /* Function that deactivates the instance of the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance to be deactivated */
    cl_plug_t *p = plugin->plugin_data;
    p->active = 0;
}

static bool cl_start_processing(const clap_plugin_t *plugin) {
    /* Function that starts audio processing by the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance */
    cl_plug_t *p = plugin->plugin_data;
    p->processing = 1;
    return true;
}

static void cl_stop_processing(const clap_plugin_t *plugin) {
    /* Function that stops audio processing by the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance */
    cl_plug_t *p = plugin->plugin_data;
    p->processing = 0;
}

static void cl_reset(const clap_plugin_t *plugin) {
    /* Function that resets audio processing by the plug-in.
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance */
    cl_plug_t *p = plugin->plugin_data;
    p->reduction_db = 0.0f;
}

static const void *cl_get_extension(const clap_plugin_t *plugin,
                                                    const char *id) {
    /* Return the extension interface requested by the host.
        Inputs:
          <*clap_plugin_t> - plug-in instance
          <*char>          - identifier of the requested extension
        Returns:
          <*void> - pointer to the requested extension,
                   or NULL when unsupported */
    (void)plugin;
    if (!strcmp(id, CLAP_EXT_PARAMS))           return &s_params;
    if (!strcmp(id, CLAP_EXT_AUDIO_PORTS))      return &s_audio_ports;
    if (!strcmp(id, CLAP_EXT_STATE))            return &s_state;
    if (!strcmp(id, CLAP_EXT_GUI))              return &cl_gui_ext;
    if (!strcmp(id, CLAP_EXT_POSIX_FD_SUPPORT)) return &cl_posix_fd_ext;
    if (!strcmp(id, CLAP_EXT_TIMER_SUPPORT))    return &cl_timer_ext;
    return NULL;
}

static void cl_on_main_thread(const clap_plugin_t *plugin) {
    /* Function that handles main thread work (none in our case).
       Inputs:
        <*clap_plugin_t> - CLAP plug-in instance */
    (void)plugin;
}

static const clap_plugin_t *cl_create(const clap_host_t *host);

static uint32_t factory_count(const clap_plugin_factory_t *factory) {
    /* Function that returns the number of plug-ins this factory provides.
        Inputs:
         <*clap_plugin_factory_t> - plug-in factory
        Returns:
         <uint32_t> - number of available plug-in descriptors
        This factory exposes exactly one plug-in. */
    (void)factory;
    return 1;
}

static const clap_plugin_descriptor_t *factory_desc(
        const clap_plugin_factory_t *factory, uint32_t index) {
    /* Function that returns the descriptor for a plug-in at the specified
            factory index.
        Inputs:
         <*clap_plugin_factory_t> - plug-in factory
         <uint32_t>               - zero-based plug-in index
        Returns:
         <*clap_plugin_descriptor_t> - descriptor for the requested plug-in,
                                      or NULL for an invalid index */
    (void)factory;
    return index == 0 ? &s_descriptor : NULL;
}

static const clap_plugin_t *factory_create(
        const clap_plugin_factory_t *factory, const clap_host_t *host,
                                                const char *plugin_id) {
    /* Function that creates a plug-in instance from a factory request.
        Inputs:
         <*clap_plugin_factory_t> - plug-in factory
         <*clap_host_t>           - host requesting the plug-in
         <*char>                  - requested plug-in identifier
        Returns:
         <*clap_plugin_t> - newly created plug-in instance, or NULL when the
                           request is invalid or unsupported
        The requested identifier and host CLAP version are validated before
         creating the plug-in instance. */
    (void)factory;
    if (!clap_version_is_compatible(host->clap_version)) return NULL;
    if (strcmp(plugin_id, s_descriptor.id)) return NULL;
    return cl_create(host);
}

/* Factory interface used by the host to discover and create plug-ins. */
static const clap_plugin_factory_t s_factory = {
    .get_plugin_count      = factory_count,
    .get_plugin_descriptor = factory_desc,
    .create_plugin         = factory_create,
};

static const clap_plugin_t *cl_create(const clap_host_t *host) {
    /* Function that creates and initialises a new plug-in instance.
        Inputs:
          <*clap_host_t> - host that owns and controls the plug-in
        Returns:
          <*clap_plugin_t> - initialised plug-in instance, or NULL on failure
     The instance is allocated, initialised with default state and processing
     values, and populated with pointers to the plug-in lifecycle callbacks. */
    cl_plug_t *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    cl_state_default(&p->st);
    p->host = host;
    p->gui_w = CL_GUI_W;
    p->gui_h = CL_GUI_H;
    p->plugin.desc             = &s_descriptor;
    p->plugin.plugin_data      = p;
    p->plugin.init             = cl_init;
    p->plugin.destroy          = cl_destroy;
    p->plugin.activate         = cl_activate;
    p->plugin.deactivate       = cl_deactivate;
    p->plugin.start_processing = cl_start_processing;
    p->plugin.stop_processing  = cl_stop_processing;
    p->plugin.reset            = cl_reset;
    p->plugin.process          = cl_process;
    p->plugin.get_extension    = cl_get_extension;
    p->plugin.on_main_thread   = cl_on_main_thread;
    return &p->plugin;
}

static bool entry_init(const char *path) {
    /* Function that initialises the plug-in entry point.
        Inputs:
          <*char> - path to the plug-in binary
        Returns:
          <bool> - true when initialisation succeeds
        No global initialisation is currently required, so this function
        always reports success. */
    (void)path;
    return true;
}

/* Deinitialise the plug-in entry point. */
static void entry_deinit(void) {}

static const void *entry_get_factory(const char *id) {
    /* Function that returns a factory matching the requested
                factory identifier.
        Inputs:
         <*char> - identifier of the requested factory
        Returns:
         <*void> - pointer to the matching factory, or NULL when unsupported */
    if (!strcmp(id, CLAP_PLUGIN_FACTORY_ID))
        return &s_factory;
    return NULL;
}

/* Public CLAP entry point exported by the plug-in binary. */
CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    .clap_version = CLAP_VERSION_INIT,
    .init         = entry_init,
    .deinit       = entry_deinit,
    .get_factory  = entry_get_factory,
};
