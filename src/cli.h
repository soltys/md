#ifndef MDV_CLI_H
#define MDV_CLI_H

#include <stdbool.h>

enum { CLI_THEME_SYSTEM, CLI_THEME_LIGHT, CLI_THEME_DARK };

typedef struct CliOptions {
    const char *file;   /* first Markdown file to open (the active tab), or NULL */
    const char **files; /* every file on the command line, one tab each */
    int file_count;
    bool edit;          /* -e / --edit: open with the editor */
    bool notepad;       /* --notepad: edit in Windows Notepad, never Neovim */
    int theme;          /* CLI_THEME_*: --light / --dark / --theme */
    const char *renderer; /* --renderer=NAME, or NULL for the default */
    bool serif;         /* Roboto Serif body text (default); false: --sans */
} CliOptions;

/* Parses the command line. Returns -1 to go on and start mdv, or an exit
 * code when mdv should stop right away (--help, --version, a bad option);
 * the text has already been printed then. */
int cli_parse(int argc, char **argv, CliOptions *out);

#endif
