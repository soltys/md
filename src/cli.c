/* Command line: md [options] [file.md ...], --help and --version.
 *
 * md.exe is a GUI-subsystem program, so it has no console of its own. Text
 * goes to stdout when that is redirected (md --help > help.txt, | more),
 * otherwise to the console md was started from, and when there is none
 * (Explorer, a shortcut) into a message box. */
#include "cli.h"
#include "timing.h"
#include "version.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <stdio.h>
#endif

#ifndef MD_VERSION
#define MD_VERSION "0.0.0-dev"
#endif

static const char HELP[] =
"md " MD_VERSION " - a fast Markdown viewer with a Neovim editor\n"
"\n"
"USAGE\n"
"    md [OPTIONS] [FILE...]\n"
"    mdv [OPTIONS] [FILE...]   (the same program, installed under a second name)\n"
"\n"
"    md opens FILE as rendered Markdown. With several files each one gets a\n"
"    tab of its own. Without FILE it shows an empty window: open files with\n"
"    Ctrl+O, Ctrl+Shift+N, or by dropping them on the window.\n"
"\n"
"ARGUMENTS\n"
"    FILE                Markdown file to open (.md, .markdown, .mdown, .mkd,\n"
"                        .mkdn, or any text file). Relative paths are relative to\n"
"                        the current directory; links and images inside the file\n"
"                        are resolved relative to the file itself. Give\n"
"                        several to open them in tabs: the first is shown,\n"
"                        the others are read in the background once it is\n"
"                        on screen. A file given twice gets one tab. * and ?\n"
"                        in the file name are expanded by md (cmd and\n"
"                        PowerShell leave them as they are): docs\\*.md opens\n"
"                        every .md file in docs, in name order.\n"
"\n"
"OPTIONS\n"
"    -e, --edit          Start with the editor (Neovim) open beside the preview\n"
"                        and keyboard focus in the editor. Neovim is launched\n"
"                        while the window is being created, so this costs no\n"
"                        extra time. Without -e md starts as a viewer and only\n"
"                        launches Neovim when the editor is first asked for.\n"
"    --notepad           Edit in Windows Notepad instead of Neovim, even when\n"
"                        Neovim is installed: Ctrl+Shift+S (or -e) opens the\n"
"                        file in Notepad, snapped beside md; the preview\n"
"                        updates whenever Notepad saves. Without this option\n"
"                        Notepad is used only when Neovim cannot be started.\n"
"    -l, --light         Use the light theme, whatever the Windows setting.\n"
"    -d, --dark          Use the dark theme, whatever the Windows setting.\n"
"    --theme=THEME       light, dark or system (or auto; the default: follow\n"
"                        Windows' light / dark app mode, also when it changes\n"
"                        while md runs). '--theme dark' works too. The last\n"
"                        theme option wins.\n"
"    --serif             Show the text in Roboto Serif (Roboto's shapes with\n"
"                        serifs; the default). F7 or the Aa button switches\n"
"                        while md runs.\n"
"    --sans              Show the text in Roboto instead.\n"
"    --font=FONT         sans or serif, the same as --sans / --serif. The last\n"
"                        font option wins.\n"
"    --renderer=NAME     Draw with this SDL renderer: direct3d11 (the default\n"
"                        on Windows), direct3d12, opengl or software. The\n"
"                        MD_RENDERER environment variable sets the same thing\n"
"                        for every start; this option wins over it. Which one\n"
"                        starts fastest depends on the GPU driver: 'software'\n"
"                        loads no GPU driver at all. If NAME fails, md uses the\n"
"                        default. '--renderer opengl' works too.\n"
"    -h, --help, /?      Show this help and exit (/h and /help work too).\n"
"    -V, --version       Show the version of md, SDL, SDL_ttf and SDL_image,\n"
"                        and whether the startup timing log is built in, then\n"
"                        exit.\n"
"    --                  Treat everything after this as a file name, even if it\n"
"                        starts with '-'.\n"
"\n"
"    Options and FILE can come in any order: md -e notes.md, md notes.md -e.\n"
"\n"
"WINDOW LAYOUT\n"
"    md starts as a viewer: only the rendered Markdown. With the editor shown,\n"
"    the window is split between Neovim and the preview.\n"
"\n"
"    Ctrl+Shift+S        Editor beside the preview on / off (off = viewer only)\n"
"    Ctrl+Shift+E        Editor only on / off\n"
"    Ctrl+Shift+O        Split side by side / stacked (top and bottom)\n"
"    Ctrl+Shift+X        Swap which side (or half) the editor is on\n"
"    Ctrl+Shift+Tab      Move keyboard focus between editor and preview\n"
"    Ctrl+Shift+T        Outline on / off: the document's headings in a panel\n"
"                        left of the preview. Click one to jump to it; the\n"
"                        section on screen is marked as you scroll\n"
"    F1                  Show / hide the list of shortcuts in the window\n"
"\n"
"    Shortcuts use Ctrl+Shift so they never clash with AltGr letters (AltGr is\n"
"    Ctrl+Alt on Windows) or with Neovim's own Ctrl mappings. Clicking a pane\n"
"    also gives it focus.\n"
"\n"
"FILES\n"
"    Ctrl+Shift+N        Open files (file dialog, several can be picked), each\n"
"                        in a new tab; works in both panes\n"
"    Ctrl+O              The same, when the preview has focus\n"
"    Drag and drop       Drop files on the window to open them in new tabs\n"
"    Ctrl+Q              Quit (when the preview has focus)\n"
"    F2                  Copy the full path of the open file to the clipboard\n"
"    F5                  Reload the file from disk, keeping the scroll position.\n"
"                        With the editor running Neovim re-reads it, unless the\n"
"                        buffer has unsaved changes (then nothing is reloaded)\n"
"                        md also does this by itself whenever the file changes\n"
"                        on disk (another editor, git, a script), so F5 is\n"
"                        rarely needed\n"
"    Alt+Left / Right    Back / forward after following a link or opening a\n"
"                        file (the mouse's side buttons too); md returns to\n"
"                        where you were scrolled\n"
"    F7                  Switch the text between Roboto and Roboto Serif. The\n"
"                        Aa button in the title bar, left of minimize, does\n"
"                        the same\n"
"    F8                  Switch between the light and dark theme (md then\n"
"                        stops following the Windows setting until restarted)\n"
"    F12                 Save the whole rendered document as a PNG image (asks\n"
"                        where). The image is as wide as the preview pane, at\n"
"                        the display scale, in the current light / dark theme\n"
"\n"
"TABS\n"
"    Every open file has a tab. The tab strip under the title bar appears\n"
"    once a second file is open; with one file md looks as it always did.\n"
"    Each tab keeps its own scroll position and back / forward history, and\n"
"    switching back to a tab is instant. A file already open in a tab is not\n"
"    opened twice: its tab is shown.\n"
"\n"
"    Ctrl+Tab            Next tab (also Ctrl+PgDn)\n"
"    Ctrl+PgUp           Previous tab. Ctrl+Shift+Tab does the same while only\n"
"                        one pane is shown; with the editor beside the preview\n"
"                        it moves the focus between them\n"
"    Ctrl+1 ... Ctrl+8   Tab 1 to 8; Ctrl+9 the last tab (preview focused)\n"
"    Ctrl+Shift+PgUp/Dn  Move the tab left / right; dragging a tab works too\n"
"    Ctrl+W              Close the tab (preview focused); Ctrl+F4 anywhere.\n"
"                        Also the tab's x button or a middle click on it.\n"
"                        Closing the last tab leaves an empty window\n"
"    Ctrl+click          On a link to a Markdown file: open it in a new tab\n"
"                        behind the current one (a middle click too). A plain\n"
"                        click opens it in the same tab\n"
"    +                   The button after the last tab opens files; with one\n"
"                        file open it is in the title bar, left of Aa\n"
"\n"
"    md watches the file of the tab on screen for changes. A tab that was\n"
"    in the background is read again when it is shown, if its file changed\n"
"    meanwhile. The editor is one Neovim for all tabs: each tab is a buffer,\n"
"    switching tabs switches the buffer (unsaved edits stay in it), and\n"
"    switching buffers in Neovim (:bnext, gf) shows that file's tab.\n"
"    Closing a tab drops its buffer unless it has unsaved changes.\n"
"\n"
"    With the editor running, files are opened in Neovim and the preview\n"
"    follows its buffer. Closing the window asks Neovim to quit, so unsaved\n"
"    changes are never lost silently: Neovim refuses and tells you why.\n"
"\n"
"PREVIEW: SCROLLING (Vim-style keys work too)\n"
"    Up / Down, j / k            One line up / down (5j: five lines)\n"
"    PgUp / PgDn                 One page up / down\n"
"    Space / Shift+Space         One page down / up\n"
"    Ctrl+d / Ctrl+u             Half a page down / up\n"
"    Ctrl+b                      One page up (Ctrl+F is find)\n"
"    Home / End, gg / G          Start / end of the document\n"
"    42G or 42gg                 Jump to source line 42\n"
"    Mouse wheel                 Scroll the pane under the mouse\n"
"    Ctrl+wheel, Ctrl+= / Ctrl+- Zoom the preview in / out, 50% to 300%\n"
"    Ctrl+0                      Zoom back to 100%\n"
"    Shift+wheel                 Scroll a wide code block sideways (a\n"
"                                horizontal wheel or touchpad works too;\n"
"                                a thin bar shows where you are)\n"
"\n"
"PREVIEW: SEARCH\n"
"    Ctrl+F or /         Search forward; the first match is shown as you type\n"
"    ?                   Search backward\n"
"    Enter / Esc         Keep the match / cancel and go back\n"
"    n / N, F3 / Shift+F3  Next / previous match (wraps around, with a message)\n"
"\n"
"    Search is case-insensitive unless the text contains a capital letter.\n"
"    The current match is selected, so Ctrl+C copies it.\n"
"\n"
"PREVIEW: SELECTING AND COPYING\n"
"    Mouse drag          Select text (dragging past the edge scrolls)\n"
"    Shift+click         Extend the selection\n"
"    Ctrl+A              Select everything\n"
"    Ctrl+C, Ctrl+Insert Copy as rich text: pasting into Word, Outlook, Teams or\n"
"                        a browser keeps headings, lists, links, tables and code\n"
"                        colours; plain-text programs get the plain text\n"
"    Ctrl+Shift+C        Copy as plain text only\n"
"    Copy button         Hover a code block and click the button in its\n"
"                        top-right corner to copy its code as plain text\n"
"                        (no fences, no language name)\n"
"\n"
"PREVIEW: LINKS\n"
"    Click               Open the link. Web and mailto: links open in the\n"
"                        browser / mail program. Links to Markdown files open in\n"
"                        md (in Neovim when the editor runs). Other local files\n"
"                        open with their usual program. %20-style escapes and\n"
"                        file:// links are understood. #anchors jump to the\n"
"                        heading with that GitHub-style anchor (\"## Hello,\n"
"                        World!\" is #hello-world), in this file or, as in\n"
"                        other.md#setup, in the file the link opens.\n"
"\n"
"EDITOR\n"
"    The editor pane is a real Neovim (nvim --embed). Every key except md's\n"
"    Ctrl+Shift shortcuts and F1, F2, F5, F7, F8 and F12 goes to Neovim, including\n"
"    the mouse.\n"
"\n"
"    - The preview re-renders from the buffer as you type, before you save.\n"
"    - Scrolling is kept in sync both ways: scroll the editor and the preview\n"
"      follows; scroll the preview and the editor follows. At the end of the\n"
"      file both show the end.\n"
"    - Neovim must be on PATH (version 0.12 or newer). If it cannot be\n"
"      started, md stays a viewer and says why.\n"
"    - md runs Neovim with its own configuration, embedded in md.exe and\n"
"      written to %APPDATA%\\md\\init.lua (nvim -u <that file>): hybrid line\n"
"      numbers, soft wrap, 2-space indent, no swap files, Space as leader,\n"
"      English spell checking, y / d / p on the Windows clipboard\n"
"      (win32yank.exe from the Neovim release, else PowerShell) and the\n"
"      catppuccin-mocha colour scheme. Loaded on first use: mini.surround\n"
"      (gsa gsd gsr ...), mini.ai (a/i text objects), mini.pairs, mini.move\n"
"      (Alt+h/j/k/l) and flash.nvim (s, S). Plugins are installed on first\n"
"      run with vim.pack (needs git and a network connection once; without\n"
"      it the default colours are used).\n"
"      Your own init.lua is not loaded, but its folder stays on runtimepath,\n"
"      so its after/ftplugin and spell files still apply.\n"
"\n"
"RENDERING\n"
"    Headings (ATX and setext), paragraphs, hard line breaks, bold, italic,\n"
"    strikethrough, inline code, links (inline, reference, autolinks, e-mail),\n"
"    images (PNG, JPG, GIF, BMP, SVG, QOI, ... loaded in the background; http\n"
"    and https images are downloaded), bulleted / numbered / nested / task lists,\n"
"    nested block quotes, tables with column alignment, horizontal rules, HTML\n"
"    entities, emoji (Noto Color Emoji, including skin tones, flags and ZWJ\n"
"    sequences), and fenced code blocks with syntax highlighting for C, C++,\n"
"    C#, Python, JavaScript, JSON, Bash, Rust, Lua, YAML and PowerShell. HTML\n"
"    blocks are shown as source. The colours follow the Windows light / dark theme; code blocks\n"
"    use Catppuccin colours: Latte when light, Mocha when dark.\n"
"\n"
"    YAML front matter (between --- lines at the top of the file) is shown as\n"
"    a highlighted YAML code block; its http(s) URLs are clickable links.\n"
"    TOML front matter (+++) is hidden.\n"
"\n"
"    Fonts (Roboto, Roboto Serif, Roboto Mono Nerd Font, Noto Color Emoji,\n"
"    Noto Sans Math and Symbols 2 for arrows and symbols) are built into md.exe;\n"
"    nothing has to be installed besides Neovim for the editor.\n"
"\n"
"ENVIRONMENT\n"
"    MD_RENDERER         Default SDL renderer, as for --renderer (which wins).\n"
"    MD_FONT_HINTING     none (default), light or normal: how text glyphs are\n"
"                        fitted to the pixel grid. none is the smoothest (the\n"
"                        fonts' own shapes, most anti-aliasing); light also\n"
"                        snaps heights to pixels (a bit sharper); normal snaps\n"
"                        widths too (crisp, but boxy and unevenly spaced). Code\n"
"                        always uses normal, so columns line up.\n"
"    MD_FONT_AA          subpixel, bgr or grayscale. By default md follows\n"
"                        Windows: ClearType on gives subpixel (coloured)\n"
"                        anti-aliasing in the panel's RGB/BGR order, off gives\n"
"                        grayscale. The software renderer and F12 pictures\n"
"                        are always grayscale.\n"
"\n"
"STARTUP TIMING LOG\n"
"    Debug builds, and Release builds configured with -DMD_TIMING_LOG=ON,\n"
"    time every startup step. After the first full render the report goes to\n"
"    %TEMP%\\md-timing.log, the debugger's output window and the console md\n"
"    was started from (or stderr when redirected: md 2> timing.txt). Other\n"
"    Release builds contain none of this code; md --version says which.\n"
"\n"
"EXIT STATUS\n"
"    0   md was closed normally, or --help / --version was shown\n"
"    1   md could not start (the window could not be created)\n"
"    2   unknown option\n"
"\n"
"EXAMPLES\n"
"    md README.md                View a file\n"
"    md README.md docs\\*.md      View several files, one per tab\n"
"    md -e notes.md              Edit a file with the live preview beside it\n"
"    md -e --notepad notes.md    Edit it in Windows Notepad instead\n"
"    md --dark README.md         View a file in the dark theme\n"
"    mdv docs\\features.md        Same as md\n"
"    md --help | more            Read this help page by page\n"
"    md -- -strange-name.md      Open a file whose name starts with '-'\n"
"\n"
"MORE\n"
"    docs/features.md in the source tree is a tour of everything md renders;\n"
"    open it in md. Source: https://github.com/soltys/md\n";

