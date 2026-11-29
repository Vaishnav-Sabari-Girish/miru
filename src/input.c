#include "annotations.h"
#include "debug.h"
#include <stdio.h>
#include <stdbool.h>
#include <unistd.h>
#include <time.h>
#include <linux/input-event-codes.h>
#include "input.h"
#include "layer_surface.h"
#include <wayland-client-protocol.h>

#define ZOOM_MIN 1.0f

#define PAN_STEP 50.0

#define RADIUS_MIN 10.0f
#define RADIUS_MAX 2000.0f

static double surface_to_buffer_x(const struct miru_layer_surface *ls, double sx)
{
    if (ls->width > 0 && ls->buffer_width > 0)
        return sx * ((double)ls->buffer_width / (double)ls->width);

    float s = ls->scale >= 1.0f ? ls->scale : 1.0f;
    return sx * (double)s;
}

static double surface_to_buffer_y(const struct miru_layer_surface *ls, double sy)
{
    if (ls->height > 0 && ls->buffer_height > 0)
        return sy * ((double)ls->buffer_height / (double)ls->height);

    float s = ls->scale >= 1.0f ? ls->scale : 1.0f;
    return sy * (double)s;
}

static void clamp_radius(struct miru_layer_surface *ls)
{
    if (ls->spotlight_radius < RADIUS_MIN)
        ls->spotlight_radius = RADIUS_MIN;

    if (ls->spotlight_radius > RADIUS_MAX)
        ls->spotlight_radius = RADIUS_MAX;
}

static void apply_cursor_visibility(struct miru_input_ctx *ctx)
{
    if (!ctx->pointer || !ctx->has_pointer_enter)
        return;

    if (!ctx->show_cursor) {
        wl_pointer_set_cursor(ctx->pointer, ctx->pointer_enter_serial, NULL, 0, 0);
        return;
    }

    if (ctx->cursor_shape_device) {
        wp_cursor_shape_device_v1_set_shape(
            ctx->cursor_shape_device, ctx->pointer_enter_serial, WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT
        );
        return;
    }

    // if (miru_debug_enabled())
    //     fprintf(stderr, "cursor: show required but wp_cursor_shape_manager_v1 missing\n");
    MIRU_DBG("cursor: show required but wp_cursor_shape_manager_v1 missing");
}

static void adjust_spotlight_radius(struct miru_layer_surface *ls, float delta)
{
    ls->spotlight_radius += delta;
    clamp_radius(ls);

    // if (miru_debug_enabled()) {
    //     fprintf(stderr, "spotlight radius -> %.1f\n", ls->spotlight_radius);
    // }
    MIRU_DBG("spotlight radius -> %.1f", ls->spotlight_radius);

    ls->dirty = true;
}

static double pan_step(struct miru_layer_surface *ls)
{
    return PAN_STEP / ls->zoom;
}

static void clamp_zoom(struct miru_layer_surface *ls)
{
    if (ls->zoom < ZOOM_MIN)
        ls->zoom = ZOOM_MIN;
    if (ls->zoom > ls->zoom_max) {
        // if (miru_debug_enabled()) {
        //     fprintf(stderr, "clamp_zoom: clamping %.3f down to zoom_max = %.3f\n", ls->zoom, ls->zoom_max);
        // }
        MIRU_DBG("clamp_zoom: clamping %.3f down to zoom_max = %.3f\n", ls->zoom, ls->zoom_max);
        ls->zoom = ls->zoom_max;
    }
}

static void clamp_pan(struct miru_layer_surface *ls)
{
    double half_view_width = (double)ls->buffer_width / (2.0 * ls->zoom);
    double half_view_height = (double)ls->buffer_height / (2.0 * ls->zoom);
    if (ls->cursor_x < half_view_width)
        ls->cursor_x = half_view_width;
    if (ls->cursor_x > ls->buffer_width - half_view_width)
        ls->cursor_x = ls->buffer_width - half_view_width;

    if (ls->cursor_y < half_view_height)
        ls->cursor_y = half_view_height;
    if (ls->cursor_y > ls->buffer_height - half_view_height)
        ls->cursor_y = ls->buffer_height - half_view_height;
}

static void pointer_leave(void *data, struct wl_pointer *pointer, uint32_t serial, struct wl_surface *surface)
{
    // (void)data;
    (void)serial;
    (void)pointer;
    (void)surface;

    struct miru_input_ctx *ctx = data;
    ctx->has_pointer_enter = false;
}

