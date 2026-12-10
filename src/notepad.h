#ifndef MDV_NOTEPAD_H
#define MDV_NOTEPAD_H

#include <SDL3/SDL.h>

/* Windows Notepad as the editor when Neovim is not available.
 *
 * Notepad cannot be drawn inside mdv's window, so it runs as its own window
 * that mdv snaps beside itself (like Windows Snap: the two share mdv's
 * monitor, split the way mdv's own split would be) and keeps glued to mdv's
 * side while mdv moves or is resized. The preview follows the file through
 * mdv's auto-reload, i.e. whenever Notepad saves. Elsewhere these do
 * nothing and notepad_available() is false. */

bool notepad_available(void);

/* Opens `path` in Notepad and snaps it beside mdv (vertical: left/right,
 * else top/bottom; editor_second: Notepad right/bottom). With `only` set
 * Notepad takes mdv's own place on screen instead. Returns false if Notepad
 * could not be started. Notepad's window is found and placed on a
 * background thread once it appears. */
bool notepad_open(SDL_Window *mdv, const char *path, bool vertical, bool editor_second, bool only);

/* Snap again after the split orientation or side changed. */
void notepad_resnap(SDL_Window *mdv, bool vertical, bool editor_second);

/* mdv moved or was resized: move Notepad along so it stays at mdv's side. */
void notepad_follow(SDL_Window *mdv);

/* Stop keeping Notepad beside mdv and give mdv back its earlier size and
 * place. Notepad itself stays open (it may hold unsaved text). */
void notepad_release(SDL_Window *mdv);

/* Notepad is open for mdv and still kept beside it. */
bool notepad_docked(void);

/* The file Notepad was last opened with (NULL when not docked). */
const char *notepad_path(void);

#endif
