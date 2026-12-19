#include "annotations.h"
#include <GLES2/gl2.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "gl_renderer.h"
#include "debug.h"
#include <wayland-client-protocol.h>
#include "help_window.h"
#include "font8x8_basic.h"
#include "shaders.h"

#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT 0x80E1
#endif /* ifndef MACRO */

#define DRM_FORMAT_ARGB8888 0x34325241
#define DRM_FORMAT_XRGB8888 0x34325258

// static const char *vertex_shader_src = "attribute vec2 a_position;\n"
//                                        "attribute vec2 a_texcoord;\n"
//                                        "varying vec2 v_texcoord;\n"
//                                        "void main() {\n"
//                                        "    v_texcoord = a_texcoord;\n"
//                                        "    gl_Position = vec4(a_position, 0.0, 1.0);\n"
//                                        "}\n";
//
// static const char *fragment_shader_src = "precision mediump float;\n"
//                                          "varying vec2 v_texcoord;\n"
//                                          "uniform sampler2D u_texture;\n"
//                                          "uniform vec2 u_crop_origin;\n"
//                                          "uniform vec2 u_crop_scale;\n"
//                                          "uniform float u_y_invert;\n"
//                                          "uniform vec2 u_cursor_px;\n"
//                                          "uniform vec2 u_resolution;\n"
//                                          "uniform float u_spotlight_enabled;\n"
//                                          "uniform float u_spotlight_radius;\n"
//                                          "uniform float u_spotlight_softness;\n"
//                                          "uniform float u_spotlight_dim;\n"
//                                          "uniform vec2 u_texel_size;\n"
//                                          "uniform float u_upscale;\n"
//                                          "uniform float u_ellipse_mask;\n"
//                                          "uniform float u_filter;\n"
//                                          "\n"
//                                          "vec4 cubic(float v) {\n"
//                                          "    vec4 n = vec4(1.0, 2.0, 3.0, 4.0) - v;\n"
//                                          "    vec4 s = n * n * n;\n"
//                                          "    float x = s.x;\n"
//                                          "    float y = s.y - 4.0 * s.x;\n"
//                                          "    float z = s.z - 4.0 * s.y + 6.0 * s.x;\n"
//                                          "    float w = 6.0 - x - y - z;\n"
//                                          "    return vec4(x, y, z, w) * (1.0 / 6.0);\n"
//                                          "}\n"
//                                          "\n"
//                                          "vec3 textureBicubic(sampler2D tex, vec2 uv) {\n"
//                                          "    vec2 texSize = 1.0 / u_texel_size;\n"
//                                          "    vec2 invTexSize = u_texel_size;\n"
//                                          "    uv = uv * texSize - 0.5;\n"
//                                          "    vec2 fxy = fract(uv);\n"
//                                          "    uv -= fxy;\n"
//                                          "    vec4 xcubic = cubic(fxy.x);\n"
//                                          "    vec4 ycubic = cubic(fxy.y);\n"
//                                          "    vec4 c = uv.xxyy + vec2(-0.5, 1.5).xyxy;\n"
//                                          "    vec4 s = vec4(xcubic.xz + xcubic.yw, ycubic.xz + ycubic.yw);\n"
//                                          "    vec4 offset = c + vec4(xcubic.yw, ycubic.yw) / s;\n"
//                                          "    offset *= invTexSize.xxyy;\n"
//                                          "    vec4 sample0 = texture2D(tex, offset.xz);\n"
//                                          "    vec4 sample1 = texture2D(tex, offset.yz);\n"
//                                          "    vec4 sample2 = texture2D(tex, offset.xw);\n"
//                                          "    vec4 sample3 = texture2D(tex, offset.yw);\n"
//                                          "    float sx = s.x / (s.x + s.y);\n"
//                                          "    float sy = s.z / (s.z + s.w);\n"
//                                          "    return mix(mix(sample3.rgb, sample2.rgb, sx),\n"
//                                          "               mix(sample1.rgb, sample0.rgb, sx), sy);\n"
//                                          "}\n"
//                                          "\n"
//                                          "void main() {\n"
//                                          "    vec2 uv = v_texcoord;\n"
//                                          "    if (u_ellipse_mask > 0.5) {\n"
//                                          "        vec2 p = (v_texcoord - vec2(0.5)) * 2.0;\n"
//                                          "        if (dot(p, p) > 1.0) discard;\n"
//                                          "    }\n"
//                                          "    if (u_y_invert > 0.5) { uv.y = 1.0 - uv.y; }\n"
//                                          "    vec2 sample_uv = u_crop_origin + uv * u_crop_scale;\n"
//                                          "    vec3 color;\n"
//                                          "    if (u_upscale > 1.5) {\n"
//                                          "        color = textureBicubic(u_texture, sample_uv);\n"
//                                          "    } else {\n"
//                                          "        color = texture2D(u_texture, sample_uv).rgb;\n"
//                                          "    }\n"
//                                          "    if (u_filter > 2.5) {\n"
//                                          "          color = clamp((color - 0.5) * 1.8 + 0.5, 0.0, 1.0);\n"
//                                          "    } else if (u_filter > 1.5) {\n"
//                                          "          color = 1.0 - color;\n"
//                                          "    } else if (u_filter > 0.5) {\n"
//                                          "          float g = dot(color, vec3(0.299, 0.587, 0.114));\n"
//                                          "          color = vec3(g);\n"
//                                          "    }\n"
//                                          "    if (u_spotlight_enabled > 0.5) {\n"
//                                          "        vec2 frag_px = gl_FragCoord.xy;\n"
//                                          "        float dist = distance(frag_px, u_cursor_px);\n"
//                                          "        float inner = max(u_spotlight_radius - u_spotlight_softness, 0.0);\n"
//                                          "        float outer = u_spotlight_radius + u_spotlight_softness;\n"
//                                          "        float t = smoothstep(inner, outer, dist);\n"
//                                          "        color *= (1.0 - u_spotlight_dim * t);\n"
//                                          "    }\n"
//                                          "    gl_FragColor = vec4(color, 1.0);\n"
//                                          "}\n";
//
// static const char *line_vs = "attribute vec2 a_position;\n"
//                              "void main() {\n"
//                              "   gl_Position = vec4(a_position, 0.0, 1.0);\n"
//                              "}\n";
//
// static const char *line_fs = "precision mediump float;\n"
//                              "uniform vec4 u_color;\n"
//                              "void main() {\n"
//                              "   gl_FragColor = u_color;\n"
//                              "}\n";
//
// static const char *spotlight_vs = "attribute vec2 a_position;\n"
//                                   "void main() {\n"
//                                   "     gl_Position = vec4(a_position, 0.0, 1.0);\n"
//                                   "}\n";
//
// static const char *spotlight_fs = "precision mediump float;\n"
//                                   "uniform vec2 u_cursor;\n"
//                                   "uniform vec2 u_resolution;\n"
//                                   "uniform float u_radius;\n"
//                                   "uniform float u_softness;\n"
//                                   "uniform float u_dim;\n"
//                                   "void main() {\n"
//                                   "     float dist = distance(gl_FragCoord.xy, u_cursor);\n"
//                                   "     float soft = max(u_softness, 1.0);\n"
//                                   "     float inner = max(u_radius - soft, 0.0);\n"
//                                   "     float outer = u_radius + soft;\n"
//                                   "     float t = smoothstep(inner, outer, dist);\n"
//                                   "     float a = u_dim * t;\n"
//                                   "     gl_FragColor = vec4(0.0, 0.0, 0.0, a);\n"
//                                   "}\n";

