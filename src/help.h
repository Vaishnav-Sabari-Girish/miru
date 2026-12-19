/*
 * help.h - Minimal header-only argument parser + help generator
 *
 * Usage:
 *   In exactly one .c file:
 *       #define HELP_IMPLEMENTATION
 *       #include "help.h"
 *
 *   In every other file:
 *       #include "help.h"
 */

#ifndef HELP_H
#define HELP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#define VERSION "0.2.0"

#ifndef HELP_INDENT
#define HELP_INDENT 4 /* spaces before every entry and text line */
#endif
#ifndef HELP_COL_WIDTH
#define HELP_COL_WIDTH 28 /* width of the "-h, --help" column */
#endif

/* Add a simple boolean flag (e.g. --verbose / -v) */
void help_add_flag(const char *heading, const char *long_name, const char *short_name, const char *description);

/* Add an option that takes a value (e.g. --file / -f <path>) */
void help_add_option(const char *heading, const char *long_name, const char *short_name, const char *description);

/* Add a subcommand */
void help_add_command(const char *heading, const char *name, const char *description);

/* Add a free text block */
/* Use '\n' for newlines */
void help_add_text(const char *heading, const char *text);

/* Parse command line. Returns 0 on success, non-zero on error. */
int help_parse(int argc, char **argv);

/* Returns true if the flag/option was present on the command line */
bool help_was_called(const char *name); /* accepts "--help" or "-h" */

/* Get the value of an option. Returns NULL if not present. */
const char *help_get_value(const char *name);

/* Print a nice help message */
void help_print(const char *program_name, const char *description);

/* Free all internal memory (optional – process exit cleans up anyway) */
void help_free_all(void);

#ifdef __cplusplus
}
#endif
#endif /* HELP_H */

/* ============================================================
 * IMPLEMENTATION
 * ============================================================ */
#ifdef HELP_IMPLEMENTATION

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

typedef enum {
    HELP_KIND_FLAG, /* boolean flag */
    HELP_KIND_OPTION, /* takes a value */
    HELP_KIND_COMMAND, /* Positional subcommand */
    HELP_KIND_TEXT, /* takes text */
} help_kind;

typedef struct {
    char *heading; /* The text before the flag which separates the options */
    char *long_name; /* "--help" (including the dashes) */
    char *short_name; /* "-h"     (including the dash)  */
    char *description;
    help_kind kind;
    bool called;
    char *value; /* only used for HELP_KIND_OPTION */
} help_entry;

static help_entry *g_entries = NULL;
static size_t g_count = 0;
static size_t g_capacity = 0;

static char *help_strdup(const char *s)
{
    if (!s)
        return NULL;
    size_t len = strlen(s) + 1;
    char *p = (char *)malloc(len);
    if (p)
        memcpy(p, s, len);
    return p;
}

static void help_grow(void)
{
    size_t new_cap = g_capacity ? g_capacity * 2 : 8;
    help_entry *new_entries = (help_entry *)realloc(g_entries, new_cap * sizeof(help_entry));
    if (!new_entries) {
        fprintf(stderr, "help: out of memory\n");
        exit(1);
    }
    g_entries = new_entries;
    g_capacity = new_cap;
}

static void
help_add(const char *heading, const char *long_name, const char *short_name, const char *description, help_kind kind)
{
    if (g_count >= g_capacity)
        help_grow();

    help_entry *e = &g_entries[g_count++];
    e->heading = help_strdup(heading);
    e->long_name = help_strdup(long_name);
    e->short_name = help_strdup(short_name);
    e->description = help_strdup(description);
    e->kind = kind;
    e->called = false;
    e->value = NULL;
}

void help_add_flag(const char *heading, const char *long_name, const char *short_name, const char *description)
{
    help_add(heading, long_name, short_name, description, HELP_KIND_FLAG);
}

void help_add_option(const char *heading, const char *long_name, const char *short_name, const char *description)
{
    help_add(heading, long_name, short_name, description, HELP_KIND_OPTION);
}

void help_add_command(const char *heading, const char *name, const char *description)
{
    help_add(heading, name, NULL, description, HELP_KIND_COMMAND);
}

void help_add_text(const char *heading, const char *text)
{
    help_add(heading, NULL, NULL, text, HELP_KIND_TEXT);
}

static help_entry *help_find(const char *name)
{
    for (size_t i = 0; i < g_count; i++) {
        help_entry *e = &g_entries[i];
        if ((e->long_name && strcmp(e->long_name, name) == 0) || (e->short_name && strcmp(e->short_name, name) == 0))
            return e;
    }
    return NULL;
}

bool help_was_called(const char *name)
{
    help_entry *e = help_find(name);
    return e ? e->called : false;
}

const char *help_get_value(const char *name)
{
    help_entry *e = help_find(name);
    return (e && e->kind == HELP_KIND_OPTION) ? e->value : NULL;
}

static bool help_same_heading(const char *a, const char *b)
{
    return strcmp(a ? a : "", b ? b : "") == 0;
}

