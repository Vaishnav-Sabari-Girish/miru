#include "debug.h"
#include "egl_context.h"
#include "gl_renderer.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <wayland-client-protocol.h>
#include "layer_surface.h"
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "export.h"
#include <time.h>

#define SMOOTH_SPEED 12.0f
#define ZOOM_EPSILON 0.01f
#define CURSOR_EPSILON 0.5
#define SPOTLIGHT_RADIUS_EPSILON 0.5f
#define SPOTLIGHT_DIM_EPSILON 0.01f

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void fractional_scale_preferred(void *data, struct wp_fractional_scale_v1 *fs, uint32_t scale_120)
{
    (void)fs;
    struct miru_layer_surface *ls = data;
    float s = (float)scale_120 / 120.0f;
    if (s < 1.0f)
        s = 1.0f;

    if (fabsf(s - ls->scale) > 0.001f) {
        ls->scale = s;
        ls->dirty = true;
        // if (miru_debug_enabled())
        //     fprintf(stderr, "scale = %.3f (from fractional-scale, scale_120=%u)\n", ls->scale, scale_120);
        MIRU_DBG("scale = %.3f (from fractional-scale, scale_120=%u)", ls->scale, scale_120);
    }
}

static const struct wp_fractional_scale_v1_listener fractional_scale_listener = {
    .preferred_scale = fractional_scale_preferred,
};

static void
handle_configure(void *data, struct zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height)
{
    struct miru_layer_surface *ls = data;
    zwlr_layer_surface_v1_ack_configure(surface, serial);

    if (width == 0 || height == 0) {
        // fprintf(stderr, "ignoring 0x0 configure, waiting for a real size\n");
        MIRU_LOG("ignoring 0x0 configure, waiting for a real size");
        return;
    }

    ls->width = (int)width;
    ls->height = (int)height;

    int have_capture = ls->capture && ls->capture->buffer;
    uint32_t format = have_capture ? ls->capture->format : WL_SHM_FORMAT_ARGB8888;
    (void)format;

    // ls->buffer_width = have_capture ? (int)ls->capture->width : ls->width;
    // ls->buffer_height = have_capture ? (int)ls->capture->height : ls->height;
    if (have_capture) {
        ls->buffer_width = (int)ls->capture->width;
        ls->buffer_height = (int)ls->capture->height;
        if (ls->width > 0)
            ls->scale = (float)ls->buffer_width / (float)ls->width;
    } else {
        float s = ls->scale >= 1.0f ? ls->scale : 1.0f;
        ls->buffer_width = (int)lroundf((float)ls->width * s);
        ls->buffer_height = (int)lroundf((float)ls->height * s);
    }

    // if (miru_debug_enabled()) {
    //     fprintf(
    //         stderr,
    //         "surface: logical=%dx%d buffer=%dx%d scale=%.3f\n",
    //         ls->width,
    //         ls->height,
    //         ls->buffer_width,
    //         ls->buffer_width,
    //         ls->scale
    //     );
    // }
    MIRU_DBG(
        "surface: logical=%dx%d buffer=%dx%d scale=%.3f",
        ls->width,
        ls->height,
        ls->buffer_width,
        ls->buffer_height,
        ls->scale
    );

    if (!ls->configured) {
        ls->zoom = ls->zoom_default;
        ls->display_zoom = ls->zoom_default;
        ls->zoom_velocity = 0.0f;
        ls->zoom_momentum_friction = 8.0f;

        /* Prefer position seeded in layer_surface_create (last pointer).
           Fall back to center only when we have nothing better. */
        if (!ls->cursor_seeded) {
            ls->cursor_x = ls->buffer_width / 2.0;
            ls->cursor_y = ls->buffer_height / 2.0;
            ls->display_cursor_x = ls->cursor_x;
            ls->display_cursor_y = ls->cursor_y;
        }
    }

    // wl_surface_set_buffer_scale(ls->surface, ls->output_scale);
    wl_surface_set_buffer_scale(ls->surface, 1);
    if (ls->viewport)
        wp_viewport_set_destination(ls->viewport, ls->width, ls->height);

    if (!ls->egl.egl_window) {
        if (egl_create_surface(&ls->egl, ls->surface, ls->buffer_width, ls->buffer_height) != 0) {
            // fprintf(stderr, "failed to create EGL surface\n");
            MIRU_LOG("failed to create EGL surface");
            return;
        }
        if (gl_renderer_init(&ls->gl) != 0) {
            // fprintf(stderr, "failed to init GL renderer\n");
            MIRU_LOG("failed to init GL renderer");
            return;
        }
        gl_renderer_set_upscale(&ls->gl, ls->zoom_upscale);
    } else {
        egl_resize_surface(&ls->egl, ls->buffer_width, ls->buffer_height);
    }

    if (have_capture) {
        gl_renderer_upload_texture(
            &ls->gl,
            (const uint8_t *)ls->capture->shm_data,
            (int)ls->capture->width,
            (int)ls->capture->height,
            (int)ls->capture->stride,
            ls->capture->format
        );
    }

    ls->configured = true;
    ls->dirty = true;

    if (!ls->standalone_spotlight && ls->compositor && ls->surface && ls->width > 0 && ls->height > 0) {
        struct wl_region *opaque = wl_compositor_create_region(ls->compositor);
        if (opaque) {
            wl_region_add(opaque, 0, 0, ls->width, ls->height);
            wl_surface_set_opaque_region(ls->surface, opaque);
            wl_region_destroy(opaque);
        }
    } else if (ls->standalone_spotlight && ls->compositor && ls->surface) {
        struct wl_region *empty = wl_compositor_create_region(ls->compositor);
        if (empty) {
            wl_surface_set_opaque_region(ls->surface, empty);
            wl_region_destroy(empty);
        }
    }

    layer_surface_render(ls);
}