static void
pointer_button(void *data, struct wl_pointer *pointer, uint32_t serial, uint32_t time, uint32_t button, uint32_t state)
{
    (void)data;
    (void)pointer;
    (void)serial;
    (void)time;

    struct miru_input_ctx *ctx = data;
    if (!ctx->ls || !ctx->ls->configured)
        return;

    if (state == WL_POINTER_BUTTON_STATE_PRESSED && !ctx->ls->annotations.mode && !ctx->ls->loupe.selecting)
        layer_surface_start_ripple(ctx->ls, ctx->ls->pointer_x, ctx->ls->pointer_y);

    if (ctx->ls->loupe.active && ctx->ls->loupe.selecting) {
        if (button != BTN_LEFT)
            return;

        struct miru_loupe *L = &ctx->ls->loupe;
        if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
            L->dragging = true;
            L->x0 = L->x1 = (float)ctx->ls->cursor_x;
            L->y0 = L->y1 = (float)ctx->ls->cursor_y;
            ctx->ls->dirty = true;
            return;
        }

        if (state == WL_POINTER_BUTTON_STATE_RELEASED && L->dragging) {
            L->dragging = false;
            L->x1 = (float)ctx->ls->cursor_x;
            L->y1 = (float)ctx->ls->cursor_y;
            float x0 = L->x0, y0 = L->y0, x1 = L->x1, y1 = L->y1;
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
            L->x0 = x0;
            L->x1 = x1;
            L->y0 = y0;
            L->y1 = y1;

            if ((x1 - x0) > 8.f && (y1 - y0) > 8.f) {
                if (L->shape == 2) {
                    float s = (x1 - x0) < (y1 - y0) ? (x1 - x0) : (y1 - y0);
                    float cx = 0.5f * (x0 + x1);
                    float cy = 0.5f * (y0 + y1);
                    x0 = cx - s * 0.5f;
                    x1 = cx + s * 0.5f;
                    y0 = cy - s * 0.5f;
                    y1 = cy + s * 0.5f;
                    L->x0 = x0;
                    L->x1 = x1;
                    L->y0 = y0;
                    L->y1 = y1;
                }

                L->selecting = false;
                L->committed = true;
                L->sel_w = x1 - x0;
                L->sel_h = y1 - y0;
                L->center_x = 0.5f * (x0 + x1);
                L->center_y = 0.5f * (y0 + y1);
            }

            ctx->ls->dirty = true;
            return;
        }
        return;
    }
    if (!ctx->ls->annotations.mode)
        return;

    if (button != BTN_LEFT)
        return;

    struct miru_annotation_state *ann = &ctx->ls->annotations;
    if (state == WL_POINTER_BUTTON_STATE_PRESSED) {
        if (ann->tool == MIRU_ANN_TEXT) {
            ann->typing = true;
            ann->text_x = ann->hover_x;
            ann->text_y = ann->hover_y;
            ann->text_len = 0;
            ann->text_buf[0] = '\0';
            ann->dragging = false;
            ctx->ls->dirty = true;
            MIRU_DBG("annotate text: place at (%.0f, %.0f)", ann->text_x, ann->text_y);
            return;
        }

        if (ann->tool == MIRU_ANN_FREEHAND) {
            ann->dragging = true;
            ann->freehand_n = 0;
            ann->freehand_x[0] = ann->hover_x;
            ann->freehand_y[0] = ann->hover_y;
            ann->freehand_n = 1;
            ann->drag_x0 = ann->drag_x1 = ann->hover_x;
            ann->drag_y0 = ann->drag_y1 = ann->hover_y;
            ctx->ls->dirty = true;
            MIRU_DBG("annotate freehand starts {%.0f, %.0f}", ann->hover_x, ann->hover_y);
            return;
        }

        ann->dragging = true;
        ann->drag_x0 = ann->drag_x1 = ann->hover_x;
        ann->drag_y0 = ann->drag_y1 = ann->hover_y;
        ctx->ls->dirty = true;

        MIRU_DBG("annotate drag start (%0.f, %0.f)", ann->drag_x0, ann->drag_y0);

    } else if (state == WL_POINTER_BUTTON_STATE_RELEASED && ann->dragging) {
        ann->dragging = false;
        if (ann->tool == MIRU_ANN_FREEHAND) {
            if (ann->freehand_n >= 2)
                annotation_add_freehand(ann, ann->freehand_x, ann->freehand_y, ann->freehand_n);
            ann->freehand_n = 0;
        } else {
            annotation_add(ann, ann->tool, ann->drag_x0, ann->drag_y0, ann->drag_x1, ann->drag_y1);
        }
        ctx->ls->dirty = true;
        MIRU_DBG("annotate commit tool = %d count = %d", ann->tool, ann->count);
    }
}

