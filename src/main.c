#include "help_window.h"
#include <stdio.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <poll.h>
#include "wayland_state.h"
#include "layer_surface.h"
#include "capture.h"
#include "ipc_server.h"
#include "input.h"
#include "version.h"
#include "logo.h"
#include "config.h"
#include "config_watch.h"
#include "debug.h"
#include "annotations.h"
#include "contributors.h"
#include "pointer_track.h"
#include <math.h>

#define HELP_IMPLEMENTATION
#include "help.h"

#define RECAPTURE_INTERVAL_MS 200 // 5 recaptures/sec

void register_help(int argc, char **argv)
{
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            miru_print_logo();
            break;
        }
    }

    help_add_flag("Options", "--help", "-h", "Show this help message");
    help_add_flag("Options", "--version", "-v", "Show version information and exit");
    help_add_flag("Options", "--gen-config", "--interactive", "Interactive config.toml wizard");

    help_add_command("Commands", "contributors", "Print the names of everyone who contributed to miru");

    help_add_text(
        "Description",
        "Starts the miru-daemon. Connects to the Wayland Compositor, opens a\n"
        "control socket at $XDG_RUNTIME_DIR/miru.sock, and idles until\n"
        "a toggle command is received via miructl. No overlay is shown\n"
        "until toggled\n"
    );

    help_add_text("Controls", "Use \"miructl toggle\" for fullscreen magnifier\n");
    help_add_text("Controls", "Use \"miructl loupe\" for region-specific magnification\n");
    help_add_text("Controls", "Use \"miructl spotlight\" for standalone spotlight\n");
}

void print_version()
{
    printf("miru-daemon %s\n", MIRU_VERSION);
    printf("\nCombined Distribution subject to MIT license\n");
    printf("\nWritten by Vaishnav Sabari Girish\n");
}

static void print_contributors()
{
    fputs(miru_contributors_text, stdout);
}

static volatile sig_atomic_t should_exit = 0;
static struct miru_pointer_track pointer_track;
static bool pointer_coords_physical;

static void handle_sigint(int sig)
{
    (void)sig;
    should_exit = 1;
}

static int activate(
    struct miru_state *state,
    struct miru_layer_surface *ls,
    struct miru_capture *capture,
    struct miru_config *config
)
{
    state->overlay_output = wayland_state_focused_output(state);
    if (!state->overlay_output) {
        MIRU_LOG("toggle: no outputs, staying inactive");
        return -1;
    }

    if (capture_output_frame(state, state->overlay_output, &should_exit, capture) != 0) {
        // fprintf(stderr, "toggle: capture failed, staying inactive\n");
        MIRU_LOG("toggle: capture failed, staying inactive");
        return -1;
    }

    struct layer_surface_config ls_config = {
        .zoom_default = (float)config->zoom_factor,
        .zoom_max = (float)config->zoom_max_factor,
        .zoom_animation_speed = (float)config->zoom_animation_speed,
        .zoom_upscale = config->zoom_upscale,
        .smooth_enabled = config->zoom_smooth,
        .spotlight_radius = (float)config->spotlight_radius,
        .spotlight_dim = (float)(config->spotlight_dim < 0.0 ? 0.0 :
                                 config->spotlight_dim > 1.0 ? 1.0 :
                                                               config->spotlight_dim),
        .spotlight_softness = (float)config->spotlight_softness,
        .spotlight_animation_speed = (float)config->spotlight_animation_speed,
        .export_format = config->export_format,
        .color_filter = config->color_filter,
        .status_badge = config->status_badge,
        .pip_enabled = config->pip_enabled,
        .pip_size = (float)config->pip_size,
        .pip_corner = config->pip_corner,
        .pip_margin = (float)config->pip_margin,
        .ripple_enabled = config->ripple_enabled,
        .ripple_radius = (float)config->ripple_radius,
        .ripple_duration_ms = (int)config->ripple_duration,
        .ripple_r = config->ripple_color_r,
        .ripple_g = config->ripple_color_g,
        .ripple_b = config->ripple_color_b,
    };

    if (layer_surface_create(state, ls, capture, &ls_config) != 0) {
        // fprintf(stderr, "toggle: failed to create layer surface \n");
        MIRU_LOG("toggle: failed to create layer surface");
        capture_frame_destroy(capture);
        return -1;
    }

    annotation_state_set_style(
        &ls->annotations,
        config->annotate_default,
        (float)config->annotate_thickness,
        config->annotate_color_r,
        config->annotate_color_g,
        config->annotate_color_b,
        config->annotate_text_r,
        config->annotate_text_g,
        config->annotate_text_b,
        (float)config->annotate_text_size
    );

    MIRU_LOG("zoom: smooth=%d speed=%.1f", ls->smooth_enabled, ls->zoom_animation_speed);
    MIRU_LOG("toggle: activated");
    return 0;
}

