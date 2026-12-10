/*
 * Windows Notepad as the editor when Neovim is not available.
 *
 * Notepad is a separate program with its own window, so mdv does what
 * Windows Snap does: mdv and Notepad share mdv's monitor, split like mdv's own
 * split would be, and Notepad is kept glued to mdv's side when mdv moves or
 * is resized. Reparenting Notepad into mdv's window (SetParent) was ruled
 * out: it ties both programs' input together, so a hang in one freezes the
 * other. The preview needs nothing from Notepad: mdv's auto-reload (watch.c)
 * re-reads the file whenever Notepad saves it.
 *
 * Finding Notepad's window: the classic notepad.exe owns the window of the
 * process mdv starts, but Windows 11's Notepad is a packaged app; the
 * notepad.exe mdv starts hands the file to it and may open it as a tab of a
 * Notepad window that is already open. So a background thread looks for a
 * top-level window of class "Notepad" whose title starts with the file's
 * name (titles end in " - Notepad" or a translation of it, and unsaved files
 * start with "*"), preferring windows that were not there before and the
 * process mdv started, and places it once it shows up.
 */
#include "notepad.h"

#ifdef _WIN32
#include <windows.h>

#define FIND_TRIES 60       /* x FIND_STEP_MS: give up after ~6 s */
#define FIND_STEP_MS 100
#define OLD_WINDOW_AFTER 15 /* tries before a window that was already open counts */
#define MAX_SNAPSHOT 64

typedef HRESULT(WINAPI *DwmGetAttr)(HWND, DWORD, PVOID, DWORD);

/* Main thread state. */
static bool docked;
static bool only_mode;
static bool vertical_split, editor_second_side;
static char *docked_path;
static bool have_saved;
static bool saved_maximized;
static RECT saved_rect;

/* Shared with the finder thread. */
static void *found_hwnd; /* HWND, through SDL_[GS]etAtomicPointer */
static SDL_AtomicInt generation; /* a new open or release cancels a search */
static SDL_AtomicInt search_failed;

typedef struct Job {
    int gen;
    DWORD pid;
    WCHAR name[MAX_PATH];
    HWND snapshot[MAX_SNAPSHOT];
    int snapshot_count;
    RECT target; /* visible rect for Notepad */
    bool place;
} Job;