#define MD_STR2(x) #x
#define MD_STR(x) MD_STR2(x)
#define MD_VER3(a, b, c) MD_STR(a) "." MD_STR(b) "." MD_STR(c)

static const char VERSION[] =
"SDL " MD_VER3(SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION)
", SDL_ttf " MD_VER3(SDL_TTF_MAJOR_VERSION, SDL_TTF_MINOR_VERSION, SDL_TTF_MICRO_VERSION)
", SDL_image " MD_VER3(SDL_IMAGE_MAJOR_VERSION, SDL_IMAGE_MINOR_VERSION, SDL_IMAGE_MICRO_VERSION)
", tree-sitter\n"
#if MD_TIMING
"startup timing log: on\n"
#else
"startup timing log: off\n"
#endif
;

static void print(const char *text, bool error);

/* md 0.2.0+51.gc9c4d40 (build 51, commit c9c4d40), then the libraries. */
static void print_version(void)
{
    char *text = NULL;
    const char *commit = md_git_commit();
    if (*commit)
        SDL_asprintf(&text, "md %s (build %d, commit %s%s)\n%s", md_version_full(),
                     md_build_number(), commit, md_git_dirty() ? ", modified" : "", VERSION);
    else
        SDL_asprintf(&text, "md %s\n%s", md_version_full(), VERSION);
    print(text ? text : VERSION, false);
    SDL_free(text);
}