static void handle_closed(void *data, struct zwlr_layer_surface_v1 *surface)
{
    (void)surface;
    struct miru_layer_surface *ls = data;
    // fprintf(stderr, "compositor closed our layer surface\n");
    MIRU_LOG("compositor closed our layer surface");
    ls->configured = false;
    ls->closed = true;
}

static const struct zwlr_layer_surface_v1_listener layer_surface_listener = {
    .configure = handle_configure,
    .closed = handle_closed,
};

int layer_surface_create(
    struct miru_state *state,
    struct miru_layer_surface *ls,
    const struct miru_capture *capture,
    const struct layer_surface_config *config
)
{
    const struct miru_output *output = state->overlay_output;
    if (!output) {
        MIRU_LOG("no output to place the layer surface on");
        return -1;
    }

    ls->capture = capture;
    ls->output_scale = output->scale;
    ls->scale = output->scale > 0 ? (float)output->scale : 1.0f;
    ls->viewport = NULL;
    ls->fractional_scale = NULL;
    ls->zoom_default = config->zoom_default;
    ls->zoom_max = config->zoom_max;
    ls->zoom_animation_speed = config->zoom_animation_speed > 0.f ? config->zoom_animation_speed : 14.0f;
    ls->zoom_upscale = (config->zoom_upscale >= 0 && config->zoom_upscale <= 2) ? config->zoom_upscale : 2;
    ls->spotlight_radius = config->spotlight_radius;
    ls->spotlight_dim = config->spotlight_dim;
    ls->spotlight_softness = config->spotlight_softness;
    ls->spotlight_enabled = false;
    ls->standalone_spotlight = config->standalone_spotlight;
    ls->display_spotlight_radius = 0.0f;
    ls->display_spotlight_dim = 0.0f;
    ls->spotlight_animation_speed = config->spotlight_animation_speed > 0.0f ? config->spotlight_animation_speed :
                                                                               14.0f;
    ls->smooth_enabled = config->smooth_enabled;

    ls->cursor_seeded = false;
    ls->cursor_snap_pending = true;

    ls->zoom_velocity = 0.0f;
    ls->zoom_momentum_friction = 8.0f;

    ls->export_pending = false;

    ls->export_format = config->export_format;

    ls->color_filter = config->color_filter;

    ls->help_visible = false;

    ls->status_badge = config->status_badge;

    ls->pip_enabled = config->pip_enabled;
    ls->pip_corner = config->pip_corner;
    ls->pip_size = config->pip_size;
    ls->pip_margin = config->pip_margin;

    ls->ripple_enabled = config->ripple_enabled;
    ls->ripple_radius = config->ripple_radius;
    ls->ripple_duration_ms = config->ripple_duration_ms;
    ls->ripple_r = config->ripple_r;
    ls->ripple_g = config->ripple_g;
    ls->ripple_b = config->ripple_b;
    ls->ripple_active = false;

    annotation_state_init(&ls->annotations);

    ls->loupe = (struct miru_loupe){
        .active = false,
        .selecting = false,
        .dragging = false,
        .committed = false,
        .shape = 0,
        .zoom = config->zoom_default > 1.0f ? config->zoom_default : 2.0f,
        .display_zoom = config->zoom_default > 1.0f ? config->zoom_default : 2.0f,
        .zoom_velocity = 0.0f,
    };

    if (config->has_initial_cursor) {
        ls->cursor_x = config->initial_cursor_x;
        ls->cursor_y = config->initial_cursor_y;
        ls->display_cursor_x = config->initial_cursor_x;
        ls->display_cursor_y = config->initial_cursor_y;
        ls->cursor_seeded = true;
        ls->cursor_snap_pending = false;
    }

    if (egl_init(&ls->egl, state->display) != 0) {
        // fprintf(stderr, "failed to initialize EGL\n");
        MIRU_LOG("failed to initialize EGL");
        return -1;
    }

    ls->compositor = state->compositor;
    ls->surface = wl_compositor_create_surface(state->compositor);
    if (!ls->surface)
        return -1;

    if (state->viewporter) {
        ls->viewport = wp_viewporter_get_viewport(state->viewporter, ls->surface);
    }

    if (state->fractional_scale_manager) {
        ls->fractional_scale =
            wp_fractional_scale_manager_v1_get_fractional_scale(state->fractional_scale_manager, ls->surface);

        if (ls->fractional_scale)
            wp_fractional_scale_v1_add_listener(ls->fractional_scale, &fractional_scale_listener, ls);
    }

    ls->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
        state->layer_shell, ls->surface, output->wl_output, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "miru"
    );
    if (!ls->layer_surface) {
        wl_surface_destroy(ls->surface);
        return -1;
    }

    zwlr_layer_surface_v1_set_anchor(
        ls->layer_surface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
            ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
    );
    zwlr_layer_surface_v1_set_exclusive_zone(ls->layer_surface, -1);
    // zwlr_layer_surface_v1_set_keyboard_interactivity(
    //     ls->layer_surface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE
    // );
    if (ls->standalone_spotlight) {
        zwlr_layer_surface_v1_set_keyboard_interactivity(
            ls->layer_surface,
            config->spotlight_esc_quit ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE :
                                         ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE
        );

        {
            struct wl_region *empty = wl_compositor_create_region(state->compositor);
            if (empty) {
                wl_surface_set_input_region(ls->surface, empty);
                wl_region_destroy(empty);
            }
        }

        ls->spotlight_enabled = true;
    } else {
        zwlr_layer_surface_v1_set_keyboard_interactivity(
            ls->layer_surface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE
        );
    }

    zwlr_layer_surface_v1_add_listener(ls->layer_surface, &layer_surface_listener, ls);
    wl_surface_commit(ls->surface);

    return 0;
}

