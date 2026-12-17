#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include "config.h"
#include "debug.h"
#include "export.h"
#include "keybinds.h"

#define TOML_IMPLEMENTATION
#include "toml.h"

static int parse_color_filter(const char *s)
{
    if (!s)
        return 0;

    if (strcmp(s, "grayscale") == 0 || strcmp(s, "gray") == 0 || strcmp(s, "grey") == 0)
        return 1;

    if (strcmp(s, "invert") == 0 || strcmp(s, "inverted") == 0 || strcmp(s, "negative") == 0)
        return 2;

    if (strcmp(s, "contrast") == 0 || strcmp(s, "high-contrast") == 0)
        return 3;

    return 0;
}

static int parse_pip_corner(const char *s)
{
    if (!s)
        return 3;

    if (strcmp(s, "top-left") == 0 || strcmp(s, "top_left") == 0)
        return 0;
    if (strcmp(s, "top-right") == 0 || strcmp(s, "top_right") == 0)
        return 1;
    if (strcmp(s, "bottom-left") == 0 || strcmp(s, "bottom_left") == 0)
        return 2;
    if (strcmp(s, "bottom-right") == 0 || strcmp(s, "bottom_right") == 0)
        return 3;

    MIRU_LOG("config: unknown pip.corner '%s', using bottom-right", s);
    return 3;
}

static int parse_export_format(const char *s)
{
    if (!s)
        return MIRU_EXPORT_PNG;

    if (strcmp(s, "bmp") == 0)
        return MIRU_EXPORT_BMP;

    if (strcmp(s, "png") == 0)
        return MIRU_EXPORT_PNG;

    if (strcmp(s, "jpeg") == 0 || strcmp(s, "jpg") == 0) {
        return MIRU_EXPORT_JPEG;
    }

    if (strcmp(s, "webp") == 0) {
        return MIRU_EXPORT_WEBP;
    }

    MIRU_LOG("config: unknown export format '%s', using png", s);
    return MIRU_EXPORT_PNG;
}

static int parse_hex_rgb(const char *s, float *r, float *g, float *b)
{
    if (!s || !*s)
        return -1;
    if (s[0] == '#')
        s++;

    char *end = NULL;
    unsigned long v = strtoul(s, &end, 16);

    if (end == s || *end != '\0' || v > 0xffffffUL)
        return -1;

    *r = ((v >> 16) & 0xff) / 255.0f;
    *g = ((v >> 8) & 0xff) / 255.0f;
    *b = (v & 0xff) / 255.0f;

    return 0;
}

static int parse_annotate_default(const char *s)
{
    if (!s)
        return 0;

    if (strcmp(s, "rect") == 0 || strcmp(s, "rectangle") == 0)
        return 1;
    if (strcmp(s, "text") == 0)
        return 2;
    if (strcmp(s, "line") == 0)
        return 3;
    if (strcmp(s, "ellipse") == 0)
        return 4;
    if (strcmp(s, "freehand") == 0 || strcmp(s, "free") == 0 || strcmp(s, "pen") == 0)
        return 5;

    return 0;
}

static int parse_loupe_shape(const char *s)
{
    if (!s)
        return 0;

    if (strcmp(s, "ellipse") == 0)
        return 1;
    if (strcmp(s, "circle") == 0)
        return 2;

    return 0;
}