static void print(const char *text, bool error)
{
#ifdef _WIN32
    /* 1. Redirected to a file or pipe: write the UTF-8 bytes as they are. */
    HANDLE h = GetStdHandle(error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    DWORD type = h && h != INVALID_HANDLE_VALUE ? GetFileType(h) : FILE_TYPE_UNKNOWN;
    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE) {
        DWORD written;
        WriteFile(h, text, (DWORD)SDL_strlen(text), &written, NULL);
        return;
    }
    /* 2. Started from a console (cmd, PowerShell, Windows Terminal). The
     *    shell does not wait for a GUI program, so start on a fresh line. */
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        HANDLE con = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL,
                                 OPEN_EXISTING, 0, NULL);
        if (con != INVALID_HANDLE_VALUE) {
            int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
            WCHAR *wide = SDL_malloc(sizeof(WCHAR) * (size_t)(n + 2));
            if (wide) {
                wide[0] = L'\n';
                MultiByteToWideChar(CP_UTF8, 0, text, -1, wide + 1, n);
                DWORD written;
                WriteConsoleW(con, wide, (DWORD)(n > 0 ? n : 1), &written, NULL);
                SDL_free(wide);
            }
            CloseHandle(con);
            FreeConsole();
            return;
        }
        FreeConsole();
    }
    /* 3. No console at all: a message box. */
    SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION,
                             "md", text, NULL);
