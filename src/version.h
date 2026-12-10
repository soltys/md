#ifndef MD_VERSION_H
#define MD_VERSION_H

/* The version is set in CMakeLists.txt: project(md VERSION x.y.z). */
const char *md_version(void);      /* "0.2.0" */
const char *md_version_full(void); /* "0.2.0", or "0.2.0+51.gc9c4d40[.dirty]" between releases */
const char *md_git_commit(void);   /* "c9c4d40", "" when built without git */
int md_build_number(void);         /* commits on HEAD; 4th number of the file version */
int md_git_dirty(void);            /* built with uncommitted changes */

#endif