static HWND mdv_hwnd(SDL_Window *w)
{
    return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(w),
                                        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

/* The part of a window that is seen: Windows 10/11 windows have invisible
 * resize borders around it, which GetWindowRect includes. */
static void visible_rect(HWND h, RECT *vis, RECT *win)
{
    static DwmGetAttr get_attr;
    static bool looked;
    if (!looked) {
        looked = true;
        HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (dwm) get_attr = (DwmGetAttr)(void (*)(void))GetProcAddress(dwm, "DwmGetWindowAttribute");
    }
    GetWindowRect(h, win);
    *vis = *win;
    RECT frame;
    if (get_attr && SUCCEEDED(get_attr(h, 9 /* DWMWA_EXTENDED_FRAME_BOUNDS */, &frame, sizeof frame))) {
        *vis = frame;
    }
}

/* Moves a window so that its visible part covers `vis`. */
static void place(HWND h, const RECT *vis)
{
    if (IsIconic(h) || IsZoomed(h)) ShowWindow(h, SW_RESTORE);
    RECT v, w;
    visible_rect(h, &v, &w);
    int x = vis->left - (v.left - w.left);
    int y = vis->top - (v.top - w.top);
    int r = vis->right + (w.right - v.right);
    int b = vis->bottom + (w.bottom - v.bottom);
    SetWindowPos(h, NULL, x, y, r - x, b - y, SWP_NOZORDER | SWP_NOACTIVATE);
}

static RECT work_area(HWND h)
{
    MONITORINFO mi = {.cbSize = sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    return mi.rcWork;
}

/* mdv's and Notepad's places when snapped side by side. */
static void snap_rects(HWND mdv, bool vertical, bool second, RECT *mdv_r, RECT *np_r)
{
    RECT wa = work_area(mdv);
    *mdv_r = wa;
    *np_r = wa;
    RECT *first = second ? mdv_r : np_r, *last = second ? np_r : mdv_r;
    if (vertical) {
        LONG mid = wa.left + (wa.right - wa.left) / 2;
        first->right = mid;
        last->left = mid;
    } else {
        LONG mid = wa.top + (wa.bottom - wa.top) / 2;
        first->bottom = mid;
        last->top = mid;
    }
}

static bool is_notepad(HWND h)
{
    WCHAR cls[16];
    return IsWindowVisible(h) && GetClassNameW(h, cls, SDL_arraysize(cls)) && lstrcmpW(cls, L"Notepad") == 0;
}

static bool title_matches(HWND h, const WCHAR *name)
{
    WCHAR title[MAX_PATH + 64];
    if (!GetWindowTextW(h, title, SDL_arraysize(title))) return false;
    const WCHAR *t = title;
    while (*t == L'*' || *t == L' ') t++; /* unsaved changes */
    int len = lstrlenW(t);
    /* "notes.md - Notepad", or "notes - Notepad" with extensions hidden */
    int full = lstrlenW(name), stem = full;
    for (int i = full - 1; i > 0; i--) {
        if (name[i] == L'.') { stem = i; break; }
    }
    int sizes[2] = {full, stem};
    for (int k = 0; k < 2; k++) {
        int n = sizes[k];
        if (n <= len && CompareStringOrdinal(t, n, name, n, TRUE) == CSTR_EQUAL &&
            (t[n] == 0 || t[n] == L' ')) {
            return true;
        }
    }
    return false;
}

typedef struct Snapshot {
    HWND *list;
    int count;
} Snapshot;

static BOOL CALLBACK snapshot_proc(HWND h, LPARAM lp)
{
    Snapshot *s = (Snapshot *)lp;
    if (s->count < MAX_SNAPSHOT && is_notepad(h)) s->list[s->count++] = h;
    return TRUE;
}

typedef struct Search {
    const Job *job;
    bool allow_old;
    HWND best;
    int best_score;
} Search;

static BOOL CALLBACK search_proc(HWND h, LPARAM lp)
{
    Search *s = (Search *)lp;
    if (!is_notepad(h)) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    bool mine = pid == s->job->pid;
    bool named = title_matches(h, s->job->name);
    bool old = false;
    for (int i = 0; i < s->job->snapshot_count; i++) {
        if (s->job->snapshot[i] == h) old = true;
    }
    int score = 0;
    if (mine) score = 3;                       /* classic Notepad: our process */
    else if (named && !old) score = 2;         /* a new window with the file */
    else if (named && s->allow_old) score = 1; /* a tab in a window already open */
    if (score > s->best_score) {
        s->best = h;
        s->best_score = score;
    }
    return TRUE;
}

static int SDLCALL find_thread(void *data)
{
    Job *job = data;
    HWND found = NULL;
    for (int i = 0; i < FIND_TRIES && !found; i++) {
        Sleep(FIND_STEP_MS);
        if (SDL_GetAtomicInt(&generation) != job->gen) break;
        Search s = {job, i >= OLD_WINDOW_AFTER, NULL, 0};
        EnumWindows(search_proc, (LPARAM)&s);
        found = s.best;
    }
    if (SDL_GetAtomicInt(&generation) == job->gen) {
        if (found) {
            if (job->place) place(found, &job->target);
            SetForegroundWindow(found);
            SDL_SetAtomicPointer(&found_hwnd, found);
        } else {
            SDL_SetAtomicInt(&search_failed, 1);
        }
    }
    SDL_free(job);
    return 0;
}

bool notepad_available(void)
{
    return true;
}

static void restore_mdv(HWND mdv)
{
    if (!have_saved) return;
    have_saved = false;
    if (saved_maximized) ShowWindow(mdv, SW_MAXIMIZE);
    else place(mdv, &saved_rect);
}

bool notepad_open(SDL_Window *mdvw, const char *path, bool vertical, bool editor_second, bool only)
{
    HWND mdv = mdv_hwnd(mdvw);
    if (!mdv || !path) return false;
    int gen = SDL_AddAtomicInt(&generation, 1) + 1;
    SDL_SetAtomicPointer(&found_hwnd, NULL);
    SDL_SetAtomicInt(&search_failed, 0);

    WCHAR wpath[MAX_PATH * 4];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, SDL_arraysize(wpath))) return false;
    WCHAR sys[MAX_PATH];
    UINT n = GetSystemDirectoryW(sys, SDL_arraysize(sys));
    if (!n || n >= SDL_arraysize(sys)) return false;
    WCHAR exe[MAX_PATH + 16];
    lstrcpyW(exe, sys);
    lstrcatW(exe, L"\\notepad.exe");
    static WCHAR cmd[MAX_PATH * 5 + 32];
    lstrcpyW(cmd, L"\"");
    lstrcatW(cmd, exe);
    lstrcatW(cmd, L"\" \"");
    lstrcatW(cmd, wpath);
    lstrcatW(cmd, L"\"");

    Job *job = SDL_calloc(1, sizeof *job);
    if (!job) return false;
    job->gen = gen;
    const WCHAR *base = wpath;
    for (const WCHAR *p = wpath; *p; p++) {
        if (*p == L'\\' || *p == L'/') base = p + 1;
    }
    lstrcpynW(job->name, base, MAX_PATH);
    Snapshot snap = {job->snapshot, 0};
    EnumWindows(snapshot_proc, (LPARAM)&snap);
    job->snapshot_count = snap.count;

    STARTUPINFOW si = {.cb = sizeof si};
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        SDL_free(job);
        return false;
    }
    job->pid = pi.dwProcessId;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    RECT mdv_r, np_r, w;
    if (only) {
        /* Notepad takes mdv's place; mdv stays as it is, behind it. */
        if (IsZoomed(mdv)) np_r = work_area(mdv);
        else visible_rect(mdv, &np_r, &w);
    } else {
        /* Remember where mdv was, to give it back when the editor closes. */
        if (!have_saved) {
            have_saved = true;
            saved_maximized = IsZoomed(mdv) != 0;
            if (saved_maximized) ShowWindow(mdv, SW_RESTORE);
            visible_rect(mdv, &saved_rect, &w);
        }
        snap_rects(mdv, vertical, editor_second, &mdv_r, &np_r);
        place(mdv, &mdv_r);
    }
    job->target = np_r;
    job->place = true;

    docked = true;
    only_mode = only;
    vertical_split = vertical;
    editor_second_side = editor_second;
    SDL_free(docked_path);
    docked_path = SDL_strdup(path);

    SDL_Thread *t = SDL_CreateThread(find_thread, "mdv-notepad", job);
    if (!t) {
        SDL_free(job);
        return true; /* Notepad runs, it just stays where Windows put it */
    }
    SDL_DetachThread(t);
    return true;
}

