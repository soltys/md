# Windows installer: NSIS through CPack, with md's own look.
#
#   cmake --workflow --preset installer      (configure, build Release, package)
#   cpack --preset nsis                      (package an existing Release build)
#
# Result: build/vs2026/md-<version>-setup.exe. Needs NSIS 3 (makensis) on
# PATH or in its default location (winget install NSIS.NSIS).
#
# The installer is per-user (no administrator rights, so it works on managed
# machines): default folder %LOCALAPPDATA%\Programs\md, optional PATH entry,
# Start menu / desktop shortcuts and an "Open with" entry for .md files. The
# UI is cmake/nsis/md_ui.nsh, the script around it cmake/nsis/NSIS.template.in
# (CPack picks the template up from CPACK_MODULE_PATH).
if(NOT WIN32)
    return()
endif()

# MD_VERSION_FULL from the header VersionInfo.cmake wrote at configure time
# ("0.2.0" for a release, "0.2.0+51.gc9c4d40" in between).
set(_md_full "${PROJECT_VERSION}")
file(STRINGS "${CMAKE_CURRENT_BINARY_DIR}/generated/version_info.h" _md_line
     REGEX "^#define MD_VERSION_FULL ")
if(_md_line MATCHES "\"([^\"]+)\"")
    set(_md_full "${CMAKE_MATCH_1}")
endif()

set(CPACK_GENERATOR "NSIS")
set(CPACK_PACKAGE_NAME "md")
set(CPACK_PACKAGE_VENDOR "soltys")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "md - Markdown viewer and editor")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/soltys/md")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "md")
set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "md")
set(CPACK_PACKAGE_FILE_NAME "md-${_md_full}-setup")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
# Only md's own files (component "md"): the fetched pixelart tool has an
# install rule of its own that must not end up in the installer.
set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};md;md;/")
set(CPACK_MONOLITHIC_INSTALL ON)

set(CPACK_NSIS_PACKAGE_NAME "md")
set(CPACK_NSIS_DISPLAY_NAME "md")
set(CPACK_NSIS_UNINSTALL_NAME "Uninstall")
set(CPACK_NSIS_COMPRESSOR "/SOLID lzma")
set(CPACK_NSIS_URL_INFO_ABOUT "https://github.com/soltys/md")
set(CPACK_NSIS_HELP_LINK "https://github.com/soltys/md")
set(CPACK_NSIS_INSTALLED_ICON_NAME "md.exe")

# Read by cmake/nsis/NSIS.template.in (CPack substitutes every CPACK_ variable).
set(CPACK_MD_VERSION_FULL "${_md_full}")
set(CPACK_MD_VERSION_QUAD "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}.0")
set(CPACK_MD_ICON "${MD_APP_ICON_FILE}")
# The plain .ttf files (MD_FONT_* point at the zstd-packed copies for md.exe).
set(CPACK_MD_FONT_REGULAR "${roboto_SOURCE_DIR}/hinted/static/Roboto-Regular.ttf")
set(CPACK_MD_FONT_MEDIUM "${roboto_SOURCE_DIR}/hinted/static/Roboto-Medium.ttf")
set(CPACK_MD_UI_NSH "${CMAKE_CURRENT_LIST_DIR}/nsis/md_ui.nsh")
set(CPACK_MD_SKILL_FILE "${PROJECT_SOURCE_DIR}/skills/mdv/SKILL.md")

# makensis on Windows does not find files by paths that mix / and \:
# give it whole native paths.
foreach(_v ICON FONT_REGULAR FONT_MEDIUM UI_NSH SKILL_FILE)
    file(TO_NATIVE_PATH "${CPACK_MD_${_v}}" _p)
    # CPackConfig.cmake stores the value as written: escape the backslashes.
    string(REPLACE "\\" "\\\\" CPACK_MD_${_v} "${_p}")
endforeach()

list(PREPEND CPACK_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/nsis")
include(CPack)