// mkdir -p equivalent: mkdir() only ever creates the final path component,
// so a fresh install where ~/.config itself doesn't exist yet would
// otherwise fail here silently
static int ensure_dir(const char *path)
{
    char tmp[512];
    int n = snprintf(tmp, sizeof(tmp), "%s", path);
    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        return -1;
    }

    size_t len = strlen(tmp);
    if (len > 0 && tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

static int create_default_config(const char *config_dir, const char *config_path)
{
    if (ensure_dir(config_dir) != 0) {
        // fprintf(stderr, "config: failed to create directory %s: %s\n", config_dir, strerror(errno));
        MIRU_LOG("config: failed to create directory %s: %s", config_dir, strerror(errno));
        return -1;
    }

    FILE *f = fopen(config_path, "wx");
    if (!f) {
        if (errno == EEXIST) {
            return 0;
        }
        // fprintf(stderr, "config: failed to create %s: %s\n", config_path, strerror(errno));
        MIRU_LOG("config: failed to create %s: %s", config_path, strerror(errno));
        return -1;
    }

    // deliberately identical to config_load's built-in defaults below —
    // a fresh install must behave exactly like "no config file" until the
    // user actually edits something, not silently adopt different values
    static const char default_config[] = "[zoom]\n"
                                         "factor = 2.0\n"
                                         "increment = 0.25\n"
                                         "max_factor = 10.0\n"
                                         "smooth = false\n"
                                         "upscale = \"bicubic\"\n"
                                         "\n"
                                         "[spotlight]\n"
                                         "radius = 250\n"
                                         "dim = 0.65\n"
                                         "softness = 20\n"
                                         "animation_speed = 14.0\n"
                                         "radius_step = 20.0\n"
                                         "esc_quit = true\n"
                                         "\n"
                                         "[general]\n"
                                         "show_cursor = true\n"
                                         "status_badge = false\n"
                                         "\n"
                                         "[annotate]\n"
                                         "default = \"rect\"\n"
                                         "thickness = 4.0\n"
                                         "color = \"ff3333\"\n"
                                         "text_color = \"ffd933\"\n"
                                         "text_size = 1.0\n"
                                         "\n"
                                         "[loupe]\n"
                                         "shape = \"rect\"\n"
                                         "\n"
                                         "[export]\n"
                                         "format = \"png\"\n"
                                         "\n"
                                         "[filter]\n"
                                         "default = \"none\"\n"
                                         "\n"
                                         "[pip]\n"
                                         "enabled = false\n"
                                         "corner = \"bottom-right\"\n"
                                         "size = 0.2\n"
                                         "margin = 16\n"
                                         "\n"
                                         "[ripple]\n"
                                         "enabled = true\n"
                                         "radius = 60\n"
                                         "duration = 500\n"
                                         "color = \"ff8000\"\n";

    if (fputs(default_config, f) == EOF || fputc('\n', f) == EOF) {
        fclose(f);
        unlink(config_path);
        // fprintf(stderr, "config: failed writing default config to %s\n", config_path);
        MIRU_LOG("config: failed writing default config to %s", config_path);
        return -1;
    }

    // The [keybinds] section is generated from the default keybinds
    struct miru_keybinds default_keybinds;
    keybind_defaults(&default_keybinds);
    keybinds_write(f, &default_keybinds);

    if (fclose(f) != 0) {
        unlink(config_path); // catches a flush failure (e.g. disk full) that fputs alone wouldn't see
        // fprintf(stderr, "config: failed closing default config %s: %s\n", config_path, strerror(errno));
        MIRU_LOG("config: failed closing default config %s: %s", config_path, strerror(errno));
        return -1;
    }

    // fprintf(stderr, "config: created default config at %s\n", config_path);
    MIRU_LOG("config: created default config at %s", config_path);
    return 0;
}

static int get_config_path(char *dir, size_t dir_size, char *file, size_t file_size)
{
    const char *base = getenv("XDG_CONFIG_HOME");
    int n;

    if (!base || !*base) {
        const char *home = getenv("HOME");
        if (!home || !*home) {
            return -1;
        }
        n = snprintf(dir, dir_size, "%s/.config/miru", home);
    } else {
        n = snprintf(dir, dir_size, "%s/miru", base);
    }
    if (n < 0 || (size_t)n >= dir_size) {
        return -1; // truncated — a very long HOME/XDG_CONFIG_HOME must fail loudly, not silently point elsewhere
    }

    n = snprintf(file, file_size, "%s/config.toml", dir);
    if (n < 0 || (size_t)n >= file_size) {
        return -1;
    }

    return 0;
}

int config_get_watch_paths(char *dir, size_t dir_size, char *filename, size_t filename_size)
{
    char full_path[512];
    if (get_config_path(dir, dir_size, full_path, sizeof(full_path)) != 0) {
        return -1;
    }

    int n = snprintf(filename, filename_size, "config.toml");
    if (n < 0 || (size_t)n >= filename_size) {
        return -1;
    }

    return 0;
}

// clamps/rejects anything a user could put in the file that would otherwise
// reach layer_surface/input as NaN, negative, or otherwise nonsensical
static void sanitize_config(struct miru_config *c)
{
    if (!isfinite(c->zoom_factor) || c->zoom_factor < 1.0) {
        // fprintf(stderr, "config: invalid zoom.factor, falling back to default\n");
        MIRU_LOG("config: invalid zoom.factor, falling back to default");
        c->zoom_factor = 2.0;
    }
    if (!isfinite(c->zoom_increment) || c->zoom_increment <= 0.0) {
        // fprintf(stderr, "config: invalid zoom.increment (must be positive), falling back to default\n");
        MIRU_LOG("config: invalid zoom.increment (must be positive), falling back to default");
        c->zoom_increment = 0.25;
    }
    if (!isfinite(c->zoom_max_factor) || c->zoom_max_factor < 1.0) {
        // fprintf(stderr, "config: invalid zoom.max_factor, falling back to default\n");
        MIRU_LOG("config: invalid zoom.max_factor, falling back to default");
        c->zoom_max_factor = 10.0;
    }
    if (c->zoom_factor > c->zoom_max_factor) {
        // fprintf(stderr, "config: zoom.factor exceeds zoom.max_factor, clamping\n");
        MIRU_LOG("config: zoom.factor exceeds zoom.max_factor, clamping");
        c->zoom_factor = c->zoom_max_factor;
    }

    if (!isfinite(c->spotlight_dim) || c->spotlight_dim < 0.0) {
        // fprintf(stderr, "config: invalid spotlight.dim, clamping to 0.0\n");
        MIRU_LOG("config: invalid spotlight.dim, clamping to 0.0");
        c->spotlight_dim = 0.0;
    } else if (c->spotlight_dim > 1.0) {
        // fprintf(stderr, "config: spotlight.dim exceeds 1.0, clamping to 1.0\n");
        MIRU_LOG("config: spotlight.dim exceeds 1.0, clamping to 1.0");
        c->spotlight_dim = 1.0;
    }

    if (c->spotlight_radius < 0) {
        // fprintf(stderr, "config: invalid spotlight.radius, falling back to default\n");
        MIRU_LOG("config: invalid spotlight.radius, falling back to default");
        c->spotlight_radius = 250;
    }

    if (c->spotlight_softness < 0) {
        // fprintf(stderr, "config: invalid spotlight.softness, falling back to default\n");
        MIRU_LOG("config: invalid spotlight.softness, falling back to default");
        c->spotlight_softness = 20;
    }

    if (!isfinite(c->spotlight_animation_speed) || c->spotlight_animation_speed <= 0.0) {
        // fprintf(stderr, "config: invalid spotlight.animation_speed (must be positive). falling back to default\n");
        MIRU_LOG("config: invalid spotlight.animation_speed (must be positive). falling back to default");
        c->spotlight_animation_speed = 14.0;
    } else if (c->spotlight_animation_speed > 60.0) {
        // fprintf(stderr, "config: spotlight.animation_speed exceeds 60.0. clamping\n");
        MIRU_LOG("config: spotlight.animation_speed exceeds 60.0. clamping");
        c->spotlight_animation_speed = 60.0;
    }

    if (!isfinite(c->spotlight_radius_step) || c->spotlight_radius_step <= 0.0) {
        // fprintf(stderr, "config: invalid spotlight.radius_step (must be positive), falling back to defaults\n");
        MIRU_LOG("config: invalid spotlight.radius_step (must be positive), falling back to defaults");
        c->spotlight_radius_step = 20.0;
    } else if (c->spotlight_radius_step > 500.0) {
        // fprintf(stderr, "config: spotlight.radius_step exceeds 500.0, clamping\n");
        MIRU_LOG("config: spotlight.radius_step exceeds 500.0, clamping");
        c->spotlight_radius_step = 500.0;
    }

    if (!isfinite(c->zoom_animation_speed) || c->zoom_animation_speed <= 0)
        c->zoom_animation_speed = 14.0;

    if (c->annotate_default < 0 || c->annotate_default > 5)
        c->annotate_default = 0;

    if (!isfinite(c->annotate_thickness) || c->annotate_thickness < 0.0)
        c->annotate_thickness = 4.0;
    else if (c->annotate_thickness > 64.0)
        c->annotate_thickness = 64.0;

    if (!isfinite(c->annotate_text_size) || c->annotate_text_size < 0.25)
        c->annotate_text_size = 1.0;
    else if (c->annotate_text_size > 8.0)
        c->annotate_text_size = 8.0;

    if (c->loupe_shape < 0 || c->loupe_shape > 2)
        c->loupe_shape = 0;

    if (c->export_format < MIRU_EXPORT_BMP && c->export_format > MIRU_EXPORT_WEBP)
        c->export_format = MIRU_EXPORT_PNG;

    if (c->color_filter < 0 || c->color_filter > 3)
        c->color_filter = 0;

    if (c->pip_corner < 0 || c->pip_corner > 3)
        c->pip_corner = 3;
    if (!isfinite(c->pip_size) || c->pip_size <= 0.0) {
        MIRU_LOG("config: invalid pip.size (must be positive). falling back to default");
        c->pip_size = 0.2;
    } else if (c->pip_size > 0.5) {
        MIRU_LOG("config: pip.size exceeds 0.5, clamping");
        c->pip_size = 0.5;
    } else if (c->pip_size < 0.05) {
        MIRU_LOG("config: pip.size is below 0.05, clamping");
        c->pip_size = 0.05;
    }

    if (c->pip_margin < 0) {
        MIRU_LOG("config: invalid pip.margin, falling back to default");
        c->pip_margin = 16;
    } else if (c->pip_margin > 500) {
        MIRU_LOG("config: pip.margin exceeds 500, clamping");
        c->pip_margin = 500;
    }

    if (c->ripple_radius < 5) {
        MIRU_LOG("config: invalid ripple.radius, falling back to default");
        c->ripple_radius = 60;
    } else if (c->ripple_radius > 500) {
        MIRU_LOG("config: ripple.radius exceeds 500, clamping");
        c->ripple_radius = 500;
    }

    if (c->ripple_duration < 100) {
        MIRU_LOG("config: Invalid ripple.duration, falling back to default");
        c->ripple_duration = 500;
    } else if (c->ripple_duration > 5000) {
        MIRU_LOG("config: ripple.duration exceeds 5000, clamping");
        c->ripple_duration = 5000;
    }
}

void config_load(struct miru_config *out)
{
    // Built-in defaults
    out->zoom_factor = 2.0;
    out->zoom_increment = 0.25;
    out->zoom_max_factor = 10.0;
    out->zoom_smooth = true;
    out->zoom_animation_speed = 14.0;
    out->zoom_upscale = 2;

    out->spotlight_radius = 250;
    out->spotlight_dim = 0.65;
    out->spotlight_softness = 20;
    out->spotlight_animation_speed = 14.0;
    out->spotlight_radius_step = 20.0;
    out->spotlight_esc_quit = true;

    out->show_cursor = true;

    out->annotate_default = 1; // rect
    out->annotate_thickness = 4.0f;
    out->annotate_color_r = 1.0f;
    out->annotate_color_g = 0.2f;
    out->annotate_color_b = 0.2f;
    out->annotate_text_r = 1.0f;
    out->annotate_text_g = 0.85f;
    out->annotate_text_b = 0.2f;
    out->annotate_text_size = 1.0;

    out->loupe_shape = 0;

    out->export_format = MIRU_EXPORT_PNG;

    out->color_filter = 0;

    out->status_badge = false;

    out->pip_enabled = false;
    out->pip_size = 0.2;
    out->pip_corner = 3;
    out->pip_margin = 16;

    out->ripple_enabled = true;
    out->ripple_radius = 60;
    out->ripple_duration = 500;
    out->ripple_color_r = 1.0f;
    out->ripple_color_g = 0.5f;
    out->ripple_color_b = 0.0f;

    keybind_defaults(&out->keybinds);

    char config_dir[512];
    char config_path[512];

    if (get_config_path(config_dir, sizeof(config_dir), config_path, sizeof(config_path)) != 0) {
        // fprintf(stderr, "config: unable to determine config directory\n");
        MIRU_LOG("config: unable to determine config directory");
        return;
    }

    if (access(config_path, F_OK) != 0 && errno == ENOENT) {
        create_default_config(config_dir, config_path);
    }

    struct toml_table *t = toml_parse_file(config_path);
    if (!t) {
        sanitize_config(out); // defensive, built-ins above are already valid, but cheap
        return;
    }

    out->zoom_factor = toml_get_double(t, "zoom", "factor", out->zoom_factor);
    out->zoom_increment = toml_get_double(t, "zoom", "increment", out->zoom_increment);
    out->zoom_max_factor = toml_get_double(t, "zoom", "max_factor", out->zoom_max_factor);
    out->zoom_smooth = toml_get_bool(t, "zoom", "smooth", out->zoom_smooth);
    out->zoom_animation_speed = toml_get_double(t, "zoom", "animation_speed", out->zoom_animation_speed);

    {
        const char *up = toml_get_string(t, "zoom", "upscale", "bicubic");
        if (strcmp(up, "nearest") == 0)
            out->zoom_upscale = 0;
        else if (strcmp(up, "linear") == 0)
            out->zoom_upscale = 1;
        else
            out->zoom_upscale = 2;

        if (out->zoom_upscale < 0 || out->zoom_upscale > 2)
            out->zoom_upscale = 2;
    }

    out->spotlight_radius = toml_get_int(t, "spotlight", "radius", out->spotlight_radius);
    out->spotlight_dim = toml_get_double(t, "spotlight", "dim", out->spotlight_dim);
    out->spotlight_softness = toml_get_int(t, "spotlight", "softness", out->spotlight_softness);
    out->spotlight_animation_speed = toml_get_double(t, "spotlight", "animation_speed", out->spotlight_animation_speed);
    out->spotlight_radius_step = toml_get_double(t, "spotlight", "radius_step", out->spotlight_radius_step);
    out->spotlight_esc_quit = toml_get_bool(t, "spotlight", "esc_quit", out->spotlight_esc_quit);

    out->show_cursor = toml_get_bool(t, "general", "show_cursor", out->show_cursor);
    out->status_badge = toml_get_bool(t, "general", "status_badge", out->status_badge);

    out->annotate_default = parse_annotate_default(toml_get_string(t, "annotate", "default", "arrow"));
    out->annotate_thickness = toml_get_double(t, "annotate", "thickness", out->annotate_thickness);
    out->annotate_text_size = toml_get_double(t, "annotate", "text_size", out->annotate_text_size);

    {
        float r, g, b;

        if (parse_hex_rgb(toml_get_string(t, "annotate", "color", "ff3333"), &r, &g, &b) == 0) {
            out->annotate_color_r = r;
            out->annotate_color_g = g;
            out->annotate_color_b = b;
        }

        if (parse_hex_rgb(toml_get_string(t, "annotate", "text_color", "ffd933"), &r, &g, &b) == 0) {
            out->annotate_text_r = r;
            out->annotate_text_g = g;
            out->annotate_text_b = b;
        }
    }

    out->loupe_shape = parse_loupe_shape(toml_get_string(t, "loupe", "shape", "rect"));

    out->export_format = parse_export_format(toml_get_string(t, "export", "format", "png"));

    out->color_filter = parse_color_filter(toml_get_string(t, "filter", "default", "none"));

    out->pip_enabled = toml_get_bool(t, "pip", "enabled", out->pip_enabled);
    out->pip_corner = parse_pip_corner(toml_get_string(t, "pip", "corner", "bottom-right"));
    out->pip_size = toml_get_double(t, "pip", "size", out->pip_size);
    out->pip_margin = toml_get_int(t, "pip", "margin", out->pip_margin);

    out->ripple_enabled = toml_get_bool(t, "ripple", "enabled", out->ripple_enabled);
    out->ripple_radius = toml_get_int(t, "ripple", "radius", out->ripple_radius);
    out->ripple_duration = toml_get_int(t, "ripple", "duration", out->ripple_duration);
    {
        float r, g, b;
        if (parse_hex_rgb(toml_get_string(t, "ripple", "color", "ff8000"), &r, &g, &b) == 0) {
            out->ripple_color_r = r;
            out->ripple_color_g = g;
            out->ripple_color_b = b;
        }
    }

    keybinds_load(&out->keybinds, t);

    toml_free(t);

    sanitize_config(out);

    MIRU_LOG(
        "config: loaded from %s (zoom factor=%.2f increment=%.2f max=%.2f)\n",
        config_path,
        out->zoom_factor,
        out->zoom_increment,
        out->zoom_max_factor
    );
}

static void trim_newline(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r'))
        s[--n] = '\0';
}

/* Read a line; empty → keep *out unchanged. Returns 0, or -1 on EOF. */
static int prompt_line(const char *label, char *buf, size_t buflen)
{
    fprintf(stdout, "%s", label);
    fflush(stdout);
    if (!fgets(buf, (int)buflen, stdin))
        return -1;
    trim_newline(buf);
    return 0;
}

static int prompt_double(const char *label, double def, double *out)
{
    char buf[128];
    char prompt[256];
    snprintf(prompt, sizeof(prompt), "%s [%.4g]: ", label, def);
    if (prompt_line(prompt, buf, sizeof(buf)) != 0)
        return -1;
    if (buf[0] == '\0') {
        *out = def;
        return 0;
    }
    char *end = NULL;
    double v = strtod(buf, &end);
    if (end == buf || *end != '\0' || !isfinite(v)) {
        fprintf(stderr, "  invalid number, using default %.4g\n", def);
        *out = def;
        return 0;
    }
    *out = v;
    return 0;
}

static int prompt_long(const char *label, long def, long *out)
{
    char buf[128];
    char prompt[256];
    snprintf(prompt, sizeof(prompt), "%s [%ld]: ", label, def);
    if (prompt_line(prompt, buf, sizeof(buf)) != 0)
        return -1;
    if (buf[0] == '\0') {
        *out = def;
        return 0;
    }
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0') {
        fprintf(stderr, "  invalid integer, using default %ld\n", def);
        *out = def;
        return 0;
    }
    *out = v;
    return 0;
}

