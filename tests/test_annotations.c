#include <math.h>
#include <string.h>
#include "acutest.h"
#include "annotations.h"

static struct miru_annotation_state st;

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-4f)

static void fresh(void) {
    annotation_state_init(&st);
}

static void test_init(void) {
    fresh();
    TEST_CHECK(st.count == 0);
    TEST_CHECK(st.redo_count == 0);
    TEST_CHECK(st.tool == MIRU_ANN_ARROW);
    TEST_CHECK(!st.mode);
    TEST_CHECK(!st.dragging);
    TEST_CHECK(NEAR(st.thickness, 4.0f));
    TEST_CHECK(NEAR(st.text_size, 1.0f));
}


static void test_add_stores_fields(void)
{
    fresh();
    TEST_CHECK(annotation_add(&st, MIRU_ANN_RECT, 1.f, 2.f, 3.f, 4.f));
    TEST_CHECK(st.count == 1);
    TEST_CHECK(st.items[0].type == MIRU_ANN_RECT);
    TEST_CHECK(NEAR(st.items[0].x0, 1.f));
    TEST_CHECK(NEAR(st.items[0].y0, 2.f));
    TEST_CHECK(NEAR(st.items[0].x1, 3.f));
    TEST_CHECK(NEAR(st.items[0].y1, 4.f));
    TEST_CHECK(NEAR(st.items[0].r, st.shape_r));
    TEST_CHECK(NEAR(st.items[0].thickness, st.thickness));
}

static void test_add_limit(void)
{
    fresh();
    for (int i = 0; i < MIRU_MAX_ANNOTATIONS; i++) {
        if (!TEST_CHECK(annotation_add(&st, MIRU_ANN_LINE, 0.f, 0.f, 1.f, 1.f)))
            return;
    }
    TEST_CHECK(st.count == MIRU_MAX_ANNOTATIONS);
    TEST_CHECK(!annotation_add(&st, MIRU_ANN_LINE, 0.f, 0.f, 1.f, 1.f));
    TEST_CHECK(st.count == MIRU_MAX_ANNOTATIONS);
}

static void test_undo_redo(void)
{
    fresh();
    TEST_CHECK(!annotation_undo(&st));
    TEST_CHECK(!annotation_redo(&st));

    annotation_add(&st, MIRU_ANN_ARROW, 0.f, 0.f, 1.f, 1.f);
    annotation_add(&st, MIRU_ANN_RECT, 2.f, 2.f, 3.f, 3.f);

    TEST_CHECK(annotation_undo(&st));
    TEST_CHECK(st.count == 1);
    TEST_CHECK(st.redo_count == 1);

    TEST_CHECK(annotation_redo(&st));
    TEST_CHECK(st.count == 2);
    TEST_CHECK(st.redo_count == 0);
    TEST_CHECK(st.items[1].type == MIRU_ANN_RECT);
}

static void test_new_annotation_clears_redo(void)
{
    fresh();
    annotation_add(&st, MIRU_ANN_ARROW, 0.f, 0.f, 1.f, 1.f);
    annotation_undo(&st);
    TEST_CHECK(st.redo_count == 1);

    annotation_add(&st, MIRU_ANN_LINE, 0.f, 0.f, 1.f, 1.f);
    TEST_CHECK(st.redo_count == 0);
    TEST_CHECK(!annotation_redo(&st));
}

static void test_clear(void)
{
    fresh();
    annotation_add(&st, MIRU_ANN_ARROW, 0.f, 0.f, 1.f, 1.f);
    annotation_undo(&st);
    st.typing = true;
    st.dragging = true;
    st.text_len = 3;

    annotation_clear(&st);
    TEST_CHECK(st.count == 0);
    TEST_CHECK(st.redo_count == 0);
    TEST_CHECK(!st.typing);
    TEST_CHECK(!st.dragging);
    TEST_CHECK(st.text_len == 0);
}

static void test_add_text(void)
{
    fresh();
    TEST_CHECK(!annotation_add_text(&st, 1.f, 2.f, NULL));
    TEST_CHECK(!annotation_add_text(&st, 1.f, 2.f, ""));
    TEST_CHECK(st.count == 0);

    TEST_CHECK(annotation_add_text(&st, 1.f, 2.f, "hello"));
    TEST_CHECK(st.count == 1);
    TEST_CHECK(st.items[0].type == MIRU_ANN_TEXT);
    TEST_CHECK(strcmp(st.items[0].text, "hello") == 0);
    TEST_CHECK(NEAR(st.items[0].r, st.text_r));
    TEST_CHECK(NEAR(st.items[0].thickness, st.text_size));
}