int layer_surface_create_spotlight(
    struct miru_state *state,
    struct miru_layer_surface *ls,
    const struct layer_surface_config *config
)
{
    struct layer_surface_config cfg = *config;
    cfg.standalone_spotlight = true;
    return layer_surface_create(state, ls, NULL, &cfg);
}

void layer_surface_apply_config(struct miru_layer_surface *ls, const struct layer_surface_config *config)
{
    ls->zoom_max = config->zoom_max;
    ls->spotlight_radius = config->spotlight_radius;
    ls->spotlight_dim = config->spotlight_dim;
    ls->spotlight_softness = config->spotlight_softness;
    if (config->spotlight_animation_speed > 0.0f)
        ls->spotlight_animation_speed = config->spotlight_animation_speed;
    ls->smooth_enabled = config->smooth_enabled;
    if (config->zoom_animation_speed > 0.0f)
        ls->zoom_animation_speed = config->zoom_animation_speed;

    if (config->zoom_upscale >= 0 && config->zoom_upscale <= 2) {
        ls->zoom_upscale = config->zoom_upscale;
        if (ls->configured)
            gl_renderer_set_upscale(&ls->gl, ls->zoom_upscale);
    }

    if (ls->zoom > ls->zoom_max)
        ls->zoom = ls->zoom_max;

    ls->export_format = config->export_format;

    if (config->color_filter >= 0 && config->color_filter <= 3)
        ls->color_filter = config->color_filter;

    ls->status_badge = config->status_badge;

    ls->pip_enabled = config->pip_enabled;
    ls->pip_corner = config->pip_corner;
    ls->pip_size = config->pip_size;
    ls->pip_margin = config->pip_margin;

    ls->ripple_enabled = config->ripple_enabled;
    ls->ripple_radius = config->ripple_radius;
    ls->ripple_duration_ms = config->ripple_duration_ms;
    ls->ripple_r = config->ripple_r;
    ls->ripple_g = config->ripple_g;
    ls->ripple_b = config->ripple_b;
    if (!ls->ripple_enabled)
        ls->ripple_active = false;

    ls->dirty = true;
}