static void pointer_frame(void *data, struct wl_pointer *pointer)
{
    (void)data;
    (void)pointer;
}

static void pointer_axis_source(void *data, struct wl_pointer *pointer, uint32_t axis_source)
{
    (void)data;
    (void)pointer;
    (void)axis_source;
}

static void pointer_axis_stop(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis)
{
    (void)data;
    (void)pointer;
    (void)time;
    (void)axis;
}

static void pointer_axis_discrete(void *data, struct wl_pointer *pointer, uint32_t axis, int32_t discrete)
{
    (void)data;
    (void)pointer;
    (void)axis;
    (void)discrete;
}

static void pointer_enter(
    void *data,
    struct wl_pointer *pointer,
    uint32_t serial,
    struct wl_surface *surface,
    wl_fixed_t x,
    wl_fixed_t y
)
{
    // (void)pointer;
    // (void)serial;
    (void)surface;

    struct miru_input_ctx *ctx = data;
    if (!ctx->ls)
        return;

    ctx->pointer = pointer;
    ctx->pointer_enter_serial = serial;
    ctx->has_pointer_enter = true;

    if (!ctx->cursor_shape_device && ctx->cursor_shape_manager && pointer) {
        ctx->cursor_shape_device = wp_cursor_shape_manager_v1_get_pointer(ctx->cursor_shape_manager, pointer);
    }

    apply_cursor_visibility(ctx);

    ctx->ls->cursor_x = surface_to_buffer_x(ctx->ls, wl_fixed_to_double(x));
    ctx->ls->cursor_y = surface_to_buffer_y(ctx->ls, wl_fixed_to_double(y));
    ctx->ls->pointer_x = ctx->ls->cursor_x;
    ctx->ls->pointer_y = ctx->ls->cursor_y;

    ctx->ls->display_cursor_x = ctx->ls->cursor_x;
    ctx->ls->display_cursor_y = ctx->ls->cursor_y;
    ctx->ls->cursor_seeded = true;
    ctx->last_pointer_x = ctx->ls->cursor_x;
    ctx->last_pointer_y = ctx->ls->cursor_y;
    ctx->has_last_pointer = true;

    // ctx->ls->dirty = true;
    if (ctx->ls->configured) {
        ctx->ls->dirty = true;
        layer_surface_render(ctx->ls);
    }
}

static void
current_crop(const struct miru_layer_surface *ls, float *src_left, float *src_top, float *src_w, float *src_h)
{
    float z = ls->display_zoom < 1.f ? 1.f : ls->display_zoom;
    float bw = (float)ls->buffer_width;
    float bh = (float)ls->buffer_height;
    *src_w = bw / z;
    *src_h = bh / z;
    *src_left = (float)ls->display_cursor_x - *src_w / 2.f;
    *src_top = (float)ls->display_cursor_y - *src_h / 2.f;
    if (*src_left < 0)
        *src_left = 0;
    if (*src_top < 0)
        *src_top = 0;
    if (*src_left + *src_w > bw)
        *src_left = bw - *src_w;
    if (*src_top + *src_h > bh)
        *src_top = bh - *src_h;
}