static int prompt_bool(const char *label, bool def, bool *out)
{
    char buf[64];
    char prompt[256];
    snprintf(prompt, sizeof(prompt), "%s [%s] (y/n): ", label, def ? "y" : "n");
    if (prompt_line(prompt, buf, sizeof(buf)) != 0)
        return -1;
    if (buf[0] == '\0') {
        *out = def;
        return 0;
    }
    if (buf[0] == 'y' || buf[0] == 'Y' || strcmp(buf, "true") == 0 || strcmp(buf, "1") == 0) {
        *out = true;
    } else if (buf[0] == 'n' || buf[0] == 'N' || strcmp(buf, "false") == 0 || strcmp(buf, "0") == 0) {
        *out = false;
    } else {
        fprintf(stderr, "  invalid, using default %s\n", def ? "y" : "n");
        *out = def;
    }
    return 0;
}

/* options[0..n-1]; returns chosen index (default if empty/invalid). */
static int prompt_choice(const char *label, const char *const *options, int n, int def)
{
    fprintf(stdout, "%s\n", label);
    for (int i = 0; i < n; i++)
        fprintf(stdout, "  %d) %s%s\n", i + 1, options[i], i == def ? "  (default)" : "");
    char buf[64];
    char prompt[64];
    snprintf(prompt, sizeof(prompt), "Choice [%d]: ", def + 1);
    if (prompt_line(prompt, buf, sizeof(buf)) != 0)
        return def;
    if (buf[0] == '\0')
        return def;
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0' || v < 1 || v > n) {
        fprintf(stderr, "  invalid, using default\n");
        return def;
    }
    return (int)v - 1;
}