#else
    fputs(text, error ? stderr : stdout);
    fflush(error ? stderr : stdout);
#endif
}

/* --------------------------------------------------- file wildcards -- */

/* Windows shells (cmd, PowerShell) pass * and ? on to the program, so md
 * expands them itself: "docs\*.md" opens every match, in name order. Only
 * the last part of a path may have wildcards. */

static bool add_file(CliOptions *out, int *cap, const char *path)
{
    if (out->file_count == *cap) {
        int n = SDL_max(8, *cap * 2);
        const char **files = SDL_realloc(out->files, sizeof(char *) * (size_t)n);
        if (!files) return false;
        out->files = files;
        *cap = n;
    }
    out->files[out->file_count++] = path;
    return true;
}

static bool wild_match(const char *pat, const char *name)
{
    for (; *pat; ++pat, ++name) {
        if (*pat == '*') {
            while (pat[1] == '*') ++pat;
            if (!pat[1]) return true;
            for (; *name; ++name) if (wild_match(pat + 1, name)) return true;
            return false;
        }
        if (!*name) return false;
#ifdef _WIN32
        if (*pat != '?' && SDL_tolower((unsigned char)*pat) != SDL_tolower((unsigned char)*name)) return false;
#else
        if (*pat != '?' && *pat != *name) return false;
#endif
    }
    return !*name;
}