static void pointer_motion(void *data, struct wl_pointer *pointer, uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
    (void)pointer;
    (void)time;
    struct miru_input_ctx *ctx = data;
    if (!ctx->ls->configured)
        return;

    double nx = surface_to_buffer_x(ctx->ls, wl_fixed_to_double(x));
    double ny = surface_to_buffer_y(ctx->ls, wl_fixed_to_double(y));

    ctx->ls->pointer_x = nx;
    ctx->ls->pointer_y = ny;

    if (ctx->ls->loupe.active && ctx->ls->loupe.committed) {
        ctx->ls->cursor_x = nx;
        ctx->ls->cursor_y = ny;
        ctx->ls->loupe.center_x = (float)nx;
        ctx->ls->loupe.center_y = (float)ny;
        ctx->ls->dirty = true;
        return;
    }

    if (ctx->ls->loupe.active && ctx->ls->loupe.selecting) {
        ctx->ls->cursor_x = nx;
        ctx->ls->cursor_y = ny;
        if (ctx->ls->loupe.dragging) {
            float x1 = (float)nx;
            float y1 = (float)ny;

            if (ctx->ls->loupe.shape == 2 || (ctx->ls->loupe.shape == 1 && ctx->shift_held)) {
                float dx = x1 - ctx->ls->loupe.x0;
                float dy = y1 - ctx->ls->loupe.y0;
                float s = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
                x1 = ctx->ls->loupe.x0 + (dx < 0.f ? -s : s);
                y1 = ctx->ls->loupe.y0 + (dy < 0.f ? -s : s);
            }

            ctx->ls->loupe.x1 = x1;
            ctx->ls->loupe.y1 = y1;
        }

        ctx->ls->dirty = true;
        return;
    }

    if (ctx->ls->annotations.mode) {
        float sl, st, sw, sh, bx, by;
        current_crop(ctx->ls, &sl, &st, &sw, &sh);
        annotation_screen_to_buffer(
            (float)nx, (float)ny, (float)ctx->ls->buffer_width, (float)ctx->ls->buffer_height, sl, st, sw, sh, &bx, &by
        );
        ctx->ls->annotations.hover_x = bx;
        ctx->ls->annotations.hover_y = by;
        if (ctx->ls->annotations.dragging && ctx->ls->annotations.tool == MIRU_ANN_FREEHAND) {
            struct miru_annotation_state *ann = &ctx->ls->annotations;
            if (ann->freehand_n >= MIRU_ANN_FREEHAND_MAX) {
                annotation_add_freehand(ann, ann->freehand_x, ann->freehand_y, ann->freehand_n);
                ann->freehand_x[0] = bx;
                ann->freehand_y[0] = by;
                ann->freehand_n = 1;
            } else if (ann->freehand_n > 0) {
                float lx = ann->freehand_x[ann->freehand_n - 1];
                float ly = ann->freehand_y[ann->freehand_n - 1];
                float dx = bx - lx;
                float dy = by - ly;
                if (dx * dx + dy * dy >= 16.0f) {
                    ann->freehand_x[ann->freehand_n] = bx;
                    ann->freehand_y[ann->freehand_n] = by;
                    ann->freehand_n++;
                }
            }
        } else if (ctx->ls->annotations.dragging) {
            ctx->ls->annotations.drag_x1 = bx;
            ctx->ls->annotations.drag_y1 = by;

            if (ctx->ls->annotations.tool == MIRU_ANN_ELLIPSE && ctx->shift_held) {
                float dx = bx - ctx->ls->annotations.drag_x0;
                float dy = by - ctx->ls->annotations.drag_y0;

                float s = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);

                ctx->ls->annotations.drag_x1 = ctx->ls->annotations.drag_x0 + (dx < 0.f ? -s : s);
                ctx->ls->annotations.drag_y1 = ctx->ls->annotations.drag_y0 + (dy < 0.f ? -s : s);
            }
        }
        ctx->ls->dirty = true;
        return;
    }

    ctx->ls->cursor_x = nx;
    ctx->ls->cursor_y = ny;

    if (ctx->ls->cursor_snap_pending) {
        ctx->ls->display_cursor_x = nx;
        ctx->ls->display_cursor_y = ny;
        ctx->ls->cursor_snap_pending = false;
        ctx->ls->cursor_seeded = true;
    }

    ctx->last_pointer_x = nx;
    ctx->last_pointer_y = ny;
    ctx->has_last_pointer = true;

    ctx->ls->dirty = true;
}

static void pointer_axis(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis, wl_fixed_t value)
{
    (void)pointer;
    (void)time;

    struct miru_input_ctx *ctx = data;
    if (!ctx->ls->configured)
        return;
    if (axis != WL_POINTER_AXIS_VERTICAL_SCROLL)
        return;

    double v = wl_fixed_to_double(value);

    if (ctx->ls->loupe.active && ctx->ls->loupe.committed) {
        float impulse = 6.0f * ctx->zoom_increment;

        if (v > 0)
            ctx->ls->loupe.zoom_velocity -= impulse;
        else
            ctx->ls->loupe.zoom_velocity += impulse;

        ctx->ls->dirty = true;
        return;
    }

    if (ctx->ctrl_held) {
        float delta = (v > 0) ? -ctx->radius_step : ctx->radius_step;
        adjust_spotlight_radius(ctx->ls, delta);
        return;
    }

    MIRU_DBG("pointer_axis: v=%.3f zoom_increment=%.3f zoom_before=%.3f", v, ctx->zoom_increment, ctx->ls->zoom);

    {
        float impulse = 6.0f * ctx->zoom_increment;
        if (v > 0)
            layer_surface_add_zoom_impulse(ctx->ls, -impulse);
        else
            layer_surface_add_zoom_impulse(ctx->ls, impulse);
    }

    // if (miru_debug_enabled()) {
    //     fprintf(stderr, "pointer_axis: zoom = %.3f, velocity = %.3f\n", ctx->ls->zoom, ctx->ls->zoom_velocity);
    // }
    MIRU_DBG("pointer_axis: zoom = %.3f, velocity = %.3f\n", ctx->ls->zoom, ctx->ls->zoom_velocity);
}