static int prompt_hex_rgb(const char *label, const char *def_hex, float *r, float *g, float *b)
{
    char buf[64];
    char prompt[128];
    snprintf(prompt, sizeof(prompt), "%s [%s]: ", label, def_hex);
    if (prompt_line(prompt, buf, sizeof(buf)) != 0)
        return -1;
    const char *s = buf[0] ? buf : def_hex;
    if (parse_hex_rgb(s, r, g, b) != 0) {
        fprintf(stderr, "  invalid hex, using %s\n", def_hex);
        parse_hex_rgb(def_hex, r, g, b);
    }
    return 0;
}

static const char *export_format_name(int v)
{
    switch (v) {
    case MIRU_EXPORT_BMP:
        return "bmp";
    case MIRU_EXPORT_JPEG:
        return "jpeg";
    case MIRU_EXPORT_WEBP:
        return "webp";
    default:
        return "png";
    }
}

static const char *upscale_name(int v)
{
    if (v == 0)
        return "nearest";
    if (v == 1)
        return "linear";
    return "bicubic";
}

static const char *annotate_name(int v)
{
    switch (v) {
    case 1:
        return "rect";
    case 2:
        return "text";
    case 3:
        return "line";
    case 4:
        return "ellipse";
    case 5:
        return "freehand";
    default:
        return "arrow";
    }
}