static void deactivate(struct miru_layer_surface *ls, struct miru_capture *capture)
{
    layer_surface_destroy(ls);
    *ls = (struct miru_layer_surface){ 0 };
    capture_frame_destroy(capture);
    pointer_track_stop(&pointer_track);
    MIRU_LOG("toggle: deactivated");
}

static void update_spotlight_pointer(struct miru_layer_surface *ls)
{
    if (!pointer_track.has || ls->width <= 0 || ls->height <= 0)
        return;

    if (pointer_track.x > ls->width || pointer_track.y > ls->height)
        pointer_coords_physical = true;

    double kx = pointer_coords_physical ? 1.0 : (double)ls->buffer_width / ls->width;
    double ky = pointer_coords_physical ? 1.0 : (double)ls->buffer_height / ls->height;

    double bx = pointer_track.x * kx;
    double by = pointer_track.y * ky;

    if (fabs(bx - ls->display_cursor_x) < 0.5 && fabs(by - ls->display_cursor_y) < 0.5)
        return;

    ls->cursor_x = ls->display_cursor_x = bx;
    ls->cursor_y = ls->display_cursor_y = by;
    ls->dirty = true;
    MIRU_DBG(
        "pointer_track=%.0f,%.0f buf=%dx%d logical=%dx%d",
        bx,
        by,
        ls->buffer_width,
        ls->buffer_height,
        ls->width,
        ls->height
    );
}

static int refresh_frame(struct miru_state *state, struct miru_layer_surface *ls, struct miru_capture *capture)
{
    if (!state || !ls || !capture || !ls->surface || !state->compositor || !state->overlay_output)
        return -1;

    if (!state || !ls || !capture || !ls->surface || !state->compositor)
        return -1;

    {
        struct wl_region *empty = wl_compositor_create_region(state->compositor);
        if (empty) {
            wl_surface_set_opaque_region(ls->surface, empty);
            wl_region_destroy(empty);
        }
    }

    glViewport(0, 0, ls->buffer_width, ls->buffer_height);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    egl_swap_buffers(&ls->egl);

    if (wl_display_roundtrip(state->display) == -1) {
        // fprintf(stderr, "refresh: roundtrip after transparent swap failed\n");
        MIRU_LOG("refresh: roundtrip after transparent swap failed");
        return -1;
    }

    if (wl_display_roundtrip(state->display) == -1) {
        // fprintf(stderr, "refresh: second roundtrip failed\n");
        MIRU_LOG("refresh: second roundtrip failed");
        return -1;
    }

    if (capture_refresh(state, state->overlay_output, &should_exit, capture) != 0) {
        // fprintf(stderr, "refresh: capture failed\n");
        MIRU_LOG("refresh: capture failed");
        ls->dirty = true;
        layer_surface_render(ls);
        return -1;
    }

    if (layer_surface_refresh_texture(ls) != 0) {
        // fprintf(stderr, "refresh: texture upload failed\n");
        MIRU_LOG("refresh: texture upload failed");
        ls->dirty = true;
        layer_surface_render(ls);
        return -1;
    }

    ls->dirty = true;
    layer_surface_render(ls);

    // fprintf(stderr, "refresh: ok\n");
    MIRU_LOG("refresh: ok");
    return 0;
}