typedef struct Matches {
    const char *dir;      /* as typed, with its separator, "" for none */
    const char *pattern;
    char **names;
    int count, cap;
} Matches;

static SDL_EnumerationResult SDLCALL collect(void *userdata, const char *dirname, const char *fname)
{
    Matches *m = userdata;
    if (fname[0] == '.' && (!fname[1] || (fname[1] == '.' && !fname[2]))) return SDL_ENUM_CONTINUE;
    if (!wild_match(m->pattern, fname)) return SDL_ENUM_CONTINUE;
    char *full = NULL;
    SDL_asprintf(&full, "%s%s", dirname, fname);
    SDL_PathInfo info;
    bool file = full && SDL_GetPathInfo(full, &info) && info.type == SDL_PATHTYPE_FILE;
    SDL_free(full);
    if (!file) return SDL_ENUM_CONTINUE;
    if (m->count == m->cap) {
        int n = SDL_max(16, m->cap * 2);
        char **names = SDL_realloc(m->names, sizeof(char *) * (size_t)n);
        if (!names) return SDL_ENUM_FAILURE;
        m->names = names;
        m->cap = n;
    }
    char *path = NULL;
    SDL_asprintf(&path, "%s%s", m->dir, fname);
    if (path) m->names[m->count++] = path;
    return SDL_ENUM_CONTINUE;
}

static int SDLCALL by_name(const void *a, const void *b)
{
    return SDL_strcasecmp(*(char *const *)a, *(char *const *)b);
}

/* Adds the files matching arg; false when nothing matched (then the
 * argument is taken as a plain name and shows an error in its tab). */
