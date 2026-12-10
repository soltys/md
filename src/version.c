/* Version strings. The number comes from project(md VERSION ...) in
 * CMakeLists.txt (MD_VERSION); version_info.h adds the git build number and
 * commit and is regenerated on every build by cmake/VersionInfo.cmake. Only
 * this file includes it, so a new commit recompiles nothing else. */
#include "version.h"
#include "version_info.h"

#ifndef MD_VERSION
#define MD_VERSION "0.0.0"
#endif

const char *md_version(void) { return MD_VERSION; }
const char *md_version_full(void) { return MD_VERSION_FULL; }
const char *md_git_commit(void) { return MD_GIT_COMMIT; }
int md_build_number(void) { return MD_BUILD_NUMBER; }
int md_git_dirty(void) { return MD_GIT_DIRTY; }