static const char *loupe_name(int v)
{
    if (v == 1)
        return "ellipse";
    if (v == 2)
        return "circle";
    return "rect";
}

static const char *filter_name(int v)
{
    if (v == 1)
        return "grayscale";
    if (v == 2)
        return "invert";
    if (v == 3)
        return "contrast";
    return "none";
}

static const char *pip_corner_name(int v)
{
    switch (v) {
    case 0:
        return "top-left";
    case 1:
        return "top-right";
    case 2:
        return "bottom-left";
    case 3:
        return "bottom-right";
    default:
        return "bottom-right";
    }
}

static int write_config_file(const char *path, const struct miru_config *c)
{
    FILE *f = fopen(path, "w");
    if (!f) {
        MIRU_LOG("config: failed to write %s: %s", path, strerror(errno));
        return -1;
    }

    fprintf(
        f,
        "[zoom]\n"
        "factor = %.4g\n"
        "increment = %.4g\n"
        "max_factor = %.4g\n"
        "smooth = %s\n"
        "animation_speed = %.4g\n"
        "upscale = \"%s\"\n"
        "\n"
        "[spotlight]\n"
        "radius = %ld\n"
        "dim = %.4g\n"
        "softness = %ld\n"
        "animation_speed = %.4g\n"
        "radius_step = %.4g\n"
        "\n"
        "[general]\n"
        "show_cursor = %s\n"
        "status_badge = %s\n"
        "\n"
        "[annotate]\n"
        "default = \"%s\"\n"
        "thickness = %.4g\n"
        "color = \"%02x%02x%02x\"\n"
        "text_color = \"%02x%02x%02x\"\n"
        "text_size = %.4g\n"
        "\n"
        "[loupe]\n"
        "shape = \"%s\"\n"
        "\n"
        "[export]\n"
        "format = \"%s\"\n"
        "\n"
        "[filter]\n"
        "default = \"%s\"\n"
        "\n"
        "[pip]\n"
        "enabled = %s\n"
        "corner = \"%s\"\n"
        "size = %.4g\n"
        "margin = %ld\n"
        "\n"
        "[ripple]\n"
        "enabled = %s\n"
        "radius = %ld\n"
        "duration = %ld\n"
        "color = \"%02x%02x%02x\"\n",
        c->zoom_factor,
        c->zoom_increment,
        c->zoom_max_factor,
        c->zoom_smooth ? "true" : "false",
        c->zoom_animation_speed,
        upscale_name(c->zoom_upscale),
        c->spotlight_radius,
        c->spotlight_dim,
        c->spotlight_softness,
        c->spotlight_animation_speed,
        c->spotlight_radius_step,
        c->show_cursor ? "true" : "false",
        c->status_badge ? "true" : "false",
        annotate_name(c->annotate_default),
        c->annotate_thickness,
        (unsigned)(c->annotate_color_r * 255.0f + 0.5f),
        (unsigned)(c->annotate_color_g * 255.0f + 0.5f),
        (unsigned)(c->annotate_color_b * 255.0f + 0.5f),
        (unsigned)(c->annotate_text_r * 255.0f + 0.5f),
        (unsigned)(c->annotate_text_g * 255.0f + 0.5f),
        (unsigned)(c->annotate_text_b * 255.0f + 0.5f),
        c->annotate_text_size,
        loupe_name(c->loupe_shape),
        export_format_name(c->export_format),
        filter_name(c->color_filter),
        c->pip_enabled ? "true" : "false",
        pip_corner_name(c->pip_corner),
        c->pip_size,
        c->pip_margin,
        c->ripple_enabled ? "true" : "false",
        c->ripple_radius,
        c->ripple_duration,
        (unsigned)(c->ripple_color_r * 255.0f + 0.5f),
        (unsigned)(c->ripple_color_g * 255.0f + 0.5f),
        (unsigned)(c->ripple_color_b * 255.0f + 0.5f)
    );

    fputc('\n', f);
    keybinds_write(f, &c->keybinds);

    if (fclose(f) != 0) {
        unlink(path);
        return -1;
    }
    return 0;
}