void notepad_resnap(SDL_Window *mdvw, bool vertical, bool editor_second)
{
    if (!notepad_docked() || only_mode) return;
    HWND mdv = mdv_hwnd(mdvw);
    HWND np = SDL_GetAtomicPointer(&found_hwnd);
    if (!mdv || !np) return;
    vertical_split = vertical;
    editor_second_side = editor_second;
    RECT mdv_r, np_r;
    snap_rects(mdv, vertical, editor_second, &mdv_r, &np_r);
    place(mdv, &mdv_r);
    place(np, &np_r);
}

void notepad_follow(SDL_Window *mdvw)
{
    if (!notepad_docked() || only_mode) return;
    HWND mdv = mdv_hwnd(mdvw);
    HWND np = SDL_GetAtomicPointer(&found_hwnd);
    if (!mdv || !np || IsIconic(mdv) || IsZoomed(mdv)) return;
    RECT m, n, w;
    visible_rect(mdv, &m, &w);
    visible_rect(np, &n, &w);
    RECT r;
    if (vertical_split) {
        LONG width = n.right - n.left;
        r.top = m.top;
        r.bottom = m.bottom;
        r.left = editor_second_side ? m.right : m.left - width;
        r.right = r.left + width;
    } else {
        LONG height = n.bottom - n.top;
        r.left = m.left;
        r.right = m.right;
        r.top = editor_second_side ? m.bottom : m.top - height;
        r.bottom = r.top + height;
    }
    if (!EqualRect(&r, &n)) place(np, &r);
}

void notepad_release(SDL_Window *mdvw)
{
    SDL_AddAtomicInt(&generation, 1);
    SDL_SetAtomicPointer(&found_hwnd, NULL);
    docked = false;
    SDL_free(docked_path);
    docked_path = NULL;
    HWND mdv = mdv_hwnd(mdvw);
    if (mdv) restore_mdv(mdv);
}

bool notepad_docked(void)
{
    if (!docked) return false;
    HWND np = SDL_GetAtomicPointer(&found_hwnd);
    /* Notepad was closed, or its window never showed up. mdv keeps the size
     * it has now; the user may have arranged it since. */
    if ((np && !IsWindow(np)) || SDL_GetAtomicInt(&search_failed)) {
        docked = false;
        have_saved = false;
        SDL_SetAtomicPointer(&found_hwnd, NULL);
        SDL_free(docked_path);
        docked_path = NULL;
        return false;
    }
    return true;
}

const char *notepad_path(void)
{
    return notepad_docked() ? docked_path : NULL;
}

#else /* not Windows: no Notepad */

bool notepad_available(void) { return false; }
bool notepad_open(SDL_Window *mdv, const char *path, bool vertical, bool editor_second, bool only)
{
    (void)mdv; (void)path; (void)vertical; (void)editor_second; (void)only;
    return false;
}
void notepad_resnap(SDL_Window *mdv, bool vertical, bool editor_second)
{
    (void)mdv; (void)vertical; (void)editor_second;
}
void notepad_follow(SDL_Window *mdv) { (void)mdv; }
void notepad_release(SDL_Window *mdv) { (void)mdv; }
bool notepad_docked(void) { return false; }
const char *notepad_path(void) { return NULL; }

#endif
