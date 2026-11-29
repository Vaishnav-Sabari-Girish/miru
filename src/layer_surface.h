#ifndef LAYER_SURFACE_H
#define LAYER_SURFACE_H
#include "fractional-scale-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include <stddef.h>
#include <stdbool.h>
#include "wayland_state.h"
#include "capture.h"
#include "egl_context.h"
#include "gl_renderer.h"
#include "annotations.h"

struct layer_surface_config {
    float zoom_default;
    float zoom_max;
    float zoom_animation_speed;
    int zoom_upscale;
    float spotlight_radius;
    float spotlight_dim;
    float spotlight_softness;
    float spotlight_animation_speed;
    double initial_cursor_x, initial_cursor_y;
    bool has_initial_cursor;
    bool smooth_enabled;
    bool standalone_spotlight;
    bool closing;
    bool spotlight_esc_quit;

    int export_format;

    int color_filter;

    bool status_badge;

    bool pip_enabled;
    int pip_corner;
    float pip_size;
    float pip_margin;

    bool ripple_enabled;
    float ripple_radius;
    int ripple_duration_ms;
    float ripple_r, ripple_g, ripple_b;
};

struct miru_loupe {
    bool active;
    bool selecting;
    bool dragging;
    bool committed;
    int shape;
    float x0, y0, x1, y1;
    float sel_w, sel_h;
    float center_x, center_y;
    float zoom;
    float display_zoom;
    float zoom_velocity;
};

struct miru_layer_surface {
    struct wl_surface *surface;
    struct zwlr_layer_surface_v1 *layer_surface;
    struct wl_compositor *compositor;
    struct wp_viewport *viewport;
    struct wp_fractional_scale_v1 *fractional_scale;
    struct miru_egl egl;
    struct miru_gl_renderer gl;

    int width, height;
    int buffer_width, buffer_height;
    int output_scale;
    float scale;
    bool configured;
    bool closed;
    const struct miru_capture *capture;
    bool cursor_seeded;
    bool cursor_snap_pending;
    double cursor_x, cursor_y;
    float zoom;

    double display_cursor_x, display_cursor_y;
    float display_zoom;
    float zoom_velocity;
    float zoom_momentum_friction;
    float zoom_animation_speed;
    float zoom_default, zoom_max;
    int zoom_upscale;
    float spotlight_radius, spotlight_dim, spotlight_softness;
    bool spotlight_enabled;
    bool standalone_spotlight;
    bool closing;
    float display_spotlight_radius;
    float display_spotlight_dim;
    float spotlight_animation_speed;
    bool smooth_enabled;
    bool dirty;
    struct miru_annotation_state annotations;
    bool help_visible;
    struct miru_loupe loupe;

    bool export_pending;

    int export_format;

    int color_filter; /* 0 = None, 1 = grayscale, 2 = invert, 3 = contrast */

    bool status_badge;

    bool pip_enabled;
    int pip_corner;
    float pip_size;
    float pip_margin;

    double pointer_x, pointer_y;
    bool ripple_enabled;
    bool ripple_active;
    double ripple_x, ripple_y;
    long long ripple_start_ms;
    float ripple_radius;
    int ripple_duration_ms;
    float ripple_r, ripple_g, ripple_b;
};

int layer_surface_create(
    struct miru_state *state,
    struct miru_layer_surface *ls,
    const struct miru_capture *capture,
    const struct layer_surface_config *config
);

int layer_surface_create_spotlight(
    struct miru_state *state,
    struct miru_layer_surface *ls,
    const struct layer_surface_config *config
);

void layer_surface_destroy(struct miru_layer_surface *ls);

void layer_surface_apply_config(struct miru_layer_surface *ls, const struct layer_surface_config *config);

// Interpolate towards the target zoom/cursor and redraws if needed
// no-op if fully settled and not dirty. Safe to call every main-loop iteration
void layer_surface_render(struct miru_layer_surface *ls);

// true while display_zoom/display_cursor haven't caught up to their targets
bool layer_surface_is_animating(const struct miru_layer_surface *ls);

void layer_surface_add_zoom_impulse(struct miru_layer_surface *ls, float delta);

int layer_surface_refresh_texture(struct miru_layer_surface *ls);

void layer_surface_start_ripple(struct miru_layer_surface *ls, double x, double y);

#endif
