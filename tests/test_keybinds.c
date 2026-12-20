#include <string.h>
#include <unistd.h>
#include <linux/input-event-codes.h>
#include "acutest.h"
#include "keybinds.h"
#include "test_util.h"

/* keybinds.c calls toml_get_string(); provide the single-header implementation.
 * Must come after keybinds.h, which includes toml.h without it. */
#define TOML_IMPLEMENTATION
#include "toml.h"

static void test_parse_single(void)
{
    struct miru_bind b[MIRU_KB_MAX_ALT];
    TEST_CHECK(keybinds_parse_list("SHIFT+E", b, MIRU_KB_MAX_ALT) == 1);
    TEST_CHECK(b[0].key == KEY_E);
    TEST_CHECK(b[0].mods == MIRU_MOD_SHIFT);
}

static void test_parse_multiple_and_whitespace(void)
{
    struct miru_bind b[MIRU_KB_MAX_ALT];
    TEST_CHECK(keybinds_parse_list("  E ,  CTRL+S ", b, MIRU_KB_MAX_ALT) == 2);
    TEST_CHECK(b[0].key == KEY_E && b[0].mods == 0);
    TEST_CHECK(b[1].key == KEY_S && b[1].mods == MIRU_MOD_CTRL);
}

static void test_parse_case_insensitive_and_aliases(void)
{
    struct miru_bind b[MIRU_KB_MAX_ALT];
    TEST_CHECK(keybinds_parse_list("ctrl+shift+z", b, MIRU_KB_MAX_ALT) == 1);
    TEST_CHECK(b[0].key == KEY_Z);
    TEST_CHECK(b[0].mods == (MIRU_MOD_CTRL | MIRU_MOD_SHIFT));

    TEST_CHECK(keybinds_parse_list("control+escape", b, MIRU_KB_MAX_ALT) == 1);
    TEST_CHECK(b[0].key == KEY_ESC && b[0].mods == MIRU_MOD_CTRL);

    TEST_CHECK(keybinds_parse_list("KPPlus", b, MIRU_KB_MAX_ALT) == 1);
    TEST_CHECK(b[0].key == KEY_KPPLUS);
}

static void test_parse_unbind(void)
{
    struct miru_bind b[MIRU_KB_MAX_ALT];
    TEST_CHECK(keybinds_parse_list("none", b, MIRU_KB_MAX_ALT) == 0);
    TEST_CHECK(keybinds_parse_list("NONE", b, MIRU_KB_MAX_ALT) == 0);
    TEST_CHECK(keybinds_parse_list("", b, MIRU_KB_MAX_ALT) == 0);
    TEST_CHECK(keybinds_parse_list("   ", b, MIRU_KB_MAX_ALT) == 0);
}

static void test_parse_invalid(void)
{
    struct miru_bind b[MIRU_KB_MAX_ALT];
    TEST_CHECK(keybinds_parse_list(NULL, b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("Bogus", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("Alt+A", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("Super+A", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("SHIFT+", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("SHIFT", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("A+B", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("A,,B", b, MIRU_KB_MAX_ALT) == -1);
    TEST_CHECK(keybinds_parse_list("A,B,C,D,E", b, MIRU_KB_MAX_ALT) == -1); /* more than max */

    char longval[300];
    memset(longval, 'A', sizeof(longval) - 1);
    longval[sizeof(longval) - 1] = '\0';
    TEST_CHECK(keybinds_parse_list(longval, b, MIRU_KB_MAX_ALT) == -1);
}

static void test_defaults(void)
{
    struct miru_keybinds kb;
    keybind_defaults(&kb);

    for (int a = 0; a < MIRU_ACT_COUNT; a++) {
        if (!TEST_CHECK(kb.count[a] > 0))
            TEST_MSG("action %d has no default binding", a);
    }

    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_QUIT, KEY_ESC, 0));
    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_HELP, KEY_H, MIRU_MOD_SHIFT));
    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_HELP, KEY_SLASH, MIRU_MOD_SHIFT));
    TEST_CHECK(kb.count[MIRU_ACT_HELP] == 2);
    TEST_CHECK(kb.count[MIRU_ACT_ZOOM_IN] == 3);
    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_REDO, KEY_Z, MIRU_MOD_CTRL | MIRU_MOD_SHIFT));
}

static void test_match_requires_exact_modifiers(void)
{
    struct miru_keybinds kb;
    keybind_defaults(&kb);

    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_UNDO, KEY_Z, MIRU_MOD_CTRL));
    TEST_CHECK(!keybinds_match(&kb, MIRU_ACT_UNDO, KEY_Z, 0));
    TEST_CHECK(!keybinds_match(&kb, MIRU_ACT_UNDO, KEY_Z, MIRU_MOD_CTRL | MIRU_MOD_SHIFT));
    TEST_CHECK(!keybinds_match(&kb, MIRU_ACT_UNDO, KEY_Y, MIRU_MOD_CTRL));
}