int config_gen_interactive(void)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fprintf(stderr, "config: --gen-config requires an interactive terminal\n");
        return -1;
    }

    struct miru_config c;
    memset(&c, 0, sizeof(c));
    /* Start from built-in defaults (no file create side-effects). */
    c.zoom_factor = 2.0;
    c.zoom_increment = 0.25;
    c.zoom_max_factor = 10.0;
    c.zoom_smooth = false;
    c.zoom_animation_speed = 14.0;
    c.zoom_upscale = 2;
    c.spotlight_radius = 250;
    c.spotlight_dim = 0.65;
    c.spotlight_softness = 20;
    c.spotlight_animation_speed = 14.0;
    c.spotlight_radius_step = 20.0;
    c.show_cursor = true;
    c.status_badge = false;
    c.annotate_default = 1;
    c.annotate_thickness = 4.0;
    c.annotate_color_r = 1.0f;
    c.annotate_color_g = 0.2f;
    c.annotate_color_b = 0.2f;
    c.annotate_text_r = 1.0f;
    c.annotate_text_g = 0.85f;
    c.annotate_text_b = 0.2f;
    c.annotate_text_size = 1.0;
    c.loupe_shape = 0;
    c.export_format = MIRU_EXPORT_PNG;
    c.color_filter = 0;
    c.pip_enabled = false;
    c.pip_corner = 3;
    c.pip_size = 0.2;
    c.pip_margin = 16;
    c.ripple_enabled = true;
    c.ripple_radius = 60;
    c.ripple_duration = 500;
    c.ripple_color_r = 1.0f;
    c.ripple_color_g = 0.5f;
    c.ripple_color_b = 0.0f;

    keybind_defaults(&c.keybinds);

    printf("Miru interactive config generator\n");
    printf("Press Enter to keep the default shown in [brackets].\n\n");

    printf("--- Zoom ---\n");
    if (prompt_double("factor", c.zoom_factor, &c.zoom_factor) != 0)
        return -1;
    if (prompt_double("increment", c.zoom_increment, &c.zoom_increment) != 0)
        return -1;
    if (prompt_double("max_factor", c.zoom_max_factor, &c.zoom_max_factor) != 0)
        return -1;
    if (prompt_bool("smooth", c.zoom_smooth, &c.zoom_smooth) != 0)
        return -1;
    if (prompt_double("animation_speed", c.zoom_animation_speed, &c.zoom_animation_speed) != 0)
        return -1;
    {
        static const char *const opts[] = { "nearest", "linear", "bicubic" };
        c.zoom_upscale = prompt_choice("upscale", opts, 3, c.zoom_upscale);
    }

    printf("\n--- Spotlight ---\n");
    if (prompt_long("radius", c.spotlight_radius, &c.spotlight_radius) != 0)
        return -1;
    if (prompt_double("dim (0–1)", c.spotlight_dim, &c.spotlight_dim) != 0)
        return -1;
    if (prompt_long("softness", c.spotlight_softness, &c.spotlight_softness) != 0)
        return -1;
    if (prompt_double("animation_speed", c.spotlight_animation_speed, &c.spotlight_animation_speed) != 0)
        return -1;
    if (prompt_double("radius_step", c.spotlight_radius_step, &c.spotlight_radius_step) != 0)
        return -1;

    printf("\n--- General ---\n");
    if (prompt_bool("show_cursor", c.show_cursor, &c.show_cursor) != 0)
        return -1;
    if (prompt_bool("status_badge", c.status_badge, &c.status_badge) != 0)
        return -1;

    printf("\n--- Annotate ---\n");
    {
        static const char *const opts[] = { "arrow", "rect", "text", "line", "ellipse", "freehand" };
        c.annotate_default = prompt_choice("default tool", opts, 6, c.annotate_default);
    }
    if (prompt_double("thickness", c.annotate_thickness, &c.annotate_thickness) != 0)
        return -1;
    if (prompt_hex_rgb("color (RRGGBB)", "ff3333", &c.annotate_color_r, &c.annotate_color_g, &c.annotate_color_b) != 0)
        return -1;
    if (prompt_hex_rgb("text_color (RRGGBB)", "ffd933", &c.annotate_text_r, &c.annotate_text_g, &c.annotate_text_b) !=
        0)
        return -1;
    if (prompt_double("text_size", c.annotate_text_size, &c.annotate_text_size) != 0)
        return -1;

    printf("\n--- Loupe ---\n");
    {
        static const char *const opts[] = { "rect", "ellipse", "circle" };
        c.loupe_shape = prompt_choice("shape", opts, 3, c.loupe_shape);
    }

    printf("\n--- Export ---\n");
    {
        static const char *const opts[] = { "png", "bmp", "jpeg", "webp" };
        static const int formats[] = { MIRU_EXPORT_PNG, MIRU_EXPORT_BMP, MIRU_EXPORT_JPEG, MIRU_EXPORT_WEBP };
        int def = 0;
        for (int k = 0; k < 4; k++) {
            if (formats[k] == c.export_format)
                def = k;
        }

        c.export_format = formats[prompt_choice("format", opts, 4, def)];
    }

    printf("\n--- Filter ---\n");
    {
        static const char *const opts[] = { "none", "grayscale", "invert", "contrast" };
        c.color_filter = prompt_choice("default", opts, 4, c.color_filter);
    }

    printf("\n--- PIP Minimap ---\n");
    if (prompt_bool("enabled", c.pip_enabled, &c.pip_enabled) != 0)
        return -1;
    {
        static const char *const opts[] = { "top-left", "top-right", "bottom-left", "bottom-right" };
        c.pip_corner = prompt_choice("corner", opts, 4, c.pip_corner);
    }
    if (prompt_double("size (0.05 - 0.5 of screen width)", c.pip_size, &c.pip_size) != 0)
        return -1;
    if (prompt_long("margin", c.pip_margin, &c.pip_margin) != 0)
        return -1;

    printf("\n--- Click Ripple ---\n");
    if (prompt_bool("enabled", c.ripple_enabled, &c.ripple_enabled) != 0)
        return -1;
    if (prompt_long("radius", c.ripple_radius, &c.ripple_radius) != 0)
        return -1;
    if (prompt_long("duration (ms)", c.ripple_duration, &c.ripple_duration) != 0)
        return -1;
    if (prompt_hex_rgb("color (RRGGBB)", "ff8000", &c.ripple_color_r, &c.ripple_color_g, &c.ripple_color_b))
        return -1;

    sanitize_config(&c);

    char config_dir[512];
    char config_path[512];
    if (get_config_path(config_dir, sizeof(config_dir), config_path, sizeof(config_path)) != 0) {
        fprintf(stderr, "config: cannot resolve config path\n");
        return -1;
    }
    if (ensure_dir(config_dir) != 0) {
        fprintf(stderr, "config: cannot create %s: %s\n", config_dir, strerror(errno));
        return -1;
    }

    if (access(config_path, F_OK) == 0) {
        bool overwrite = false;
        if (prompt_bool("Config already exists. Overwrite", false, &overwrite) != 0)
            return -1;
        if (!overwrite) {
            printf("Aborted.\n");
            return -1;
        }
    }

    if (write_config_file(config_path, &c) != 0)
        return -1;

    printf("\nWrote %s\n", config_path);
    return 0;
}