static bool expand_wildcards(CliOptions *out, int *cap, const char *arg)
{
    const char *name = arg;
    for (const char *p = arg; *p; ++p) if (*p == '/' || *p == '\\') name = p + 1;
    if (!SDL_strpbrk(name, "*?")) return false;
    if (SDL_strpbrk(arg, "*?") < name) return false; /* wildcards in a folder name */
    char *dir = SDL_strndup(arg, (size_t)(name - arg));
    if (!dir) return false;
    Matches m = {dir, name, NULL, 0, 0};
    SDL_EnumerateDirectory(dir[0] ? dir : ".", collect, &m);
    if (m.count > 1) SDL_qsort(m.names, (size_t)m.count, sizeof(char *), by_name);
    /* The names stay allocated: they are the files for md's whole run. */
    for (int i = 0; i < m.count; ++i) add_file(out, cap, m.names[i]);
    SDL_free(m.names);
    SDL_free(dir);
    return m.count > 0;
}

static bool is(const char *arg, const char *a, const char *b)
{
    return SDL_strcmp(arg, a) == 0 || (b && SDL_strcmp(arg, b) == 0);
}

int cli_parse(int argc, char **argv, CliOptions *out)
{
    SDL_zerop(out);
    out->serif = true; /* Roboto Serif body text unless --sans */
    bool only_files = false;
    int files_cap = 0;
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (!only_files && a[0] == '-' && a[1] != '\0') {
            const char *theme = NULL, *font = NULL;
            if (is(a, "-e", "--edit")) out->edit = true;
            else if (is(a, "--notepad", NULL)) out->notepad = true;
            else if (is(a, "-l", "--light")) out->theme = CLI_THEME_LIGHT;
            else if (is(a, "-d", "--dark")) out->theme = CLI_THEME_DARK;
            else if (SDL_strncmp(a, "--theme=", 8) == 0) theme = a + 8;
            else if (is(a, "--theme", NULL)) theme = i + 1 < argc ? argv[++i] : "";
            else if (is(a, "--serif", NULL)) out->serif = true;
            else if (is(a, "--sans", "--sans-serif")) out->serif = false;
            else if (SDL_strncmp(a, "--font=", 7) == 0) font = a + 7;
            else if (is(a, "--font", NULL)) font = i + 1 < argc ? argv[++i] : "";
            else if (SDL_strncmp(a, "--renderer=", 11) == 0) out->renderer = a + 11;
            else if (is(a, "--renderer", NULL)) out->renderer = i + 1 < argc ? argv[++i] : "";
            else if (is(a, "-h", "--help")) { print(HELP, false); return 0; }
            else if (is(a, "-V", "--version")) { print_version(); return 0; }
            else if (is(a, "--", NULL)) only_files = true;
            else {
                char *msg = NULL;
                SDL_asprintf(&msg, "md: unknown option '%s'\nTry 'md --help' for the list of options.\n", a);
                print(msg ? msg : "md: unknown option\n", true);
                SDL_free(msg);
                return 2;
            }
            if (font) {
                if (SDL_strcasecmp(font, "serif") == 0) out->serif = true;
                else if (SDL_strcasecmp(font, "sans") == 0 || SDL_strcasecmp(font, "sans-serif") == 0)
                    out->serif = false;
                else {
                    char *msg = NULL;
                    SDL_asprintf(&msg, "md: unknown font '%s' (use sans or serif)\n", font);
                    print(msg ? msg : "md: unknown font\n", true);
                    SDL_free(msg);
                    return 2;
                }
            }
            if (theme) {
                if (SDL_strcasecmp(theme, "light") == 0) out->theme = CLI_THEME_LIGHT;
                else if (SDL_strcasecmp(theme, "dark") == 0) out->theme = CLI_THEME_DARK;
                else if (SDL_strcasecmp(theme, "system") == 0 || SDL_strcasecmp(theme, "auto") == 0)
                    out->theme = CLI_THEME_SYSTEM;
                else {
                    char *msg = NULL;
                    SDL_asprintf(&msg, "md: unknown theme '%s' (use light, dark or system)\n", theme);
                    print(msg ? msg : "md: unknown theme\n", true);
                    SDL_free(msg);
                    return 2;
                }
            }
        } else if (!only_files && (is(a, "/?", "/h") || is(a, "/help", NULL))) {
            print(HELP, false);
            return 0;
        } else {
            /* Only an argument with * or ? costs anything here. */
            if (!expand_wildcards(out, &files_cap, a)) add_file(out, &files_cap, a);
            if (!out->file && out->file_count > 0) out->file = out->files[0];
        }
    }
    return -1;
}