void layer_surface_destroy(struct miru_layer_surface *ls)
{
    gl_renderer_cleanup(&ls->gl);
    egl_cleanup(&ls->egl);
    if (ls->fractional_scale) {
        wp_fractional_scale_v1_destroy(ls->fractional_scale);
        ls->fractional_scale = NULL;
    }

    if (ls->viewport) {
        wp_viewport_destroy(ls->viewport);
        ls->viewport = NULL;
    }

    if (ls->layer_surface)
        zwlr_layer_surface_v1_destroy(ls->layer_surface);
    if (ls->surface)
        wl_surface_destroy(ls->surface);
}

bool layer_surface_is_animating(const struct miru_layer_surface *ls)
{
    if (!ls->configured)
        return false;

    if (fabsf(ls->zoom_velocity) > 0.01f)
        return true;
    if (ls->loupe.active && ls->loupe.committed && fabsf(ls->loupe.zoom_velocity) > 0.01f)
        return true;
    if (ls->loupe.active && ls->loupe.committed && fabsf(ls->loupe.display_zoom - ls->loupe.zoom) > ZOOM_EPSILON)
        return true;
    if (fabsf(ls->display_zoom - ls->zoom) > ZOOM_EPSILON)
        return true;
    if (fabs(ls->display_cursor_x - ls->cursor_x) > CURSOR_EPSILON)
        return true;
    if (fabs(ls->display_cursor_y - ls->cursor_y) > CURSOR_EPSILON)
        return true;
    if (ls->ripple_active)
        return true;

    float target_r = ls->spotlight_enabled ? ls->spotlight_radius : 0.0f;
    float target_d = ls->spotlight_enabled ? ls->spotlight_dim : 0.0f;

    if (fabsf(ls->display_spotlight_radius - target_r) > SPOTLIGHT_RADIUS_EPSILON)
        return true;
    if (fabsf(ls->display_spotlight_dim - target_d) > SPOTLIGHT_DIM_EPSILON)
        return true;

    return false;
}

void layer_surface_start_ripple(struct miru_layer_surface *ls, double x, double y)
{
    if (!ls || !ls->ripple_enabled || ls->standalone_spotlight)
        return;

    ls->ripple_x = x;
    ls->ripple_y = y;
    ls->ripple_start_ms = now_ms();
    ls->ripple_active = true;
    ls->dirty = true;
}

// advances the ripple and draws it, call right before swapping buffers
static void ripple_draw(struct miru_layer_surface *ls)
{
    if (!ls->ripple_active)
        return;

    float duration = ls->ripple_duration_ms > 0 ? (float)ls->ripple_duration_ms : 500.0f;
    float progress = (float)(now_ms() - ls->ripple_start_ms) / duration;
    if (progress >= 1.0f) {
        ls->ripple_active = false;
        return;
    }

    gl_renderer_draw_ripple(
        &ls->gl,
        (float)ls->ripple_x,
        (float)ls->ripple_y,
        ls->ripple_radius * (ls->scale > 1.0f ? ls->scale : 1.0f),
        progress,
        ls->ripple_r,
        ls->ripple_g,
        ls->ripple_b,
        ls->buffer_width,
        ls->buffer_height
    );
}

#define PIP_MIN_ZOOM 1.01f