static void test_equal(void)
{
    struct miru_keybinds a, b;
    keybind_defaults(&a);
    keybind_defaults(&b);
    TEST_CHECK(keybinds_equal(&a, &b));

    b.binds[MIRU_ACT_EXPORT][0].key = KEY_X;
    TEST_CHECK(!keybinds_equal(&a, &b));

    keybind_defaults(&b);
}

static void test_format(void)
{
    char out[32];
    struct miru_bind b = { KEY_E, MIRU_MOD_SHIFT };
    keybinds_format(&b, out, sizeof(out));
    TEST_CHECK(strcmp(out, "SHIFT+E") == 0);

    b = (struct miru_bind){ KEY_Z, MIRU_MOD_CTRL | MIRU_MOD_SHIFT };
    keybinds_format(&b, out, sizeof(out));
    TEST_CHECK(strcmp(out, "CTRL+SHIFT+Z") == 0);

    b = (struct miru_bind){ KEY_EQUAL, 0 };
    keybinds_format(&b, out, sizeof(out));
    TEST_CHECK(strcmp(out, "=") == 0);

    b = (struct miru_bind){ KEY_KPPLUS, 0 };
    keybinds_format(&b, out, sizeof(out));
    TEST_CHECK(strcmp(out, "KP+") == 0);

    b = (struct miru_bind){ KEY_F13, 0 }; /* not in the name table */
    keybinds_format(&b, out, sizeof(out));
    TEST_CHECK(strcmp(out, "KEY183") == 0);
}

static void test_write_load_roundtrip(void)
{
    char path[64];
    strcpy(path, "/tmp/miru-test-XXXXXX");
    int fd = mkstemp(path);
    if (!TEST_CHECK(fd >= 0))
        return;
    FILE *f = fdopen(fd, "w");
    if (!TEST_CHECK(f != NULL)) {
        close(fd);
        unlink(path);
        return;
    }

    struct miru_keybinds defaults;
    keybind_defaults(&defaults);
    keybinds_write(f, &defaults);
    fclose(f);

    struct toml_table *t = toml_parse_file(path);
    unlink(path);
    if (!TEST_CHECK(t != NULL))
        return;

    struct miru_keybinds loaded;
    memset(&loaded, 0, sizeof(loaded));
    keybinds_load(&loaded, t);
    toml_free(t);

    TEST_CHECK(keybinds_equal(&defaults, &loaded));
}

static void test_load_overrides_and_invalid(void)
{
    char path[64];
    if (!TEST_CHECK(
            write_temp_file(
                "[keybinds]\n"
                "export = \"Alt+X\"\n"
                "clear = \"none\"\n"
                "help = \"SHIFT+T\"\n",
                path
            ) == 0
        ))
        return;

    struct toml_table *t = toml_parse_file(path);
    unlink(path);
    if (!TEST_CHECK(t != NULL))
        return;

    struct miru_keybinds kb;
    keybind_defaults(&kb);
    keybinds_load(&kb, t);
    toml_free(t);

    /* invalid value: default is kept */
    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_EXPORT, KEY_E, MIRU_MOD_SHIFT));
    /* "none": unbound */
    TEST_CHECK(kb.count[MIRU_ACT_ANN_CLEAR] == 0);
    TEST_CHECK(!keybinds_match(&kb, MIRU_ACT_ANN_CLEAR, KEY_C, 0));
    /* valid override replaces both defaults */
    TEST_CHECK(kb.count[MIRU_ACT_HELP] == 1);
    TEST_CHECK(keybinds_match(&kb, MIRU_ACT_HELP, KEY_T, MIRU_MOD_SHIFT));
    TEST_CHECK(!keybinds_match(&kb, MIRU_ACT_HELP, KEY_H, MIRU_MOD_SHIFT));
}

TEST_LIST = {
    { "parse single", test_parse_single },
    { "parse multiple and whitespace", test_parse_multiple_and_whitespace },
    { "parse case-insensitive and aliases", test_parse_case_insensitive_and_aliases },
    { "parse unbind", test_parse_unbind },
    { "parse invalid", test_parse_invalid },
    { "defaults", test_defaults },
    { "match requires exact modifiers", test_match_requires_exact_modifiers },
    { "equal", test_equal },
    { "format", test_format },
    { "write/load roundtrip", test_write_load_roundtrip },
    { "load overrides and invalid values", test_load_overrides_and_invalid },
    { NULL, NULL },
};