static GLuint compile_shader(GLenum type, const char *src)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    GLint status = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (!status) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        // if (miru_debug_enabled()) {
        //     fprintf(stderr, "gl_renderer: shader compile failed: %s\n", log);
        // }
        MIRU_DBG("gl_renderer: shader compile failed: %s", log);

        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

int gl_renderer_init(struct miru_gl_renderer *r)
{
    memset(r, 0, sizeof(*r));

    GLuint vs = compile_shader(GL_VERTEX_SHADER, miru_shader_quad_vert);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, miru_shader_quad_frag);

    if (!vs || !fs)
        return -1;

    r->program = glCreateProgram();
    glAttachShader(r->program, vs);
    glAttachShader(r->program, fs);

    glLinkProgram(r->program);

    GLint linked = 0;
    glGetProgramiv(r->program, GL_LINK_STATUS, &linked);
    glDeleteShader(vs);
    glDeleteShader(fs);

    if (!linked) {
        char log[512];
        glGetProgramInfoLog(r->program, sizeof(log), NULL, log);
        // fprintf(stderr, "gl_renderer: program link failed: %s\n", log);
        MIRU_LOG("gl_renderer: program link failed: %s", log);
        return -1;
    }
    r->a_position = glGetAttribLocation(r->program, "a_position");
    r->a_texcoord = glGetAttribLocation(r->program, "a_texcoord");
    r->u_texture = glGetUniformLocation(r->program, "u_texture");
    r->u_crop_origin = glGetUniformLocation(r->program, "u_crop_origin");
    r->u_crop_scale = glGetUniformLocation(r->program, "u_crop_scale");
    r->u_y_invert = glGetUniformLocation(r->program, "u_y_invert");
    r->u_cursor_px = glGetUniformLocation(r->program, "u_cursor_px");
    r->u_resolution = glGetUniformLocation(r->program, "u_resolution");
    r->u_spotlight_enabled = glGetUniformLocation(r->program, "u_spotlight_enabled");
    r->u_spotlight_dim = glGetUniformLocation(r->program, "u_spotlight_dim");
    r->u_spotlight_radius = glGetUniformLocation(r->program, "u_spotlight_radius");
    r->u_spotlight_softness = glGetUniformLocation(r->program, "u_spotlight_softness");
    r->u_texel_size = glGetUniformLocation(r->program, "u_texel_size");
    r->u_upscale = glGetUniformLocation(r->program, "u_upscale");
    r->u_ellipse_mask = glGetUniformLocation(r->program, "u_ellipse_mask");
    r->tex_w = 0;
    r->tex_h = 0;
    r->upscale_mode = 2;
    r->u_filter = glGetUniformLocation(r->program, "u_filter");

    float verts[] = {
        // x, y (clip space), u, v
        -1.0f, -1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
    };

    glGenBuffers(1, &r->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glGenTextures(1, &r->texture);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint lvs = compile_shader(GL_VERTEX_SHADER, miru_shader_line_vert);
    GLuint lfs = compile_shader(GL_FRAGMENT_SHADER, miru_shader_line_frag);

    if (!lvs || !lfs) {
        return -1;
    }

    r->line_program = glCreateProgram();
    glAttachShader(r->line_program, lvs);
    glAttachShader(r->line_program, lfs);
    glLinkProgram(r->line_program);
    glDeleteShader(lvs);
    glDeleteShader(lfs);

    GLint ok = 0;
    glGetProgramiv(r->line_program, GL_LINK_STATUS, &ok);

    if (!ok)
        return -1;

    r->line_a_pos = glGetAttribLocation(r->line_program, "a_position");
    r->line_u_color = glGetUniformLocation(r->line_program, "u_color");
    glGenBuffers(1, &r->line_vbo);

    GLuint svs = compile_shader(GL_VERTEX_SHADER, miru_shader_spotlight_vert);
    GLuint sfs = compile_shader(GL_FRAGMENT_SHADER, miru_shader_spotlight_frag);

    if (!svs || !sfs)
        return -1;

    r->spotlight_program = glCreateProgram();
    glAttachShader(r->spotlight_program, svs);
    glAttachShader(r->spotlight_program, sfs);
    glLinkProgram(r->spotlight_program);

    glDeleteShader(svs);
    glDeleteShader(sfs);
    ok = 0;

    glGetProgramiv(r->spotlight_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        MIRU_LOG("gl_renderer: spotlight program link failed");
        return -1;
    }

    r->spotlight_a_pos = glGetAttribLocation(r->spotlight_program, "a_position");
    r->spotlight_u_cursor = glGetUniformLocation(r->spotlight_program, "u_cursor");
    r->spotlight_u_resolution = glGetUniformLocation(r->spotlight_program, "u_resolution");
    r->spotlight_u_radius = glGetUniformLocation(r->spotlight_program, "u_radius");
    r->spotlight_u_softness = glGetUniformLocation(r->spotlight_program, "u_softness");
    r->spotlight_u_dim = glGetUniformLocation(r->spotlight_program, "u_dim");

    return 0;
}