static void test_add_freehand(void)
{
    static float xs[MIRU_ANN_FREEHAND_MAX + 88];
    static float ys[MIRU_ANN_FREEHAND_MAX + 88];
    int total = (int)(sizeof(xs) / sizeof(xs[0]));
    for (int i = 0; i < total; i++) {
        xs[i] = (float)i;
        ys[i] = (float)(i * 2);
    }

    fresh();
    TEST_CHECK(!annotation_add_freehand(&st, NULL, ys, 3));
    TEST_CHECK(!annotation_add_freehand(&st, xs, NULL, 3));
    TEST_CHECK(!annotation_add_freehand(&st, xs, ys, 1));
    TEST_CHECK(st.count == 0);

    TEST_CHECK(annotation_add_freehand(&st, xs, ys, 3));
    TEST_CHECK(st.items[0].type == MIRU_ANN_FREEHAND);
    TEST_CHECK(st.items[0].npts == 3);
    TEST_CHECK(NEAR(st.items[0].x0, 0.f));
    TEST_CHECK(NEAR(st.items[0].x1, 2.f));
    TEST_CHECK(NEAR(st.items[0].y1, 4.f));

    /* more points than fit are truncated */
    TEST_CHECK(annotation_add_freehand(&st, xs, ys, total));
    TEST_CHECK(st.items[1].npts == MIRU_ANN_FREEHAND_MAX);
}

static void test_set_style(void)
{
    fresh();
    annotation_state_set_style(&st, 3, 6.0f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 2.0f);
    TEST_CHECK(st.tool == MIRU_ANN_LINE);
    TEST_CHECK(NEAR(st.thickness, 6.0f));
    TEST_CHECK(NEAR(st.shape_g, 0.2f));
    TEST_CHECK(NEAR(st.text_b, 0.6f));
    TEST_CHECK(NEAR(st.text_size, 2.0f));

    /* invalid values fall back to sane ones */
    fresh();
    annotation_state_set_style(&st, 99, 0.0f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 0.1f);
    TEST_CHECK(st.tool == MIRU_ANN_ARROW);
    TEST_CHECK(NEAR(st.thickness, 4.0f));
    TEST_CHECK(NEAR(st.text_size, 1.0f));

    annotation_state_set_style(NULL, 1, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f); /* must not crash */
}

static void test_screen_to_buffer(void)
{
    float bx, by;
    annotation_screen_to_buffer(50.f, 50.f, 100.f, 100.f, 10.f, 20.f, 50.f, 50.f, &bx, &by);
    TEST_CHECK(NEAR(bx, 35.f));
    TEST_CHECK(NEAR(by, 45.f));

    annotation_screen_to_buffer(0.f, 0.f, 100.f, 100.f, 10.f, 20.f, 50.f, 50.f, &bx, &by);
    TEST_CHECK(NEAR(bx, 10.f));
    TEST_CHECK(NEAR(by, 20.f));

    /* degenerate buffer size must not divide by zero */
    annotation_screen_to_buffer(5.f, 5.f, 0.f, 0.f, 10.f, 20.f, 50.f, 50.f, &bx, &by);
    TEST_CHECK(NEAR(bx, 10.f));
    TEST_CHECK(NEAR(by, 20.f));
}

static void test_buffer_to_ndc(void)
{
    float nx, ny;
    annotation_buffer_to_ndc(10.f, 20.f, 10.f, 20.f, 50.f, 50.f, &nx, &ny); /* top-left */
    TEST_CHECK(NEAR(nx, -1.f));
    TEST_CHECK(NEAR(ny, 1.f));

    annotation_buffer_to_ndc(60.f, 70.f, 10.f, 20.f, 50.f, 50.f, &nx, &ny); /* bottom-right */
    TEST_CHECK(NEAR(nx, 1.f));
    TEST_CHECK(NEAR(ny, -1.f));

    annotation_buffer_to_ndc(35.f, 45.f, 10.f, 20.f, 50.f, 50.f, &nx, &ny); /* center */
    TEST_CHECK(NEAR(nx, 0.f));
    TEST_CHECK(NEAR(ny, 0.f));
}

static void test_keycode_to_char(void)
{
    TEST_CHECK(annotation_keycode_to_char(16, false) == 'q');
    TEST_CHECK(annotation_keycode_to_char(16, true) == 'Q');
    TEST_CHECK(annotation_keycode_to_char(30, false) == 'a');
    TEST_CHECK(annotation_keycode_to_char(44, true) == 'Z');
    TEST_CHECK(annotation_keycode_to_char(2, false) == '1');
    TEST_CHECK(annotation_keycode_to_char(2, true) == '!');
    TEST_CHECK(annotation_keycode_to_char(11, false) == '0');
    TEST_CHECK(annotation_keycode_to_char(57, false) == ' ');
    TEST_CHECK(annotation_keycode_to_char(12, false) == '-');
    TEST_CHECK(annotation_keycode_to_char(12, true) == '_');
    TEST_CHECK(annotation_keycode_to_char(53, true) == '?');
    TEST_CHECK(annotation_keycode_to_char(82, false) == '0'); /* numpad 0 */
    TEST_CHECK(annotation_keycode_to_char(98, false) == '/'); /* numpad / */
    TEST_CHECK(annotation_keycode_to_char(999, false) == 0);
    TEST_CHECK(annotation_keycode_to_char(1, false) == 0); /* Esc */
}

TEST_LIST = {
    { "init", test_init },
    { "add stores fields", test_add_stores_fields },
    { "add limit", test_add_limit },
    { "undo/redo", test_undo_redo },
    { "new annotation clears redo", test_new_annotation_clears_redo },
    { "clear", test_clear },
    { "add text", test_add_text },
    { "add freehand", test_add_freehand },
    { "set style", test_set_style },
    { "screen to buffer", test_screen_to_buffer },
    { "buffer to ndc", test_buffer_to_ndc },
    { "keycode to char", test_keycode_to_char },
    { NULL, NULL },
};
