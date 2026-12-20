#include <math.h>
#include <string.h>
#include <unistd.h>
#include "acutest.h"
#include "test_util.h"

#define TOML_IMPLEMENTATION
#include "toml.h"

static const char sample[] = "top = \"x\"\n"
                             "# a comment line\n"
                             "[zoom]\n"
                             "factor = 2.5\n"
                             "max = 10 # trailing comment\n"
                             "name = \"has # hash\"\n"
                             "lit = 'single # q'\n"
                             "esc = \"a\\\"b\"\n"
                             "on = true\n"
                             "off = false\n"
                             "maybe = yes\n"
                             "bad_int = 3abc\n"
                             "nan_val = nan\n"
                             "big = 99999999999999999999\n"
                             "spaced_int = 42   \n"
                             "no_equals_here\n"
                             "\n"
                             "[ spaced ] # header comment\n"
                             "k = 1\n"
                             "[broken\n"
                             "after = 7\n";

static struct toml_table *load_sample(char *path)
{
    if (write_temp_file(sample, path) != 0)
        return NULL;
    struct toml_table *t = toml_parse_file(path);
    unlink(path);
    return t;
}

static void test_missing_file(void)
{
    TEST_CHECK(toml_parse_file("/nonexistent/miru/config.toml") == NULL);
    toml_free(NULL); /* must not crash */
}

static void test_null_table_returns_defaults(void)
{
    TEST_CHECK(toml_get_int(NULL, "a", "b", 5) == 5);
    TEST_CHECK(fabs(toml_get_double(NULL, "a", "b", 1.5) - 1.5) < 1e-9);
    TEST_CHECK(toml_get_bool(NULL, "a", "b", true));
    TEST_CHECK(strcmp(toml_get_string(NULL, "a", "b", "def"), "def") == 0);
}

static void test_strings(void)
{
    char path[64];
    struct toml_table *t = load_sample(path);
    if (!TEST_CHECK(t != NULL))
        return;

    TEST_CHECK(strcmp(toml_get_string(t, "", "top", "?"), "x") == 0);
    TEST_CHECK(strcmp(toml_get_string(t, "zoom", "name", "?"), "has # hash") == 0);
    TEST_CHECK(strcmp(toml_get_string(t, "zoom", "lit", "?"), "single # q") == 0);
    TEST_CHECK(strcmp(toml_get_string(t, "zoom", "esc", "?"), "a\"b") == 0);
    TEST_CHECK(strcmp(toml_get_string(t, "zoom", "missing", "def"), "def") == 0);
    TEST_CHECK(strcmp(toml_get_string(t, "nosuch", "name", "def"), "def") == 0);

    toml_free(t);
}

static void test_numbers(void)
{
    char path[64];
    struct toml_table *t = load_sample(path);
    if (!TEST_CHECK(t != NULL))
        return;

    TEST_CHECK(fabs(toml_get_double(t, "zoom", "factor", 0.0) - 2.5) < 1e-9);
    TEST_CHECK(toml_get_int(t, "zoom", "max", -1) == 10);
    TEST_CHECK(toml_get_int(t, "zoom", "spaced_int", -1) == 42);
    TEST_CHECK(toml_get_int(t, "zoom", "bad_int", -1) == -1); /* trailing garbage */
    TEST_CHECK(toml_get_int(t, "zoom", "big", -1) == -1); /* overflow */
    TEST_CHECK(fabs(toml_get_double(t, "zoom", "nan_val", 3.0) - 3.0) < 1e-9); /* non-finite */
    TEST_CHECK(toml_get_int(t, "zoom", "missing", 9) == 9);

    toml_free(t);
}

static void test_bools(void)
{
    char path[64];
    struct toml_table *t = load_sample(path);
    if (!TEST_CHECK(t != NULL))
        return;

    TEST_CHECK(toml_get_bool(t, "zoom", "on", false) == true);
    TEST_CHECK(toml_get_bool(t, "zoom", "off", true) == false);
    TEST_CHECK(toml_get_bool(t, "zoom", "maybe", true) == true); /* not a bool: default */
    TEST_CHECK(toml_get_bool(t, "zoom", "maybe", false) == false);
    TEST_CHECK(toml_get_bool(t, "zoom", "missing", true) == true);

    toml_free(t);
}

static void test_sections(void)
{
    char path[64];
    struct toml_table *t = load_sample(path);
    if (!TEST_CHECK(t != NULL))
        return;

    /* header whitespace and trailing comment are handled */
    TEST_CHECK(toml_get_int(t, "spaced", "k", -1) == 1);
    /* a header without a closing bracket resets to the root section */
    TEST_CHECK(toml_get_int(t, "", "after", -1) == 7);
    TEST_CHECK(toml_get_int(t, "spaced", "after", -1) == -1);
    /* a line without '=' is ignored */
    TEST_CHECK(strcmp(toml_get_string(t, "zoom", "no_equals_here", "def"), "def") == 0);

    toml_free(t);
}

TEST_LIST = {
    { "missing file", test_missing_file },
    { "null table returns defaults", test_null_table_returns_defaults },
    { "strings", test_strings },
    { "numbers", test_numbers },
    { "bools", test_bools },
    { "sections", test_sections },
    { NULL, NULL },
};