void gl_renderer_upload_texture(
    struct miru_gl_renderer *r,
    const uint8_t *pixels,
    int width,
    int height,
    int stride,
    uint32_t format
)
{
    // fprintf(
    //     stderr,
    //     "gl_renderer: upload width=%d height=%d stride=%d (width*4=%d) %s path\n",
    //     width,
    //     height,
    //     stride,
    //     width * 4,
    //     (stride == width * 4) ? "FAST" : "ROW BY ROW"
    // );
    MIRU_LOG(
        "gl_renderer: upload width=%d height=%d stride=%d (width*4=%d) %s path",
        width,
        height,
        stride,
        width * 4,
        (stride == width * 4) ? "FAST" : "ROW BY ROW"
    );

    GLenum gl_fmt = GL_RGBA;
    bool need_swizzle = false;

    switch (format) {
    case WL_SHM_FORMAT_ARGB8888:
    case WL_SHM_FORMAT_XRGB8888:
    case DRM_FORMAT_ARGB8888:
    case DRM_FORMAT_XRGB8888:
        // little-endian BGRA in memory
        gl_fmt = GL_BGRA_EXT;
        break;
    case WL_SHM_FORMAT_ABGR8888:
    case WL_SHM_FORMAT_XBGR8888:
        gl_fmt = GL_RGBA;
        break;
    default:
        gl_fmt = GL_RGBA;
        break;
    }

    glBindTexture(GL_TEXTURE_2D, r->texture);
    if (stride == width * 4) {
        glTexImage2D(GL_TEXTURE_2D, 0, (GLint)gl_fmt, width, height, 0, gl_fmt, GL_UNSIGNED_BYTE, pixels);
    } else {
        glTexImage2D(GL_TEXTURE_2D, 0, (GLint)gl_fmt, width, height, 0, gl_fmt, GL_UNSIGNED_BYTE, NULL);
        for (int y = 0; y < height; y++) {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y, width, 1, gl_fmt, GL_UNSIGNED_BYTE, pixels + (size_t)y * stride);
        }
    }
    {
        GLenum err = glGetError();
        if (err == !GL_NO_ERROR) {
            MIRU_LOG(
                "gl_renderer: upload failed glerr=0x%x format=0x%x gl_fmt=0x%x", (unsigned)err, format, (unsigned)gl_fmt
            );
        }
    }

    r->tex_w = width;
    r->tex_h = height;
    gl_renderer_set_upscale(r, r->upscale_mode);
}