static void pip_rect(const struct miru_layer_surface *ls, int corner, float *x0, float *y0, float *x1, float *y1)
{
    float bw = (float)ls->buffer_width;
    float bh = (float)ls->buffer_height;
    float scale = ls->scale > 1.0f ? ls->scale : 1.0f;

    float w = ls->pip_size * bw;
    float h = w * bh / bw;
    float margin = ls->pip_margin * scale;

    bool right = corner == 1 || corner == 3;
    bool bottom = corner == 2 || corner == 3;

    *x0 = right ? bw - margin - w : margin;
    *x1 = *x0 + w;
    *y0 = bottom ? bh - margin - h : margin;
    *y1 = *y0 + h;
}

static void
pip_draw(struct miru_layer_surface *ls, float src_left, float src_top, float src_w, float src_h, int y_invert)
{
    float x0, y0, x1, y1;

    pip_rect(ls, ls->pip_corner, &x0, &y0, &x1, &y1);

    // when the pointer runs into the minimap,
    // hop to the other side so it never covers what you're pointing
    const float slack = 24.0f;
    float px = (float)ls->cursor_x;
    float py = (float)ls->cursor_y;
    if (px > x0 - slack && px < x1 + slack && py > y0 - slack && py < y1 + slack)
        pip_rect(ls, ls->pip_corner ^ 1, &x0, &y0, &x1, &y1);

    gl_renderer_draw_pip(
        &ls->gl,
        ls->buffer_width,
        ls->buffer_height,
        x0,
        y0,
        x1,
        y1,
        src_left,
        src_top,
        src_w,
        src_h,
        px,
        py,
        y_invert,
        ls->color_filter
    );
}