static const struct wl_pointer_listener pointer_listener = {
    .enter = pointer_enter,
    .leave = pointer_leave,
    .motion = pointer_motion,
    .button = pointer_button,
    .axis = pointer_axis,
    .frame = pointer_frame,
    .axis_source = pointer_axis_source,
    .axis_stop = pointer_axis_stop,
    .axis_discrete = pointer_axis_discrete,
};

static void keyboard_enter(
    void *data,
    struct wl_keyboard *keyboard,
    uint32_t serial,
    struct wl_surface *surface,
    struct wl_array *keys
)
{
    (void)data;
    (void)keyboard;
    (void)serial;
    (void)surface;
    (void)keys;
}

static void keyboard_leave(void *data, struct wl_keyboard *keyboard, uint32_t serial, struct wl_surface *surface)
{
    (void)keyboard;
    (void)serial;
    (void)surface;

    struct miru_input_ctx *ctx = data;
    input_reset_repeat(ctx);
    ctx->shift_held = false;
    ctx->ctrl_held = false;
}

static void keyboard_modifiers(
    void *data,
    struct wl_keyboard *keyboard,
    uint32_t serial,
    uint32_t mods_depressed,
    uint32_t mods_latched,
    uint32_t mods_locked,
    uint32_t group
)
{
    (void)data;
    (void)keyboard;
    (void)serial;
    (void)mods_depressed;
    (void)mods_latched;
    (void)mods_locked;
    (void)group;
}

static void keyboard_repeat_info(void *data, struct wl_keyboard *keyboard, int32_t rate, int32_t delay)
{
    (void)keyboard;

    struct miru_input_ctx *ctx = data;

    ctx->repeat_rate = rate;
    ctx->repeat_delay = delay;

    if (rate <= 0) {
        input_reset_repeat(ctx);
    }
}

static void keyboard_keymap(void *data, struct wl_keyboard *keyboard, uint32_t format, int fd, uint32_t size)
{
    (void)data;
    (void)keyboard;
    (void)format;
    (void)size;

    close(fd);
}

static uint8_t current_mods(const struct miru_input_ctx *ctx)
{
    return (ctx->shift_held ? MIRU_MOD_SHIFT : 0) | (ctx->ctrl_held ? MIRU_MOD_CTRL : 0);
}

static bool key_is(const struct miru_input_ctx *ctx, enum miru_action action, uint32_t key)
{
    return keybinds_match(&ctx->keybinds, action, key, current_mods(ctx));
}

static int handle_key_action(struct miru_input_ctx *ctx, uint32_t key)
{
    MIRU_DBG(
        "handle_key_action: key=%u zoom_increment=%.3f zoom_before=%.3f zoom_max=%.3f",
        key,
        ctx->zoom_increment,
        ctx->ls->zoom,
        ctx->ls->zoom_max
    );

    if (key_is(ctx, MIRU_ACT_RADIUS_UP, key)) {
        adjust_spotlight_radius(ctx->ls, ctx->radius_step);
        return 1;
    }

    if (key_is(ctx, MIRU_ACT_RADIUS_DOWN, key)) {
        adjust_spotlight_radius(ctx->ls, -ctx->radius_step);
        return 1;
    }

    if (key_is(ctx, MIRU_ACT_ZOOM_IN, key)) {
        if (ctx->ls->loupe.active && ctx->ls->loupe.committed) {
            ctx->ls->loupe.zoom_velocity += 6.0f * ctx->zoom_increment;
            ctx->ls->dirty = true;
        } else {
            layer_surface_add_zoom_impulse(ctx->ls, 6.0f * ctx->zoom_increment);
        }

    } else if (key_is(ctx, MIRU_ACT_ZOOM_OUT, key)) {
        if (ctx->ls->loupe.active && ctx->ls->loupe.committed) {
            ctx->ls->loupe.zoom_velocity -= 6.0f * ctx->zoom_increment;
            ctx->ls->dirty = true;
        } else {
            layer_surface_add_zoom_impulse(ctx->ls, -6.0f * ctx->zoom_increment);
        }

    } else if (key_is(ctx, MIRU_ACT_PAN_LEFT, key)) {
        ctx->ls->cursor_x -= pan_step(ctx->ls);
        clamp_pan(ctx->ls);
    } else if (key_is(ctx, MIRU_ACT_PAN_RIGHT, key)) {
        ctx->ls->cursor_x += pan_step(ctx->ls);
        clamp_pan(ctx->ls);
    } else if (key_is(ctx, MIRU_ACT_PAN_UP, key)) {
        ctx->ls->cursor_y -= pan_step(ctx->ls);
        clamp_pan(ctx->ls);
    } else if (key_is(ctx, MIRU_ACT_PAN_DOWN, key)) {
        ctx->ls->cursor_y += pan_step(ctx->ls);
        clamp_pan(ctx->ls);
    } else {
        return 0;
    }

    MIRU_DBG("handle_key_action: zoom_after=%.3f", ctx->ls->zoom);

    ctx->ls->dirty = true;
    return 1;
}

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static struct miru_repeat_slot *find_repeat_slot(struct miru_input_ctx *ctx, uint32_t key, int allow_alloc)
{
    struct miru_repeat_slot *free_slot = NULL;
    for (int i = 0; i < MIRU_MAX_REPEAT_KEYS; i++) {
        struct miru_repeat_slot *slot = &ctx->repeat_slots[i];
        if (slot->active && slot->key == key) {
            return slot;
        }
        if (!slot->active && !free_slot) {
            free_slot = slot;
        }
    }

    return allow_alloc ? free_slot : NULL;
}