static void help_print_entry(const help_entry *e)
{
    if (e->kind == HELP_KIND_TEXT || (!e->long_name && !e->short_name)) {
        const char *p = e->description ? e->description : "";
        while (*p) {
            const char *nl = strchr(p, '\n');
            int len = nl ? (int)(nl - p) : (int)strlen(p);
            printf("%*s%.*s\n", HELP_INDENT, "", len, p);
            p += len;
            if (*p == '\n')
                p++;
        }
        return;
    }

    const char *a = e->long_name;
    const char *b = e->short_name;

    if (a && b && b[1] != '-') {
        const char *t = a;
        a = b;
        b = t;
    }

    char left[96];
    if (a && b)
        snprintf(left, sizeof left, "%s, %s", a, b);
    else
        snprintf(left, sizeof left, "%s", a ? a : (b ? b : ""));

    if (e->kind == HELP_KIND_OPTION)
        strncat(left, " <value>", sizeof left - strlen(left) - 1);

    printf("%*s%-*s%s\n", HELP_INDENT, "", HELP_COL_WIDTH, left, e->description ? e->description : "");
}

void help_print(const char *program_name, const char *description)
{
    printf("Usage: %s [OPTIONS]\n", program_name ? program_name : "program");

    if (description && description[0])
        printf("\n%s\n", description);

    /* One block per unique heading, in order of first appearance */
    for (size_t i = 0; i < g_count; i++) {
        bool seen = false;
        for (size_t j = 0; j < i; j++) {
            if (help_same_heading(g_entries[j].heading, g_entries[i].heading)) {
                seen = true;
                break;
            }
        }
        if (seen)
            continue;

        printf("\n%s:\n", g_entries[i].heading ? g_entries[i].heading : "Options");
        for (size_t j = i; j < g_count; j++) {
            if (help_same_heading(g_entries[j].heading, g_entries[i].heading))
                help_print_entry(&g_entries[j]);
        }
    }
    printf("\n");
}

int help_parse(int argc, char **argv)
{
    /* Always support -h / --help */
    bool has_help = help_find("--help") || help_find("-h");
    if (!has_help)
        help_add_flag("Options", "--help", "-h", "Show this help message");

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (arg[0] != '-') {
            help_entry *c = help_find(arg);
            if (c && c->kind == HELP_KIND_COMMAND)
                c->called = true;
            continue;
        }

        /* Handle --option=value */
        if (arg[1] == '-') {
            const char *eq = strchr(arg, '=');
            char name_buf[128];
            const char *value = NULL;

            if (eq) {
                size_t len = (size_t)(eq - arg);
                if (len >= sizeof name_buf)
                    len = sizeof name_buf - 1;
                memcpy(name_buf, arg, len);
                name_buf[len] = '\0';
                arg = name_buf;
                value = eq + 1;
            }

            help_entry *e = help_find(arg);
            if (!e) {
                fprintf(stderr, "Unknown option: %s\n\n", argv[i]);
                help_print(argv[0], NULL);
                return 1;
            }

            e->called = true;

            if (e->kind == HELP_KIND_OPTION) {
                if (value) {
                    e->value = help_strdup(value);
                } else {
                    if (i + 1 >= argc) {
                        fprintf(stderr, "Option %s requires a value\n\n", arg);
                        help_print(argv[0], NULL);
                        return 1;
                    }
                    e->value = help_strdup(argv[++i]);
                }
            }
            continue;
        }

        /* ---- short option(s) (-a / -laH / -fvalue / -f value) ---- */
        /* arg[0] == '-', arg[1] != '-' */

        /* single dash alone is not an option */
        if (arg[1] == '\0')
            continue;

        for (const char *p = arg + 1; *p; ++p) {
            char short_name[3] = { '-', *p, '\0' };

            help_entry *e = help_find(short_name);
            if (!e) {
                fprintf(stderr, "Unknown option: -%c\n\n", *p);
                help_print(argv[0], NULL);
                return 1;
            }

            e->called = true;

            if (e->kind == HELP_KIND_OPTION) {
                /* value may be the rest of this cluster or the next argv */
                if (p[1] != '\0') {
                    /* -fVALUE */
                    e->value = help_strdup(p + 1);
                    break; /* rest of cluster consumed as value */
                } else {
                    /* -f VALUE  (or -laf VALUE) */
                    if (i + 1 >= argc) {
                        fprintf(stderr, "Option -%c requires a value\n\n", *p);
                        help_print(argv[0], NULL);
                        return 1;
                    }
                    e->value = help_strdup(argv[++i]);
                    break; /* finished this argv token */
                }
            }
            /* FLAG: just keep going through the cluster */
        }
    }

    /* If --help was requested, print and exit successfully */
    if (help_was_called("--help") || help_was_called("-h")) {
        help_print(argv[0], NULL);
        exit(0);
    }

    return 0;
}

void help_free_all(void)
{
    for (size_t i = 0; i < g_count; i++) {
        free(g_entries[i].heading);
        free(g_entries[i].long_name);
        free(g_entries[i].short_name);
        free(g_entries[i].description);
        free(g_entries[i].value);
    }
    free(g_entries);
    g_entries = NULL;
    g_count = g_capacity = 0;
}

#endif /* HELP_IMPLEMENTATION */
