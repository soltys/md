#ifndef MD_NOTEPAD_H
#define MD_NOTEPAD_H

#include <SDL3/SDL.h>

/* Windows Notepad as the editor when Neovim is not available.
 *
 * Notepad cannot be drawn inside md's window, so it runs as its own window
 * that md snaps beside itself (like Windows Snap: the two share md's
 * monitor, split the way md's own split would be) and keeps glued to md's
 * side while md moves or is resized. The preview follows the file through
 * md's auto-reload, i.e. whenever Notepad saves. Elsewhere these do
 * nothing and notepad_available() is false. */

bool notepad_available(void);

/* Opens `path` in Notepad and snaps it beside md (vertical: left/right,
 * else top/bottom; editor_second: Notepad right/bottom). With `only` set
 * Notepad takes md's own place on screen instead. Returns false if Notepad
 * could not be started. Notepad's window is found and placed on a
 * background thread once it appears. */
bool notepad_open(SDL_Window *md, const char *path, bool vertical, bool editor_second, bool only);

/* Snap again after the split orientation or side changed. */
void notepad_resnap(SDL_Window *md, bool vertical, bool editor_second);

/* md moved or was resized: move Notepad along so it stays at md's side. */
void notepad_follow(SDL_Window *md);

/* Stop keeping Notepad beside md and give md back its earlier size and
 * place. Notepad itself stays open (it may hold unsaved text). */
void notepad_release(SDL_Window *md);

/* Notepad is open for md and still kept beside it. */
bool notepad_docked(void);

/* The file Notepad was last opened with (NULL when not docked). */
const char *notepad_path(void);

#endif