void input_process_repeats(struct miru_input_ctx *ctx)
{
    long long t = now_ms();
    for (int i = 0; i < MIRU_MAX_REPEAT_KEYS; i++) {
        struct miru_repeat_slot *slot = &ctx->repeat_slots[i];
        if (!slot->active || t < slot->next_repeat_at) {
            continue;
        }
        handle_key_action(ctx, slot->key);

        slot->next_repeat_at =
            t + (ctx->repeat_rate > 0 ? (1000 / ctx->repeat_rate + (1000 % ctx->repeat_rate != 0)) : 1000);
    }
}

int input_next_repeat_timeout(struct miru_input_ctx *ctx)
{
    long long t = now_ms();

    long long soonest = -1;

    for (int i = 0; i < MIRU_MAX_REPEAT_KEYS; i++) {
        struct miru_repeat_slot *slot = &ctx->repeat_slots[i];
        if (!slot->active) {
            continue;
        }

        long long remaining = slot->next_repeat_at - t;

        if (remaining < 0) {
            remaining = 0;
        }
        if (soonest == -1 || remaining < soonest) {
            soonest = remaining;
        }
    }

    return (int)soonest;
}

void input_reset_repeat(struct miru_input_ctx *ctx)
{
    for (int i = 0; i < MIRU_MAX_REPEAT_KEYS; i++) {
        ctx->repeat_slots[i] = (struct miru_repeat_slot){ 0 };
    }
}

void input_set_show_cursor(struct miru_input_ctx *ctx, bool show)
{
    ctx->show_cursor = show;
    apply_cursor_visibility(ctx);
}