static bool begin_spotlight_fade(struct miru_layer_surface *ls)
{
    if (!ls->standalone_spotlight || !ls->configured || ls->closing)
        return false;

    ls->closing = true;
    ls->spotlight_enabled = false;
    ls->dirty = true;
    return true;
}

int main(int argc, char *argv[])

{
    register_help(argc, argv);

    if (help_parse(argc, argv) != 0)
        return 1;

    bool version = help_was_called("--version") || help_was_called("-v");
    bool gen_config = help_was_called("--gen-config") || help_was_called("--interactive");
    bool contrib = help_was_called("contributors");
    if (version) {
        print_version();
        return 0;
    }
    if (gen_config) {
        return config_gen_interactive() == 0 ? 0 : 1;
    }
    if (contrib) {
        print_contributors();
        return 0;
    }

    struct miru_state state = { 0 };
    struct miru_layer_surface ls = { 0 };
    struct miru_capture capture = { 0 };
    struct miru_ipc_server ipc = { 0 };
    struct miru_config config = { 0 };
    config_load(&config);
    help_set_export_format(config.export_format);
    struct miru_config_watch config_watch = { 0 };
    config_watch_init(&config_watch);
    volatile sig_atomic_t request_deactivate = 0;
    volatile sig_atomic_t request_refresh = 0;
    int active = 0;
    bool wayland_connection_lost = false;

    struct sigaction sa = { 0 };
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // no SA_RESTART, poll() should see EINTR
    sigaction(SIGINT, &sa, NULL);

    if (wayland_state_init(&state) != 0) {
        return 1;
    }

    struct miru_input_ctx input_ctx = {
        .ls = &ls,
        .request_deactivate = &request_deactivate,
        .request_refresh = &request_refresh,
        .zoom_increment = (float)config.zoom_increment,
        .radius_step = (float)config.spotlight_radius_step,
        .show_cursor = config.show_cursor,
        .keybinds = config.keybinds,
    };

    help_set_keybinds(&config.keybinds);

    input_setup(&state, &input_ctx);

    if (ipc_server_init(&ipc) != 0) {
        // fprintf(stderr, "failed to start up IPC server\n");
        MIRU_LOG("failed to start up IPC server");
        wayland_state_cleanup(&state);
        return -1;
    }

    // fprintf(stderr, "miru-daemon ready. waiting for toggle commands on %s\n", ipc.socket_path);
    MIRU_LOG("miru-daemon ready. waiting for toggle commands on %s", ipc.socket_path);
    state.running = 1;

    while (state.running && !should_exit) {
        short wayland_events = 0;
        if (wayland_state_prepare(&state, &wayland_events) != 0) {
            // fprintf(stderr, "fatal: wayland_state_prepare failed. connection to compositor lost\n");
            MIRU_LOG("fatal: wayland_state_prepare failed. connection to compositor lost");
            wayland_connection_lost = true;
            break;
        }

        struct pollfd pfds[3] = {
            { .fd = wayland_state_get_fd(&state), .events = wayland_events },
            { .fd = ipc_server_get_fd(&ipc), .events = POLLIN },
            { .fd = config_watch_get_fd(&config_watch), .events = POLLIN },
        };

        int timeout = input_next_repeat_timeout(&input_ctx);

        if (active && layer_surface_is_animating(&ls)) {
            int anim_timeout = 16;
            if (timeout < 0 || anim_timeout < timeout)
                timeout = anim_timeout;
        }

        if (config_watch.inotify_fd >= 0 && config_watch.watch_wd < 0 && (timeout < 0 || timeout > 1000)) {
            timeout = 1000;
        }

        int ret = poll(pfds, 3, timeout);
        if (ret == -1) {
            wayland_state_cancel_read(&state);
            if (errno == EINTR) {
                continue;
            }
            // fprintf(stderr, "poll failed\n");
            MIRU_LOG("poll failed");
            wayland_connection_lost = true;
            break;
        }

        if (wayland_state_process(&state, pfds[0].revents) != 0) {
            // fprintf(stderr, "fatal: wayland_state_process failed. connection to compositor lost\n");
            MIRU_LOG("fatal: wayland_state_process failed. connection to compositor lost");
            wayland_connection_lost = true;
            break;
        }

        if (active) {
            input_process_repeats(&input_ctx);
            if (ls.standalone_spotlight && ls.configured)
                update_spotlight_pointer(&ls);
            if (ls.dirty || layer_surface_is_animating(&ls)) {
                layer_surface_render(&ls);
            }
            if (ls.closing && !layer_surface_is_animating(&ls)) {
                deactivate(&ls, &capture);
                input_reset_repeat(&input_ctx);
                active = 0;
                MIRU_LOG("spotlight: off");
            }
        }

        if (pfds[1].revents & POLLIN) {
            enum miru_ipc_command cmd = ipc_server_accept_command(&ipc);
            // fprintf(stderr, "ipc: got command %d, active was %d\n", cmd, active);
            MIRU_LOG("ipc: got command %d, active was %d", cmd, active);
            if (cmd == MIRU_IPC_TOGGLE) {
                if (!active) {
                    active = (activate(&state, &ls, &capture, &config) == 0);
                } else {
                    deactivate(&ls, &capture);
                    input_reset_repeat(&input_ctx);
                    active = 0;
                }
            } else if (cmd == MIRU_IPC_LOUPE) {
                if (!active) {
                    active = (activate(&state, &ls, &capture, &config) == 0);
                    if (active) {
                        ls.loupe.active = true;
                        ls.loupe.selecting = true;
                        ls.loupe.dragging = false;
                        ls.loupe.committed = false;
                        ls.loupe.shape = config.loupe_shape;
                        ls.loupe.zoom = (float)config.zoom_factor;
                        ls.loupe.display_zoom = ls.loupe.zoom;
                        ls.loupe.zoom_velocity = 0.0f;
                        MIRU_LOG(
                            "loupe: selecting %s",
                            ls.loupe.shape == 2 ? "circle" :
                            ls.loupe.shape == 1 ? "ellipse" :
                                                  "rectangle"
                        );
                    }
                } else {
                    deactivate(&ls, &capture);
                    input_reset_repeat(&input_ctx);
                    active = 0;
                }
            } else if (cmd == MIRU_IPC_SPOTLIGHT) {
                if (!active) {
                    struct layer_surface_config ls_config = {
                        .zoom_default = (float)config.zoom_factor,
                        .zoom_max = (float)config.zoom_max_factor,
                        .zoom_animation_speed = (float)config.zoom_animation_speed,
                        .zoom_upscale = config.zoom_upscale,
                        .spotlight_radius = (float)config.spotlight_radius,
                        .spotlight_dim = (float)(config.spotlight_dim < 0.0 ? 0.0 :
                                                 config.spotlight_dim > 1.0 ? 1.0 :
                                                                              config.spotlight_dim),
                        .spotlight_softness = (float)config.spotlight_softness,
                        .spotlight_animation_speed = (float)config.spotlight_animation_speed,
                        .smooth_enabled = config.zoom_smooth,
                        .standalone_spotlight = true,
                        .spotlight_esc_quit = config.spotlight_esc_quit,
                        .has_initial_cursor = false,
                        .export_format = config.export_format,
                        .color_filter = config.color_filter,
                        .status_badge = config.status_badge,
                        .pip_enabled = config.pip_enabled,
                        .pip_size = (float)config.pip_size,
                        .pip_corner = config.pip_corner,
                        .pip_margin = (float)config.pip_margin,
                    };

                    if (input_ctx.has_last_pointer) {
                        ls_config.has_initial_cursor = true;
                        ls_config.initial_cursor_x = input_ctx.last_pointer_x;
                        ls_config.initial_cursor_y = input_ctx.last_pointer_y;
                    }

                    memset(&ls, 0, sizeof(ls));
                    state.overlay_output = wayland_state_focused_output(&state);
                    active = (layer_surface_create_spotlight(&state, &ls, &ls_config) == 0);
                    if (active) {
                        input_ctx.ls = &ls;
                        MIRU_LOG("spotlight: standalone on");
                        struct wl_output *wl_output = state.overlay_output ? state.overlay_output->wl_output : NULL;
                        if (!pointer_track_start(&pointer_track, &state, wl_output))
                            MIRU_LOG("spotlight: cannot follow the pointer, the circle stays where it is");
                    } else {
                        MIRU_LOG("spotlight: failed to create surface");
                    }
                } else {
                    if (!begin_spotlight_fade(&ls)) {
                        deactivate(&ls, &capture);
                        input_reset_repeat(&input_ctx);
                        active = 0;
                        MIRU_LOG("spotlight: off");
                    }
                }
            } else if (cmd == MIRU_IPC_QUIT) {
                // fprintf(stderr, "received quit command\n");
                MIRU_LOG("received quit command");
                should_exit = 1;
            }
            // fprintf(stderr, "activate is now %d\n", active);
            MIRU_LOG("activate is now %d", active);
        }

        if ((pfds[2].revents & POLLIN) || (config_watch.inotify_fd >= 0 && config_watch.watch_wd < 0)) {
            int changed = config_watch_check(&config_watch);
            if (changed > 0) {
                // fprintf(stderr, "config: change detected, reloading\n");
                MIRU_LOG("config: change detected, reloading");
                struct miru_config new_config = { 0 };
                config_load(&new_config);
                if (config.zoom_factor != new_config.zoom_factor ||
                    config.zoom_increment != new_config.zoom_increment ||
                    config.zoom_max_factor != new_config.zoom_max_factor ||
                    config.zoom_smooth != new_config.zoom_smooth ||
                    config.zoom_animation_speed != new_config.zoom_animation_speed ||
                    config.zoom_upscale != new_config.zoom_upscale ||
                    config.spotlight_radius != new_config.spotlight_radius ||
                    config.spotlight_dim != new_config.spotlight_dim ||
                    config.spotlight_softness != new_config.spotlight_softness ||
                    config.spotlight_animation_speed != new_config.spotlight_animation_speed ||
                    config.spotlight_radius_step != new_config.spotlight_radius_step ||
                    config.spotlight_esc_quit != new_config.spotlight_esc_quit ||
                    config.show_cursor != new_config.show_cursor ||
                    config.annotate_default != new_config.annotate_default ||
                    config.annotate_thickness != new_config.annotate_thickness ||
                    config.annotate_color_r != new_config.annotate_color_r ||
                    config.annotate_color_g != new_config.annotate_color_g ||
                    config.annotate_color_b != new_config.annotate_color_b ||
                    config.annotate_text_r != new_config.annotate_text_r ||
                    config.annotate_text_g != new_config.annotate_text_g ||
                    config.annotate_text_b != new_config.annotate_text_b ||
                    config.annotate_text_size != new_config.annotate_text_size ||
                    config.loupe_shape != new_config.loupe_shape || config.export_format != new_config.export_format ||
                    config.color_filter != new_config.color_filter || config.status_badge != new_config.status_badge ||
                    !keybinds_equal(&config.keybinds, &new_config.keybinds) ||
                    config.pip_enabled != new_config.pip_enabled || config.pip_corner != new_config.pip_corner ||
                    config.pip_size != new_config.pip_size || config.pip_margin != new_config.pip_margin ||
                    config.ripple_enabled != new_config.ripple_enabled ||
                    config.ripple_radius != new_config.ripple_radius ||
                    config.ripple_duration != new_config.ripple_duration ||
                    config.ripple_color_r != new_config.ripple_color_r ||
                    config.ripple_color_g != new_config.ripple_color_g ||
                    config.ripple_color_b != new_config.ripple_color_b) {
                    MIRU_LOG("config: change detected reloading");
                    config = new_config;
                    input_ctx.zoom_increment = (float)config.zoom_increment;
                    input_ctx.radius_step = (float)config.spotlight_radius_step;
                    input_ctx.keybinds = config.keybinds;
                    help_set_keybinds(&config.keybinds);
                    input_set_show_cursor(&input_ctx, config.show_cursor);
                    if (active) {
                        struct layer_surface_config ls_config = {
                            .zoom_default = (float)config.zoom_factor,
                            .zoom_max = (float)config.zoom_max_factor,
                            .zoom_animation_speed = (float)config.zoom_animation_speed,
                            .zoom_upscale = config.zoom_upscale,
                            .smooth_enabled = config.zoom_smooth,
                            .spotlight_radius = (float)config.spotlight_radius,
                            .spotlight_dim = (float)config.spotlight_dim,
                            .spotlight_softness = (float)config.spotlight_softness,
                            .spotlight_animation_speed = (float)config.spotlight_animation_speed,
                            .export_format = config.export_format,
                            .color_filter = config.color_filter,
                            .status_badge = config.status_badge,
                            .pip_enabled = config.pip_enabled,
                            .pip_size = (float)config.pip_size,
                            .pip_corner = config.pip_corner,
                            .pip_margin = (float)config.pip_margin,
                            .ripple_enabled = config.ripple_enabled,
                            .ripple_radius = (float)config.ripple_radius,
                            .ripple_duration_ms = (int)config.ripple_duration,
                            .ripple_r = config.ripple_color_r,
                            .ripple_g = config.ripple_color_g,
                            .ripple_b = config.ripple_color_b,
                        };

                        layer_surface_apply_config(&ls, &ls_config);
                        annotation_state_set_style(
                            &ls.annotations,
                            config.annotate_default,
                            (float)config.annotate_thickness,
                            config.annotate_color_r,
                            config.annotate_color_g,
                            config.annotate_color_b,
                            config.annotate_text_r,
                            config.annotate_text_g,
                            config.annotate_text_b,
                            (float)config.annotate_text_size
                        );
                        layer_surface_render(&ls);
                        help_set_export_format(config.export_format);
                        ls.dirty = false;
                    }
                }
            } else if (changed < 0) {
                // fprintf(stderr, "config_watch: error reading events, disabling hot-reloading\n");
                MIRU_LOG("config_watch: error reading events, disabling hot-reloading");
                config_watch_cleanup(&config_watch);
            }
        }

        if (active && ls.closed) {
            // the compositor tore the surface down on it's own (output unplugged
            // etc), go back to inactive instead of looping through a dead surface
            // fprintf(stderr, "layer surface closed unexpectedly, deactivating\n");
            MIRU_LOG("layer surface closed unexpectedly, deactivating");
            deactivate(&ls, &capture);
            input_reset_repeat(&input_ctx);
            active = 0;
        }

        if (active && request_deactivate) {
            request_deactivate = 0;
            if (!begin_spotlight_fade(&ls)) {
                deactivate(&ls, &capture);
                input_reset_repeat(&input_ctx);
                active = 0;
                request_deactivate = 0;
            }
        }

        if (active && request_refresh) {
            request_refresh = 0;
            refresh_frame(&state, &ls, &capture);
        }
    }

    // fprintf(stderr, "shutting down\n");
    MIRU_LOG("shutting down");
    if (active) {
        layer_surface_destroy(&ls);
    }

    capture_frame_destroy(&capture);
    pointer_track_stop(&pointer_track);
    ipc_server_cleanup(&ipc);
    config_watch_cleanup(&config_watch);
    wayland_state_cleanup(&state);
    if (wayland_connection_lost) {
        // fprintf(stderr, "exiting with failure due to lost wayland connection\n");
        MIRU_LOG("exiting with failure due to lost wayland connection");
        return 1;
    }
    return 0;
}