void layer_surface_render(struct miru_layer_surface *ls)
{
    if (!ls->configured || !ls->egl.egl_window)
        return;

    bool animating = layer_surface_is_animating(ls);
    if (!animating && !ls->dirty)
        return;

    if (ls->standalone_spotlight) {
        float speed = ls->spotlight_animation_speed > 0.0f ? ls->spotlight_animation_speed : 14.0f;
        float st = 1.0f - expf(-speed * (1.0f / 60.0f));
        float target_radius = ls->spotlight_enabled ? ls->spotlight_radius : 0.0f;
        float target_dim = ls->spotlight_enabled ? ls->spotlight_dim : 0.0f;
        ls->display_spotlight_radius += (target_radius - ls->display_spotlight_radius) * st;
        ls->display_spotlight_dim += (target_dim - ls->display_spotlight_dim) * st;

        if (fabsf(ls->display_spotlight_radius - target_radius) <= SPOTLIGHT_RADIUS_EPSILON)
            ls->display_spotlight_radius = target_radius;

        if (fabsf(ls->display_spotlight_dim - target_dim) <= SPOTLIGHT_DIM_EPSILON)
            ls->display_spotlight_dim = target_dim;

        glViewport(0, 0, ls->buffer_width, ls->buffer_height);
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        float cx = (float)ls->display_cursor_x;
        float cy = (float)ls->buffer_height - (float)ls->display_cursor_y;

        gl_renderer_draw_standalone_spotlight(
            &ls->gl,
            cx,
            cy,
            ls->buffer_width,
            ls->buffer_height,
            ls->display_spotlight_radius,
            ls->spotlight_softness,
            ls->display_spotlight_dim
        );

        if (ls->export_pending) {
            ls->export_pending = false;
            miru_export_framebuffer(ls->buffer_width, ls->buffer_height, ls->export_format);
        }

        egl_swap_buffers(&ls->egl);
        ls->dirty = false;
        return;
    }

    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    if (ls->loupe.active) {
        glViewport(0, 0, ls->buffer_width, ls->buffer_height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        int y_invert = ls->capture ? ls->capture->y_invert : 0;

        gl_renderer_draw(
            &ls->gl,
            0.0f,
            0.0f,
            1.0f,
            1.0f,
            y_invert,
            0.0f,
            0.0f,
            ls->buffer_width,
            ls->buffer_height,
            false,
            0.0f,
            0.0f,
            0.0f,
            ls->color_filter
        );

        float x0 = ls->loupe.x0, y0 = ls->loupe.y0;
        float x1 = ls->loupe.x1, y1 = ls->loupe.y1;
        if (x0 > x1) {
            float t = x0;
            x0 = x1;
            x1 = t;
        }
        if (y0 > y1) {
            float t = y0;
            y0 = y1;
            y1 = t;
        }

        if (ls->loupe.committed) {
            const float dt = 1.0f / 60.0f;
            if (ls->loupe.zoom_velocity != 0.0f) {
                ls->loupe.zoom += ls->loupe.zoom_velocity * dt;
                if (ls->loupe.zoom < 1.0f)
                    ls->loupe.zoom = 1.0f;
                if (ls->loupe.zoom > ls->zoom_max)
                    ls->loupe.zoom = ls->zoom_max;

                float friction = ls->zoom_momentum_friction > 0.0f ? ls->zoom_momentum_friction : 8.0f;
                ls->loupe.zoom_velocity *= expf(-friction * dt);
                if (fabsf(ls->loupe.zoom_velocity) < 0.01f)
                    ls->loupe.zoom_velocity = 0.0f;
            }

            float zt = ls->smooth_enabled ? (1.0f - expf(-ls->zoom_animation_speed * (1.0f / 60.0f))) : 1.0f;

            if (ls->zoom_animation_speed <= 0.0f) {
                zt = ls->smooth_enabled ? (1.0f - expf(-14.0f * (1.0f / 60.0f))) : 1.0f;
            }

            ls->loupe.display_zoom += (ls->loupe.zoom - ls->loupe.display_zoom) * zt;

            float z = ls->loupe.display_zoom < 1.0f ? 1.0f : ls->loupe.display_zoom;
            float cx = ls->loupe.center_x;
            float cy = ls->loupe.center_y;
            float sel_w = ls->loupe.sel_w > 1.f ? ls->loupe.sel_w : (x1 - x0);
            float sel_h = ls->loupe.sel_h > 1.f ? ls->loupe.sel_h : (y1 - y0);

            float half_w = sel_w * 0.5f;
            float half_h = sel_h * 0.5f;

            if (cx > (float)ls->buffer_width - half_w)
                cx = (float)ls->buffer_width - half_w;

            if (cx < half_w)
                cx = half_w;

            if (cy > (float)ls->buffer_height - half_h)
                cy = (float)ls->buffer_height - half_h;

            if (cy < half_h)
                cy = half_h;

            float dx0 = cx - sel_w * 0.5f;
            float dy0 = cy - sel_h * 0.5f;
            float dx1 = cx + sel_w * 0.5f;
            float dy1 = cy + sel_h * 0.5f;

            float src_w = sel_w / z;
            float src_h = sel_h / z;
            float sx0 = cx - src_w * 0.5f;
            float sy0 = cy - src_h * 0.5f;
            float sx1 = cx + src_w * 0.5f;
            float sy1 = cy + src_h * 0.5f;

            float bw = (float)ls->buffer_width;
            float bh = (float)ls->buffer_height;
            if (sx0 < 0) {
                sx1 -= sx0;
                sx0 = 0;
            }
            if (sy0 < 0) {
                sy1 -= sy0;
                sy0 = 0;
            }
            if (sx1 > bw) {
                sx0 -= (sx1 - bw);
                sx1 = bw;
            }
            if (sy1 > bh) {
                sy0 -= (sy1 - bh);
                sy1 = bh;
            }
            if (sx0 < 0)
                sx0 = 0;
            if (sy0 < 0)
                sy0 = 0;

            gl_renderer_draw_loupe(
                &ls->gl,
                sx0,
                sy0,
                sx1,
                sy1,
                dx0,
                dy0,
                dx1,
                dy1,
                ls->buffer_width,
                ls->buffer_height,
                y_invert,
                ls->loupe.shape != 0,
                ls->color_filter
            );

            gl_renderer_draw_annotations(
                &ls->gl,
                &ls->annotations,
                0.0f,
                0.0f,
                (float)ls->buffer_width,
                (float)ls->buffer_height,
                ls->buffer_width,
                ls->buffer_height
            );

            if (ls->export_pending) {
                ls->export_pending = false;
                miru_export_framebuffer_region(
                    ls->buffer_width,
                    ls->buffer_height,
                    (int)lroundf(dx0),
                    (int)lroundf(dy0),
                    (int)lroundf(dx1 - dx0),
                    (int)lroundf(dy1 - dy0),
                    ls->export_format,
                    ls->loupe.shape != 0
                );
            }

            gl_renderer_draw_loupe_outline(
                &ls->gl, dx0, dy0, dx1, dy1, ls->buffer_width, ls->buffer_height, ls->loupe.shape != 0
            );

            if (ls->status_badge) {
                char buf[32];
                if (ls->annotations.mode) {
                    static const char *const tools[] = {
                        "Arrow", "Rect", "Text", "Line", "Ellipse", "Freehand",
                    };

                    int t = (int)ls->annotations.tool;
                    if (t < 0 || t > 5)

                        t = 0;

                    snprintf(buf, sizeof(buf), "%s", tools[t]);
                } else if (ls->loupe.active && ls->loupe.committed) {
                    snprintf(buf, sizeof(buf), "%.2fx", ls->loupe.display_zoom);
                } else {
                    snprintf(buf, sizeof(buf), "%.2fx", ls->display_zoom);
                }

                float cx = (float)ls->cursor_x;
                float cy = (float)ls->cursor_y;

                if (ls->loupe.active && ls->loupe.committed) {
                    cx = ls->loupe.center_x;
                    cy = ls->loupe.center_y;
                }

                gl_renderer_draw_status_badge(&ls->gl, ls->buffer_width, ls->buffer_height, buf, cx, cy);
            }

        } else if (ls->loupe.selecting || ls->loupe.dragging) {
            gl_renderer_draw_loupe_outline(
                &ls->gl, x0, y0, x1, y1, ls->buffer_width, ls->buffer_height, ls->loupe.shape != 0
            );
        }
        if (ls->export_pending) {
            ls->export_pending = false;
            miru_export_framebuffer(ls->buffer_width, ls->buffer_height, ls->export_format);
        }

        ripple_draw(ls);

        egl_swap_buffers(&ls->egl);
        ls->dirty = ls->loupe.committed && (fabsf(ls->loupe.zoom_velocity) > 0.01f) ||
                    fabsf(ls->loupe.display_zoom - ls->loupe.zoom) > ZOOM_EPSILON;
        return;
    }

    {
        const float dt = 1.0f / 60.0f;
        if (ls->zoom_velocity != 0.0f) {
            ls->zoom += ls->zoom_velocity * dt;
            if (ls->zoom < 1.0f)
                ls->zoom = 1.0f;
            if (ls->zoom > ls->zoom_max)
                ls->zoom = ls->zoom_max;

            float friction = ls->zoom_momentum_friction > 0.0f ? ls->zoom_momentum_friction : 8.0f;
            ls->zoom_velocity *= expf(-friction * dt);
            if (fabsf(ls->zoom_velocity) < 0.01f)
                ls->zoom_velocity = 0.0f;
        }
    }

    float zoom_speed = ls->zoom_animation_speed > 0.0f ? ls->zoom_animation_speed : 14.0f;
    float t = ls->smooth_enabled ? (1.0f - expf(-zoom_speed * (1.0f / 60.0f))) : 1.0f;

    ls->display_zoom += (ls->zoom - ls->display_zoom) * t;

    if (!ls->annotations.mode) {
        ls->display_cursor_x += (ls->cursor_x - ls->display_cursor_x) * t;
        ls->display_cursor_y += (ls->cursor_y - ls->display_cursor_y) * t;
    }

    float speed = ls->spotlight_animation_speed > 0.0f ? ls->spotlight_animation_speed : 14.0f;
    float st = 1.0f - expf(-speed * (1.0f / 60.0f));
    float target_radius = ls->spotlight_enabled ? ls->spotlight_radius : 0.0f;
    float target_dim = ls->spotlight_enabled ? ls->spotlight_dim : 0.0f;
    ls->display_spotlight_radius += (target_radius - ls->display_spotlight_radius) * st;
    ls->display_spotlight_dim += (target_dim - ls->display_spotlight_dim) * st;

    if (fabsf(ls->display_spotlight_radius - target_radius) <= SPOTLIGHT_RADIUS_EPSILON)
        ls->display_spotlight_radius = target_radius;
    if (fabsf(ls->display_spotlight_dim - target_dim) <= SPOTLIGHT_DIM_EPSILON)
        ls->display_spotlight_dim = target_dim;

    if (fabsf(ls->display_zoom - ls->zoom) <= ZOOM_EPSILON)
        ls->display_zoom = ls->zoom;
    if (fabs(ls->display_cursor_x - ls->cursor_x) <= CURSOR_EPSILON)
        ls->display_cursor_x = ls->cursor_x;
    if (fabs(ls->display_cursor_y - ls->cursor_y) <= CURSOR_EPSILON)
        ls->display_cursor_y = ls->cursor_y;

    float z = ls->display_zoom < 1.0f ? 1.0f : ls->display_zoom;
    float src_w = (float)ls->buffer_width / z;
    float src_h = (float)ls->buffer_height / z;
    float src_left = (float)ls->display_cursor_x - src_w / 2.0f;
    float src_top = (float)ls->display_cursor_y - src_h / 2.0f;

    if (src_left < 0)
        src_left = 0;
    if (src_top < 0)
        src_top = 0;
    if (src_left + src_w > ls->buffer_width)
        src_left = ls->buffer_width - src_w;
    if (src_top + src_h > ls->buffer_height)
        src_top = ls->buffer_height - src_h;

    int y_invert = ls->capture ? ls->capture->y_invert : 0;

    float dst_cursor_x = (float)ls->cursor_x;
    float dst_cursor_y = (float)ls->cursor_y;
    dst_cursor_y = (float)ls->buffer_height - dst_cursor_y;

    bool spotlight_active = ls->display_spotlight_radius > 0.5f || ls->display_spotlight_dim > 0.001f;

    gl_renderer_draw(
        &ls->gl,
        src_left / (float)ls->buffer_width,
        src_top / (float)ls->buffer_height,
        src_w / (float)ls->buffer_width,
        src_h / (float)ls->buffer_height,
        y_invert,
        dst_cursor_x,
        dst_cursor_y,
        ls->buffer_width,
        ls->buffer_height,
        spotlight_active,
        ls->display_spotlight_radius,
        ls->spotlight_softness,
        ls->display_spotlight_dim,
        ls->color_filter
    );

    gl_renderer_draw_annotations(
        &ls->gl, &ls->annotations, src_left, src_top, src_w, src_h, ls->buffer_width, ls->buffer_height
    );

    // Keep the minimap out of exported images; it is redrawn after the export
    bool pip_wanted = ls->pip_enabled && ls->display_zoom > PIP_MIN_ZOOM;
    bool pip_drawn = pip_wanted && !ls->export_pending;
    if (pip_drawn)
        pip_draw(ls, src_left, src_top, src_w, src_h, y_invert);

    if (ls->status_badge) {
        char buf[32];
        if (ls->annotations.mode) {
            static const char *const tools[] = {
                "Arrow", "Rect", "Text", "Line", "Ellipse", "Freehand",
            };

            int t = (int)ls->annotations.tool;
            if (t < 0 || t > 5)
                t = 0;

            snprintf(buf, sizeof(buf), "%s", tools[t]);
        } else if (ls->loupe.active && ls->loupe.committed) {
            snprintf(buf, sizeof(buf), "%.2fx", ls->loupe.display_zoom);
        } else {
            snprintf(buf, sizeof(buf), "%.2fx", ls->display_zoom);
        }

        float cx = (float)ls->cursor_x;
        float cy = (float)ls->cursor_y;

        if (ls->loupe.active && ls->loupe.committed) {
            cx = ls->loupe.center_x;
            cy = ls->loupe.center_y;
        }

        gl_renderer_draw_status_badge(&ls->gl, ls->buffer_width, ls->buffer_height, buf, cx, cy);
    }

    if (ls->help_visible) {
        gl_renderer_draw_help(&ls->gl, ls->buffer_width, ls->buffer_height);
    }

    if (ls->export_pending) {
        ls->export_pending = false;
        miru_export_framebuffer(ls->buffer_width, ls->buffer_height, ls->export_format);
    }

    ripple_draw(ls);
    egl_swap_buffers(&ls->egl);
    ls->dirty = pip_wanted && !pip_drawn;
}

void layer_surface_add_zoom_impulse(struct miru_layer_surface *ls, float delta)
{
    if (!ls) {
        return;
    }

    ls->zoom_velocity += delta;
    ls->dirty = true;
}

int layer_surface_refresh_texture(struct miru_layer_surface *ls)
{
    if (!ls || !ls->capture || !ls->capture->shm_data)
        return -1;

    gl_renderer_upload_texture(
        &ls->gl,
        (const uint8_t *)ls->capture->shm_data,
        (int)ls->capture->width,
        (int)ls->capture->height,
        (int)ls->capture->stride,
        ls->capture->format
    );

    ls->dirty = true;
    return 0;
}