static void
keyboard_key(void *data, struct wl_keyboard *keyboard, uint32_t serial, uint32_t time, uint32_t key, uint32_t state)
{
    (void)keyboard;
    (void)serial;
    (void)time;

    struct miru_input_ctx *ctx = data;
    if (!ctx->ls->configured)
        return;

    if (key == KEY_LEFTSHIFT || key == KEY_RIGHTSHIFT) {
        ctx->shift_held = (state == WL_KEYBOARD_KEY_STATE_PRESSED);
        return;
    }

    if (key == KEY_LEFTCTRL || key == KEY_RIGHTCTRL) {
        ctx->ctrl_held = (state == WL_KEYBOARD_KEY_STATE_PRESSED);
        return;
    }
    if (state == WL_KEYBOARD_KEY_STATE_RELEASED) {
        struct miru_repeat_slot *slot = find_repeat_slot(ctx, key, 0);
        if (slot) {
            *slot = (struct miru_repeat_slot){ 0 };
        }
        return;
    }

    if (ctx->ls->standalone_spotlight) {
        if (key_is(ctx, MIRU_ACT_QUIT, key) && ctx->request_deactivate)
            *ctx->request_deactivate = 1;
        return;
    }

    // while text is being typed, ordinary keys must reach the text buffer even
    // when they are bound to an action, only ESC keeps leaving the overlay
    bool typing = ctx->ls->annotations.mode && ctx->ls->annotations.typing;

    if (typing ? key == KEY_ESC : key_is(ctx, MIRU_ACT_QUIT, key)) {
        if (ctx->request_deactivate) {
            *ctx->request_deactivate = 1;
        }
        return;
    }

    if (!typing && key_is(ctx, MIRU_ACT_TOGGLE_HIGHLIGHT, key)) {
        ctx->ls->spotlight_enabled = !ctx->ls->spotlight_enabled;
        ctx->ls->dirty = true;
        return;
    }

    if (ctx->ls->annotations.mode && ctx->ls->annotations.typing && state == WL_KEYBOARD_KEY_STATE_PRESSED) {
        struct miru_annotation_state *ann = &ctx->ls->annotations;

        if (key == KEY_ENTER || key == KEY_KPENTER) {
            annotation_add_text(ann, ann->text_x, ann->text_y, ann->text_buf);
            ann->typing = false;
            ann->text_len = 0;
            ann->text_buf[0] = '\0';
            ctx->ls->dirty = true;
            // if (miru_debug_enabled()) {
            //     fprintf(stderr, "annotate text: commit count = %d\n", ann->count);
            // }
            MIRU_DBG("annotate text: commit count = %d", ann->count);
            return;
        }
        if (key == KEY_ESC) {
            ann->typing = false;
            ann->text_len = 0;
            ann->text_buf[0] = '\0';
            ctx->ls->dirty = true;
            return;
        }

        if (key == KEY_BACKSPACE) {
            if (ann->text_len > 0) {
                ann->text_buf[--ann->text_len] = '\0';
                ctx->ls->dirty = true;
            }

            return;
        }

        char ch = annotation_keycode_to_char(key, ctx->shift_held);
        if (ch && ann->text_len + 1 < MIRU_ANN_TEXT_MAX) {
            ann->text_buf[ann->text_len++] = ch;
            ann->text_buf[ann->text_len] = '\0';
            ctx->ls->dirty = true;
        }

        return;
    }

    if (key_is(ctx, MIRU_ACT_UNDO, key)) {
        if (annotation_undo(&ctx->ls->annotations)) {
            ctx->ls->dirty = true;
            MIRU_DBG("annotate: undo count = %d redo = %d", ctx->ls->annotations.count, ctx->ls->annotations.redo_count);
        }

        return;
    }

    if (key_is(ctx, MIRU_ACT_REDO, key)) {
        if (annotation_redo(&ctx->ls->annotations)) {
            ctx->ls->dirty = true;
            MIRU_DBG("annotate: redo count = %d redo = %d", ctx->ls->annotations.count, ctx->ls->annotations.redo_count);
        }
        return;
    }

    if (key_is(ctx, MIRU_ACT_ANN_TEXT, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_TEXT;
        ctx->ls->annotations.dragging = false;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: text");

        return;
    }
    if (key_is(ctx, MIRU_ACT_ANN_LINE, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_LINE;
        ctx->ls->annotations.dragging = false;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: line");
        return;
    }
    if (key_is(ctx, MIRU_ACT_ANN_ELLIPSE, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_ELLIPSE;
        ctx->ls->annotations.dragging = false;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: ellipse");
        return;
    }
    if (key_is(ctx, MIRU_ACT_TOGGLE_ANNOTATE, key)) {
        ctx->ls->annotations.mode = !ctx->ls->annotations.mode;
        if (!ctx->ls->annotations.mode)
            ctx->ls->annotations.dragging = false;

        if (!ctx->ls->annotations.mode) {
            ctx->ls->annotations.typing = false;
            ctx->ls->annotations.text_len = 0;
            ctx->ls->annotations.text_buf[0] = '\0';
            ctx->ls->annotations.freehand_n = 0;
        } else {
            ctx->ls->cursor_x = ctx->ls->display_cursor_x;
            ctx->ls->cursor_y = ctx->ls->display_cursor_y;
        }

        MIRU_DBG(
            "annotate mode: %s (tools = %s)",
            ctx->ls->annotations.mode ? "ON" : "OFF",
            ctx->ls->annotations.tool == MIRU_ANN_RECT ? "rect" : "arrow"
        );

        ctx->ls->dirty = true;
        return;
    }

    if (key_is(ctx, MIRU_ACT_REFRESH, key)) {
        if (ctx->ls && ctx->ls->configured && ctx->request_refresh)
            *ctx->request_refresh = 1;

        MIRU_DBG("refresh: requested");

        return;
    }

    if (key_is(ctx, MIRU_ACT_ANN_RECT, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_RECT;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: rect");
        return;
    }

    if (key_is(ctx, MIRU_ACT_ANN_ARROW, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_ARROW;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: arrow");
        return;
    }

    if (key_is(ctx, MIRU_ACT_ANN_FREEHAND, key) && ctx->ls->annotations.mode) {
        ctx->ls->annotations.tool = MIRU_ANN_FREEHAND;
        ctx->ls->annotations.dragging = false;
        ctx->ls->annotations.freehand_n = 0;
        ctx->ls->dirty = true;
        MIRU_DBG("annotate tool: freehand");
        return;
    }

    if (key_is(ctx, MIRU_ACT_TOGGLE_CURSOR, key)) {
        input_set_show_cursor(ctx, !ctx->show_cursor);
        MIRU_DBG("cursor: %s", ctx->show_cursor ? "shown" : "hidden");

        return;
    }

    if (key_is(ctx, MIRU_ACT_ANN_CLEAR, key) && ctx->ls->annotations.mode) {
        annotation_clear(&ctx->ls->annotations);
        ctx->ls->annotations.freehand_n = 0;
        ctx->ls->dirty = true;
        return;
    }

    if (key_is(ctx, MIRU_ACT_EXPORT, key)) {
        ctx->ls->export_pending = true;
        ctx->ls->dirty = true;
        MIRU_DBG("export: requested");
        return;
    }

    if (key_is(ctx, MIRU_ACT_CYCLE_FILTER, key)) {
        ctx->ls->color_filter = (ctx->ls->color_filter + 1) % 4;
        ctx->ls->dirty = true;
        MIRU_DBG("filter: %d", ctx->ls->color_filter);
        return;
    }

    if (key_is(ctx, MIRU_ACT_TOGGLE_PIP, key)) {
        ctx->ls->pip_enabled = !ctx->ls->pip_enabled;
        ctx->ls->dirty = true;
        MIRU_DBG("pip minimap: %s", ctx->ls->pip_enabled ? "ON" : "OFF");
        return;
    }

    if (key_is(ctx, MIRU_ACT_TOGGLE_BADGE, key)) {
        ctx->ls->status_badge = !ctx->ls->status_badge;
        ctx->ls->dirty = true;
        MIRU_DBG("status badge: %s", ctx->ls->status_badge ? "ON" : "OFF");
        return;
    }

    if (key_is(ctx, MIRU_ACT_HELP, key)) {
        ctx->ls->help_visible = !ctx->ls->help_visible;
        ctx->ls->dirty = true;
        // if (miru_debug_enabled())
        //     fprintf(stderr, "help: %s\n", ctx->ls->help_visible ? "ON" : "OFF");
        MIRU_DBG("help: %s", ctx->ls->help_visible ? "ON" : "OFF");
        return;
    }

    if (key == KEY_ESC && ctx->ls->help_visible) {
        ctx->ls->help_visible = false;
        ctx->ls->dirty = true;
        return;
    }

    if (handle_key_action(ctx, key) && ctx->repeat_rate > 0) {
        struct miru_repeat_slot *slot = find_repeat_slot(ctx, key, 1);
        if (slot) {
            slot->key = key;
            slot->active = true;
            slot->next_repeat_at = now_ms() + ctx->repeat_delay;
        }
    }
}

static const struct wl_keyboard_listener keyboard_listener = {
    .keymap = keyboard_keymap,
    .enter = keyboard_enter,
    .leave = keyboard_leave,
    .key = keyboard_key,
    .modifiers = keyboard_modifiers,
    .repeat_info = keyboard_repeat_info,
};

void input_attach_pointer_listener(struct wl_pointer *pointer, void *ctx)
{
    if (pointer && ctx) {
        wl_pointer_add_listener(pointer, &pointer_listener, ctx);
    }
}

void input_attach_keyboard_listener(struct wl_keyboard *keyboard, void *ctx)
{
    if (keyboard && ctx) {
        wl_keyboard_add_listener(keyboard, &keyboard_listener, ctx);
    }
}

void input_setup(struct miru_state *state, struct miru_input_ctx *ctx)
{
    state->input_ctx = ctx;
    ctx->cursor_shape_manager = state->cursor_shape_manager;
    if (state->pointer) {
        wl_pointer_add_listener(state->pointer, &pointer_listener, ctx);
    }
    if (state->keyboard) {
        wl_keyboard_add_listener(state->keyboard, &keyboard_listener, ctx);
    }
}