void gl_renderer_draw(
    struct miru_gl_renderer *r,
    float crop_x,
    float crop_y,
    float crop_w,
    float crop_h,
    int y_invert,
    float cursor_px_x,
    float cursor_px_y,
    int viewport_w,
    int viewport_h,
    bool spotlight_enabled,
    float spotlight_radius,
    float spotlight_softness,
    float spotlight_dim,
    int color_filter
)
{
    glViewport(0, 0, viewport_w, viewport_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(r->program);

    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glEnableVertexAttribArray(r->a_position);
    glVertexAttribPointer(r->a_position, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(r->a_texcoord);
    glVertexAttribPointer(r->a_texcoord, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glUniform1i(r->u_texture, 0);
    glUniform2f(r->u_crop_origin, crop_x, crop_y);
    glUniform2f(r->u_crop_scale, crop_w, crop_h);
    glUniform1f(r->u_y_invert, y_invert ? 1.0f : 0.0f);
    glUniform2f(r->u_cursor_px, cursor_px_x, cursor_px_y);
    glUniform2f(r->u_resolution, (float)viewport_w, (float)viewport_h);
    glUniform1f(r->u_spotlight_enabled, spotlight_enabled ? 1.0f : 0.0f);
    glUniform1f(r->u_spotlight_radius, spotlight_radius);
    glUniform1f(r->u_spotlight_softness, spotlight_softness);
    glUniform1f(r->u_spotlight_dim, spotlight_dim);
    glUniform1f(r->u_filter, (float)color_filter);

    if (r->tex_w > 0 && r->tex_h > 0)
        glUniform2f(r->u_texel_size, 1.0f / (float)r->tex_w, 1.0f / (float)r->tex_h);
    else
        glUniform2f(r->u_texel_size, 1.0f, 1.0f);

    glUniform1f(r->u_upscale, (float)r->upscale_mode);

    glUniform1f(r->u_ellipse_mask, 0.0f);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void gl_renderer_cleanup(struct miru_gl_renderer *r)
{
    if (r->texture)
        glDeleteTextures(1, &r->texture);
    if (r->vbo)
        glDeleteBuffers(1, &r->vbo);
    if (r->program)
        glDeleteProgram(r->program);
    if (r->line_vbo) {
        glDeleteBuffers(1, &r->line_vbo);
    }
    if (r->line_program) {
        glDeleteProgram(r->line_program);
    }
    if (r->spotlight_program) {
        glDeleteProgram(r->spotlight_program);
    }
    memset(r, 0, sizeof(*r));
}

static void emit_line(
    struct miru_gl_renderer *r,
    float x0,
    float y0,
    float x1,
    float y1,
    float src_left,
    float src_top,
    float src_w,
    float src_h,
    float cr,
    float cg,
    float cb,
    float ca,
    float thickness_px,
    int viewport_w
)
{
    float nx0, ny0, nx1, ny1;

    annotation_buffer_to_ndc(x0, y0, src_left, src_top, src_w, src_h, &nx0, &ny0);
    annotation_buffer_to_ndc(x1, y1, src_left, src_top, src_w, src_h, &nx1, &ny1);

    float lw = thickness_px * ((float)viewport_w / (src_w > 1.f ? src_w : 1.f));
    if (lw < 1.f)
        lw = 1.f;
    if (lw > 8.f)
        lw = 8.f;

    glLineWidth(lw);

    float verts[] = { nx0, ny0, nx1, ny1 };
    glUniform4f(r->line_u_color, cr, cg, cb, ca);
    glBindBuffer(GL_ARRAY_BUFFER, r->line_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(r->line_a_pos);
    glVertexAttribPointer(r->line_a_pos, 2, GL_FLOAT, GL_FALSE, 0, (void *)0);
    glDrawArrays(GL_LINES, 0, 2);
}

static void emit_arrow(
    struct miru_gl_renderer *r,
    float x0,
    float y0,
    float x1,
    float y1,
    float src_left,
    float src_top,
    float src_w,
    float src_h,
    float cr,
    float cg,
    float cb,
    float ca,
    float thickness,
    int viewport_w
)
{
    emit_line(r, x0, y0, x1, y1, src_left, src_top, src_w, src_h, cr, cg, cb, ca, thickness, viewport_w);

    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.f)
        return;

    dx /= len;
    dy /= len;

    float head = thickness * 4.0f;
    if (head < 12.f)
        head = 12.f;

    float px = -dy, py = dx; // Perpendicular
    float ax = x1 - dx * head + px * head * 0.5f;
    float ay = y1 - dy * head + py * head * 0.5f;
    float bx = x1 - dx * head - px * head * 0.5f;
    float by = y1 - dy * head - py * head * 0.5f;

    emit_line(r, x1, y1, ax, ay, src_left, src_top, src_w, src_h, cr, cg, cb, ca, thickness, viewport_w);
    emit_line(r, x1, y1, bx, by, src_left, src_top, src_w, src_h, cr, cg, cb, ca, thickness, viewport_w);
}

static void emit_solid_quad(
    struct miru_gl_renderer *r,
    float x0,
    float y0,
    float x1,
    float y1,
    float cr,
    float cg,
    float cb,
    float ca
)
{
    float verts[] = {
        x0, y0, x1, y0, x0, y1, x1, y1,
    };

    glUniform4f(r->line_u_color, cr, cg, cb, ca);
    glBindBuffer(GL_ARRAY_BUFFER, r->line_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(r->line_a_pos);
    glVertexAttribPointer(r->line_a_pos, 2, GL_FLOAT, GL_FALSE, 0, (void *)0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void draw_glyph(
    struct miru_gl_renderer *r,
    int ch,
    float ndc_x,
    float ndc_y,
    float px_w,
    float px_h,
    float cr,
    float cg,
    float cb,
    float ca
)
{
    if (ch < 0 || ch > 127)
        return;

    const unsigned char *g = font8x8_basic[ch];
    for (int row = 0; row < 8; row++) {
        unsigned char bits = g[row];
        for (int col = 0; col < 8; col++) {
            if (!(bits & (1u << col)))
                continue;

            float x0 = ndc_x + (float)col * px_w;
            float y0 = ndc_y - (float)row * px_h;
            float x1 = x0 + px_w;
            float y1 = y0 - px_h;

            emit_solid_quad(r, x0, y0, x1, y1, cr, cg, cb, ca);
        }
    }
}

static void draw_text_line(
    struct miru_gl_renderer *r,
    const char *s,
    float ndc_x,
    float ndc_y,
    float px_w,
    float px_h,
    float cr,
    float cg,
    float cb,
    float ca
)
{
    for (const char *p = s; *p; p++) {
        draw_glyph(r, (unsigned char)*p, ndc_x, ndc_y, px_w, px_h, cr, cg, cb, ca);
        ndc_x += px_w * 8.0f;
    }
}

void gl_renderer_draw_annotations(
    struct miru_gl_renderer *r,
    const struct miru_annotation_state *ann,
    float src_left,
    float src_top,
    float src_w,
    float src_h,
    int viewport_w,
    int viewport_h
)
{
    (void)viewport_h;
    if (!ann)
        return;

    if (ann->count == 0 && !ann->dragging && !ann->mode)
        return;

    glUseProgram(r->line_program);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (ann->mode) {
        float t = 6.f;
        float L = 0.f;
        float T = 0.f;
        float R = src_left + src_w;
        float B = src_top + src_h;

        emit_line(r, src_left, src_top, R, src_top, src_left, src_top, src_w, src_h, 1.f, 0.5f, 0.f, 1.f, t, viewport_w);
        emit_line(r, R, src_top, R, B, src_left, src_top, src_w, src_h, 1.f, 0.5f, 0.f, 1.f, t, viewport_w);
        emit_line(r, R, B, src_left, B, src_left, src_top, src_w, src_h, 1.f, 0.5f, 0.f, 1.f, t, viewport_w);
        emit_line(
            r, src_left, B, src_left, src_top, src_left, src_top, src_w, src_h, 1.f, 0.5f, 0.f, 1.f, t, viewport_w
        );
    }

    for (int i = 0; i < ann->count; i++) {
        const struct miru_annotation *a = &ann->items[i];

        if (a->type == MIRU_ANN_ARROW) {
            emit_arrow(
                r,
                a->x0,
                a->y0,
                a->x1,
                a->y1,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
        } else if (a->type == MIRU_ANN_RECT) {
            emit_line(
                r,
                a->x0,
                a->y0,
                a->x1,
                a->y0,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
            emit_line(
                r,
                a->x1,
                a->y0,
                a->x1,
                a->y1,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
            emit_line(
                r,
                a->x1,
                a->y1,
                a->x0,
                a->y1,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
            emit_line(
                r,
                a->x0,
                a->y1,
                a->x0,
                a->y0,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
        } else if (a->type == MIRU_ANN_LINE) {
            emit_line(
                r,
                a->x0,
                a->y0,
                a->x1,
                a->y1,
                src_left,
                src_top,
                src_w,
                src_h,
                a->r,
                a->g,
                a->b,
                a->a,
                a->thickness,
                viewport_w
            );
        } else if (a->type == MIRU_ANN_ELLIPSE) {
            float cx = (a->x0 + a->x1) * 0.5f;
            float cy = (a->y0 + a->y1) * 0.5f;
            float rx = fabsf(a->x1 - a->x0) * 0.5f;
            float ry = fabsf(a->y1 - a->y0) * 0.5f;
            const int N = 48;
            float px = cx + rx;
            float py = cy;

            for (int i = 1; i <= N; i++) {
                float t = (float)i / (float)N * 6.2831853f;
                float qx = cx + rx * cosf(t);
                float qy = cy + ry * sinf(t);
                emit_line(
                    r, px, py, qx, qy, src_left, src_top, src_w, src_h, a->r, a->g, a->b, a->a, a->thickness, viewport_w
                );
                px = qx;
                py = qy;
            }
        } else if (a->type == MIRU_ANN_TEXT && a->text[0]) {
            float nx, ny;
            annotation_buffer_to_ndc(a->x0, a->y0, src_left, src_top, src_w, src_h, &nx, &ny);
            float text_scale = a->thickness > 0.f ? a->thickness : 1.0f;
            if (text_scale < 0.25f)
                text_scale = 0.25f;
            if (text_scale > 8.0f)
                text_scale = 8.0f;

            const float glyph_buf = 40.0f * text_scale;

            float cell = glyph_buf / 8.0f;
            float px_w = (src_w > 1.f) ? (cell / src_w) * 2.0f : 0.f;
            float px_h = (src_h > 1.f) ? (cell / src_h) * 2.0f : 0.f;
            draw_text_line(r, a->text, nx, ny, px_w, px_h, a->r, a->g, a->b, a->a);
        } else if (a->type == MIRU_ANN_FREEHAND && a->npts >= 2) {
            for (int i = 1; i < a->npts; i++) {
                emit_line(
                    r,
                    a->pts_x[i - 1],
                    a->pts_y[i - 1],
                    a->pts_x[i],
                    a->pts_y[i],
                    src_left,
                    src_top,
                    src_w,
                    src_h,
                    a->r,
                    a->g,
                    a->b,
                    a->a,
                    a->thickness,
                    viewport_w
                );
            }
        }
    }

    if (ann->dragging) {
        float x0 = ann->drag_x0;
        float y0 = ann->drag_y0;
        float x1 = ann->drag_x1;
        float y1 = ann->drag_y1;

        float pr = ann->shape_r, pg = ann->shape_g, pb = ann->shape_b;
        float pt = ann->thickness > 0.f ? ann->thickness : 4.f;

        if (ann->tool == MIRU_ANN_ARROW) {
            emit_arrow(r, x0, y0, x1, y1, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
        } else if (ann->tool == MIRU_ANN_LINE) {
            emit_line(r, x0, y0, x1, y1, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
        } else if (ann->tool == MIRU_ANN_ELLIPSE) {
            float cx = (x0 + x1) * 0.5f;
            float cy = (y0 + y1) * 0.5f;
            float rx = fabsf(x1 - x0) * 0.5f;
            float ry = fabsf(y1 - y0) * 0.5f;
            const int N = 48;
            float px = cx + rx;
            float py = cy;

            for (int i = 1; i <= N; i++) {
                float t = (float)i / (float)N * 6.2831853f;
                float qx = cx + rx * cosf(t);
                float qy = cy + ry * sinf(t);
                emit_line(r, px, py, qx, qy, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
                px = qx;
                py = qy;
            }
        } else if (ann->tool == MIRU_ANN_FREEHAND) {
            for (int i = 1; i < ann->freehand_n; i++)
                emit_line(
                    r,
                    ann->freehand_x[i - 1],
                    ann->freehand_y[i - 1],
                    ann->freehand_x[i],
                    ann->freehand_y[i],
                    src_left,
                    src_top,
                    src_w,
                    src_h,
                    pr,
                    pg,
                    pb,
                    1.f,
                    pt,
                    viewport_w
                );
        } else {
            emit_line(r, x0, y0, x1, y0, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
            emit_line(r, x1, y0, x1, y1, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
            emit_line(r, x1, y1, x0, y1, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
            emit_line(r, x0, y1, x0, y0, src_left, src_top, src_w, src_h, pr, pg, pb, 1.f, pt, viewport_w);
        }
    }

    if (ann->typing) {
        float nx, ny;
        annotation_buffer_to_ndc(ann->text_x, ann->text_y, src_left, src_top, src_w, src_h, &nx, &ny);

        float text_scale = ann->text_size > 0.f ? ann->text_size : 1.0f;
        if (text_scale < 0.25f)
            text_scale = 0.25f;
        if (text_scale > 8.0f)
            text_scale = 8.0f;

        const float glyph_buf = 40.0f * text_scale;

        float cell = glyph_buf / 8.0f;
        float px_w = (src_w > 1.f) ? (cell / src_w) * 2.0f : 0.f;
        float px_h = (src_h > 1.f) ? (cell / src_h) * 2.0f : 0.f;
        const char *preview = ann->text_len > 0 ? ann->text_buf : "_";
        draw_text_line(r, preview, nx, ny, px_w, px_h, ann->text_r, ann->text_g, ann->text_b, 1.f);
    }
}

void gl_renderer_draw_help(struct miru_gl_renderer *r, int viewport_w, int viewport_h)
{
    if (viewport_w <= 0 || viewport_h <= 0)
        return;

    glUseProgram(r->line_program);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    emit_solid_quad(r, -1.f, -1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 0.35f);

    const char *const *lines = help_lines();
    size_t n = help_line_count();

    const float panel_w = 0.72f;
    const float max_panel_h = 0.90f;
    const float margin_x = panel_w * 0.05f;
    float aspect = (float)viewport_w / (float)viewport_h;
    float margin_y = margin_x * aspect;

    float inner_w = panel_w - 2.f * margin_x;
    float px_w = inner_w / (42.0f * 8.0f);
    float px_h = px_w * aspect;
    float line_advance = px_h * 9.5f;

    float content_h = px_h * 8.0f + (float)(n > 0 ? n - 1 : 0) * line_advance;
    float panel_h = content_h + 2.f * margin_y;
    if (panel_h > max_panel_h) {
        float s = max_panel_h / panel_h;
        px_w *= s;
        px_h *= s;
        line_advance *= s;
        margin_y *= s;
        panel_h = max_panel_h;
    }

    float x0 = -panel_w * 0.5f;
    float x1 = panel_w * 0.5f;
    float y0 = -panel_h * 0.5f;
    float y1 = panel_h * 0.5f;

    emit_solid_quad(r, x0, y0, x1, y1, 0.10f, 0.10f, 0.12f, 0.94f);

    float t = 1.5f / (float)viewport_h;
    emit_solid_quad(r, x0, y1 - t, x1, y1, 1.f, 0.55f, 0.1f, 1.f);
    emit_solid_quad(r, x0, y0, x1, y0 + t, 1.f, 0.55f, 0.1f, 1.f);
    emit_solid_quad(r, x0, y0, x0 + t, y1, 1.f, 0.55f, 0.1f, 1.f);
    emit_solid_quad(r, x1 - t, y0, x1, y1, 1.f, 0.55f, 0.1f, 1.f);

    float text_x = x0 + margin_x;
    float text_y = y1 - margin_y - px_h * 8.0f;

    for (size_t i = 0; i < n; i++) {
        if (i == 0) {
            draw_text_line(r, lines[i], text_x, text_y, px_w, px_h, 1.0f, 0.85f, 0.55f, 1.f);
        } else {
            draw_text_line(r, lines[i], text_x, text_y, px_w, px_h, 0.90f, 0.90f, 0.92f, 1.f);
        }
        text_y -= line_advance;
    }
}

void gl_renderer_draw_status_badge(
    struct miru_gl_renderer *r,
    int viewport_w,
    int viewport_h,
    const char *text,
    float cursor_buf_x,
    float cursor_buf_y
)
{
    if (!r || !text || !text[0] || viewport_w <= 0 || viewport_h <= 0)
        return;

    size_t n = strlen(text);
    if (n > 24)
        n = 24;

    glUseProgram(r->line_program);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float aspect = (float)viewport_w / (float)viewport_h;

    float px_h = 14.0f / (float)viewport_h * 2.0f;
    float px_w = px_h / aspect;
    float pad_x = px_w * 4.0f;
    float pad_y = px_h * 3.0f;
    float text_w = (float)n * 8.0f * px_w;
    float text_h = 8.0f * px_h;

    float box_w_ndc = text_w + pad_x * 2.0f;
    float box_h_ndc = text_h + pad_y * 2.0f;

    float box_w_px = (box_w_ndc * 0.5f) * (float)viewport_w;
    float box_h_px = (box_h_ndc * 0.5f) * (float)viewport_h;
    float margin_px = 24.0f;

    bool flip_x = cursor_buf_x < box_w_px + margin_px && cursor_buf_y < box_h_px + margin_px;

    float x0, x1, y0, y1;
    if (flip_x) {
        x1 = 1.0f - pad_x;
        x0 = x1 - box_w_ndc;
    } else {
        x0 = -1.0f + pad_x;
        x1 = x0 + box_w_ndc;
    }

    y1 = 1.0f - pad_y;
    y0 = y1 - box_h_ndc;

    emit_solid_quad(r, x0, y0, x1, y1, 0.08f, 0.08f, 0.10f, 0.82f);

    float text_x = x0 + pad_x;
    float text_y = y1 - pad_y - px_h * 0.5f;
    draw_text_line(r, text, text_x, text_y, px_w, px_h, 1.0f, 0.90f, 0.55f, 1.0f);
}

void gl_renderer_draw_loupe(
    struct miru_gl_renderer *r,
    float src_x0,
    float src_y0,
    float src_x1,
    float src_y1,
    float dst_x0,
    float dst_y0,
    float dst_x1,
    float dst_y1,
    int buf_w,
    int buf_h,
    int y_invert,
    int ellipse_mask,
    int color_filter
)
{
    float bw = (float)buf_w;
    float bh = (float)buf_h;
    if (bw < 1.f || bh < 1.f)
        return;

    float u0 = src_x0 / bw, v0 = src_y0 / bh;
    float u1 = src_x1 / bw, v1 = src_y1 / bh;

    float x0 = (dst_x0 / bw) * 2.f - 1.f;
    float x1 = (dst_x1 / bw) * 2.f - 1.f;
    float y0 = 1.f - (dst_y0 / bh) * 2.f;
    float y1 = 1.f - (dst_y1 / bh) * 2.f;

    float verts[] = {
        x0, y0, 0.f, 0.f, x1, y0, 1.f, 0.f, x0, y1, 0.f, 1.f, x1, y1, 1.f, 1.f,
    };

    glViewport(0, 0, buf_w, buf_h);
    glUseProgram(r->program);
    glBindBuffer(GL_ARRAY_BUFFER, r->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(r->a_position);
    glVertexAttribPointer(r->a_position, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(r->a_texcoord);
    glVertexAttribPointer(r->a_texcoord, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->texture);
    glUniform1i(r->u_texture, 0);
    glUniform2f(r->u_crop_origin, u0, v0);
    glUniform2f(r->u_crop_scale, u1 - u0, v1 - v0);
    glUniform1f(r->u_y_invert, y_invert ? 1.0f : 0.0f);
    glUniform2f(r->u_cursor_px, 0.0f, 0.0f);
    glUniform2f(r->u_resolution, bw, bh);
    glUniform1f(r->u_spotlight_enabled, 0.0f);
    glUniform1f(r->u_spotlight_radius, 0.0f);
    glUniform1f(r->u_spotlight_softness, 0.0f);
    glUniform1f(r->u_spotlight_dim, 0.0f);
    glUniform1f(r->u_filter, (float)color_filter);

    if (r->tex_w > 0 && r->tex_h > 0)
        glUniform2f(r->u_texel_size, 1.0f / (float)r->tex_w, 1.0f / (float)r->tex_h);
    else
        glUniform2f(r->u_texel_size, 1.0f, 1.0f);

    glUniform1f(r->u_upscale, (float)r->upscale_mode);
    glUniform1f(r->u_ellipse_mask, ellipse_mask ? 1.0f : 0.0f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glUniform1f(r->u_ellipse_mask, 0.0f);

    float full[] = {
        -1.0f, -1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
    };

    glBufferData(GL_ARRAY_BUFFER, sizeof(full), full, GL_STATIC_DRAW);
}

void gl_renderer_draw_loupe_outline(
    struct miru_gl_renderer *r,
    float x0,
    float y0,
    float x1,
    float y1,
    int buf_w,
    int buf_h,
    int ellipse
)
{
    float L = 0.f, T = 0.f, W = (float)buf_w, H = (float)buf_h;
    float t = 3.f;

    glUseProgram(r->line_program);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (ellipse) {
        float cx = (x0 + x1) * 0.5f;
        float cy = (y0 + y1) * 0.5f;
        float rx = fabsf(x1 - x0) * 0.5f;
        float ry = fabsf(y1 - y0) * 0.5f;

        const int N = 48;

        float px = cx + rx, py = cy;

        for (int i = 1; i <= N; i++) {
            float a = (float)i / (float)N * 6.2831853f;
            float qx = cx + rx * cosf(a);
            float qy = cy + ry * sinf(a);
            emit_line(r, px, py, qx, qy, L, T, W, H, 1.f, 0.5f, 0.f, 1.f, t, buf_w);
            px = qx;
            py = qy;
        }

        return;
    }

    emit_line(r, x0, y0, x1, y0, L, T, W, H, 1.f, 0.5f, 0.f, 1.f, t, buf_w);
    emit_line(r, x1, y0, x1, y1, L, T, W, H, 1.f, 0.5f, 0.f, 1.f, t, buf_w);
    emit_line(r, x1, y1, x0, y1, L, T, W, H, 1.f, 0.5f, 0.f, 1.f, t, buf_w);
    emit_line(r, x0, y1, x0, y0, L, T, W, H, 1.f, 0.5f, 0.f, 1.f, t, buf_w);
}

void gl_renderer_draw_ripple(
    struct miru_gl_renderer *r,
    float x,
    float y,
    float radius,
    float progress,
    float cr,
    float cg,
    float cb,
    int buf_w,
    int buf_h
)
{
    if (!r || buf_w <= 0 || buf_h <= 0 || radius <= 0.0f || progress < 0.0f || progress >= 1.0f)
        return;

    glUseProgram(r->line_program);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const float W = (float)buf_w;
    const float H = (float)buf_h;
    const int N = 48;

    // two rings, the 2nd one starts a bit later
    for (int ring = 0; ring < 2; ring++) {
        float p = (progress - 0.25f * (float)ring) / 0.75f;
        if (p <= 0.0f || p >= 1.0f)
            continue;

        float ease = 1.0f - (1.0f - p) * (1.0f - p);
        float rr = radius * (0.15f + 0.85f * ease);
        float alpha = (1.0f - p) * (ring == 0 ? 1.0f : 0.6f);
        float thickness = 2.0f + 3.0f * (1.0f - p);

        float px = x + rr;
        float py = y;
        for (int i = 1; i <= N; i++) {
            float a = (float)i / (float)N * 6.2831853f;
            float qx = x + rr * cosf(a);
            float qy = y + rr * sinf(a);
            emit_line(r, px, py, qx, qy, 0.0f, 0.0f, W, H, cr, cg, cb, alpha, thickness, buf_w);
            px = qx;
            py = qy;
        }
    }
}

static void emit_px_rect(
    struct miru_gl_renderer *r,
    int buf_w,
    int buf_h,
    float x0,
    float y0,
    float x1,
    float y1,
    float cr,
    float cg,
    float cb,
    float ca
)
{
    if (x1 <= x0 || y1 <= y0)
        return;

    float nx0 = (x0 / (float)buf_w) * 2.0f - 1.0f;
    float nx1 = (x1 / (float)buf_w) * 2.0f - 1.0f;
    float ny0 = 1.0f - (y0 / (float)buf_h) * 2.0f;
    float ny1 = 1.0f - (y1 / (float)buf_h) * 2.0f;

    emit_solid_quad(r, nx0, ny0, nx1, ny1, cr, cg, cb, ca);
}

static void emit_px_frame(
    struct miru_gl_renderer *r,
    int buf_w,
    int buf_h,
    float x0,
    float y0,
    float x1,
    float y1,
    float t,
    float cr,
    float cg,
    float cb,
    float ca
)
{
    emit_px_rect(r, buf_w, buf_h, x0, y0, x1, y0 + t, cr, cg, cb, ca);
    emit_px_rect(r, buf_w, buf_h, x0, y1 - t, x1, y1, cr, cg, cb, ca);
    emit_px_rect(r, buf_w, buf_h, x0, y0 + t, x0 + t, y1 - t, cr, cg, cb, ca);
    emit_px_rect(r, buf_w, buf_h, x1 - t, y0 + t, x1, y1 - t, cr, cg, cb, ca);
}

void gl_renderer_draw_pip(
    struct miru_gl_renderer *r,
    int buf_w,
    int buf_h,
    float dst_x0,
    float dst_y0,
    float dst_x1,
    float dst_y1,
    float view_left,
    float view_top,
    float view_w,
    float view_h,
    float cursor_x,
    float cursor_y,
    int y_invert,
    int color_filter
)
{
    if (!r || buf_w <= 0 || buf_h <= 0)
        return;

    float pw = dst_x1 - dst_x0;
    float ph = dst_y1 - dst_y0;
    if (pw < 16.0f || ph < 16.0f)
        return;

    gl_renderer_draw_loupe(
        r, 0.0f, 0.0f, (float)buf_w, (float)buf_h, dst_x0, dst_y0, dst_x1, dst_y1, buf_w, buf_h, y_invert, 0, color_filter
    );

    glUseProgram(r->line_program);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float vx0 = dst_x0 + (view_left / (float)buf_w) * pw;
    float vy0 = dst_y0 + (view_top / (float)buf_h) * ph;
    float vx1 = vx0 + (view_w / (float)buf_w) * pw;
    float vy1 = vy0 + (view_h / (float)buf_h) * ph;

    if (vx0 < dst_x0)
        vx0 = dst_x0;
    if (vy0 < dst_y0)
        vy0 = dst_y0;
    if (vx1 > dst_x1)
        vx1 = dst_x1;
    if (vy1 > dst_y1)
        vy1 = dst_y1;

    const float dim = 0.55f;
    emit_px_rect(r, buf_w, buf_h, dst_x0, dst_y0, dst_x1, vy0, 0.0f, 0.0f, 0.0f, dim);
    emit_px_rect(r, buf_w, buf_h, dst_x0, vy1, dst_x1, dst_y1, 0.0f, 0.0f, 0.0f, dim);
    emit_px_rect(r, buf_w, buf_h, dst_x0, vy0, vx0, vy1, 0.0f, 0.0f, 0.0f, dim);
    emit_px_rect(r, buf_w, buf_h, vx1, vy0, dst_x1, vy1, 0.0f, 0.0f, 0.0f, dim);

    emit_px_frame(r, buf_w, buf_h, vx0, vy0, vx1, vy1, 2.0f, 1.0f, 0.5f, 0.0f, 1.0f);

    float cx = dst_x0 + (cursor_x / (float)buf_w) * pw;
    float cy = dst_y0 + (cursor_y / (float)buf_h) * ph;
    if (cx < dst_x0)
        cx = dst_x0;
    if (cy < dst_y0)
        cy = dst_y0;
    if (cx > dst_x1)
        cx = dst_x1;
    if (cy > dst_y1)
        cy = dst_y1;

    emit_px_rect(r, buf_w, buf_h, cx - 4.0f, cy - 4.0f, cx + 4.0f, cy + 4.0f, 0.0f, 0.0f, 0.0f, 0.9f);
    emit_px_rect(r, buf_w, buf_h, cx - 3.0f, cy - 3.0f, cx + 3.0f, cy + 3.0f, 1.0f, 1.0f, 1.0f, 1.0f);

    emit_px_frame(
        r, buf_w, buf_h, dst_x0 - 2.0f, dst_y0 - 2.0f, dst_x1 + 2.0f, dst_y1 + 2.0f, 2.f, 0.08f, 0.08f, 0.10f, 0.95f
    );
}

void gl_renderer_draw_standalone_spotlight(
    struct miru_gl_renderer *r,
    float cursor_px_x,
    float cursor_px_y,
    float viewport_w,
    float viewport_h,
    float radius,
    float softness,
    float dim
)
{
    if (!r->spotlight_program || viewport_w <= 0 || viewport_h <= 0)
        return;

    float verts[] = {
        -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f,
    };

    glViewport(0, 0, viewport_w, viewport_h);
    glUseProgram(r->spotlight_program);
    glEnable(GL_BLEND);

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniform2f(r->spotlight_u_cursor, cursor_px_x, cursor_px_y);
    glUniform2f(r->spotlight_u_resolution, viewport_w, viewport_h);
    glUniform1f(r->spotlight_u_radius, radius);
    glUniform1f(r->spotlight_u_softness, softness);
    glUniform1f(r->spotlight_u_dim, dim);

    glBindBuffer(GL_ARRAY_BUFFER, r->line_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(r->spotlight_a_pos);
    glVertexAttribPointer(r->spotlight_a_pos, 2, GL_FLOAT, GL_FALSE, 0, (void *)0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void gl_renderer_set_upscale(struct miru_gl_renderer *r, int mode)
{
    if (!r)
        return;

    if (mode < 0 || mode > 2)
        mode = 2;

    r->upscale_mode = mode;
    glBindTexture(GL_TEXTURE_2D, r->texture);

    if (mode == 0) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
}
