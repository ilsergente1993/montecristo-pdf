cmake_minimum_required(VERSION 3.16)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
project(pdfviewer VERSION 0.6.4 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(ENABLE_HARDENING "Enable hardening, string obfuscation, inlining and symbol stripping" OFF)
set(PDFVIEWER_VARIANT "full" CACHE STRING "Build variant: full | safe")
set_property(CACHE PDFVIEWER_VARIANT PROPERTY STRINGS full safe)
if(PDFVIEWER_VARIANT STREQUAL "full")
    set(PDFVIEWER_WITH_3D ON)
    set(PDFVIEWER_WITH_FORMS ON)
    set(PDFVIEWER_WITH_EXTERNAL_LINKS ON)
    set(PDFVIEWER_WITH_ANNOTATIONS ON)
    set(PDFVIEWER_WITH_SESSION ON)
    set(PDFVIEWER_WITH_NETWORK ON)
    set(PDFVIEWER_WITH_ORGANIZE ON)
    set(PDFVIEWER_WITH_CLI_OPTIONS ON)
elseif(PDFVIEWER_VARIANT STREQUAL "safe")
    set(PDFVIEWER_WITH_3D OFF)
    set(PDFVIEWER_WITH_FORMS OFF)
    set(PDFVIEWER_WITH_EXTERNAL_LINKS OFF)
    set(PDFVIEWER_WITH_ANNOTATIONS OFF)
    set(PDFVIEWER_WITH_SESSION OFF)
    set(PDFVIEWER_WITH_NETWORK OFF)
    set(PDFVIEWER_WITH_ORGANIZE OFF)
    set(PDFVIEWER_WITH_CLI_OPTIONS OFF)
else()
    message(FATAL_ERROR
        "PDFVIEWER_VARIANT=\"${PDFVIEWER_VARIANT}\" not recognised.\n"
        "Allowed values: full, safe (the minimal variant was retired in 0.4.0).")
endif()
set(PDFVIEWER_WITH_JS ${PDFVIEWER_WITH_FORMS})
if(PDFVIEWER_VARIANT STREQUAL "full")
    set(PDFVIEWER_APP_ID "org.montecristo.Viewer")
    set(PDFVIEWER_CONFIG_DIR_NAME "montecristo")
else()
    set(PDFVIEWER_APP_ID "org.montecristo.Viewer.${PDFVIEWER_VARIANT}")
    set(PDFVIEWER_CONFIG_DIR_NAME "montecristo-${PDFVIEWER_VARIANT}")
endif()
message(STATUS "Variant: ${PDFVIEWER_VARIANT} "
               "(3D=${PDFVIEWER_WITH_3D} form=${PDFVIEWER_WITH_FORMS} "
               "js=${PDFVIEWER_WITH_JS} external-links=${PDFVIEWER_WITH_EXTERNAL_LINKS} "
               "annotations=${PDFVIEWER_WITH_ANNOTATIONS} "
               "session=${PDFVIEWER_WITH_SESSION} network=${PDFVIEWER_WITH_NETWORK} "
               "organize=${PDFVIEWER_WITH_ORGANIZE} "
               "cli-options=${PDFVIEWER_WITH_CLI_OPTIONS})")
option(PDFVIEWER_EMBED_DEV_LOCALE_FALLBACK "Embed CMAKE_BINARY_DIR/locale as the Italian fallback in builds from build/" ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED gtk4)
include(${CMAKE_SOURCE_DIR}/cmake/BuildPdfEngine.cmake)
pkg_check_modules(EPOXY REQUIRED epoxy)
pkg_check_modules(GTKSOURCEVIEW REQUIRED gtksourceview-5)
find_path(ZXCVBN_INCLUDE_DIR zxcvbn.h)
find_library(ZXCVBN_LIBRARY NAMES zxcvbn)
if(NOT ZXCVBN_INCLUDE_DIR OR NOT ZXCVBN_LIBRARY)
    message(FATAL_ERROR "zxcvbn-c not found: install libzxcvbn-dev (Linux) "
                        "or mingw-w64-ucrt-x86_64-zxcvbn-c (MSYS2 UCRT64)")
endif()
message(STATUS "zxcvbn-c: ${ZXCVBN_LIBRARY}")
include(CheckCSourceCompiles)
set(CMAKE_REQUIRED_INCLUDES ${PDFENGINE_SRC}/include)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
check_c_source_compiles("
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
int probe(void) { return pdf_was_repaired((fz_context *)0, (pdf_document *)0); }
" PDFVIEWER_HAVE_PDF_WAS_REPAIRED)
unset(CMAKE_TRY_COMPILE_TARGET_TYPE)
unset(CMAKE_REQUIRED_INCLUDES)
if(PDFVIEWER_WITH_3D)
set(_pdfviewer_policy_min "${CMAKE_POLICY_VERSION_MINIMUM}")
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
add_subdirectory(ext/u3d)
set(CMAKE_POLICY_VERSION_MINIMUM "${_pdfviewer_policy_min}")
function(pdfviewer_silence_third_party_dir dir)
    get_property(_targets DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_t ${_targets})
        get_target_property(_type ${_t} TYPE)
        if(NOT _type STREQUAL "INTERFACE_LIBRARY" AND NOT _type STREQUAL "UTILITY")
            target_compile_options(${_t} PRIVATE -w)
        endif()
    endforeach()
    get_property(_subdirs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
    foreach(_s ${_subdirs})
        pdfviewer_silence_third_party_dir(${_s})
    endforeach()
endfunction()
pdfviewer_silence_third_party_dir(${CMAKE_CURRENT_SOURCE_DIR}/ext/u3d)
add_executable(u3d_worker_helper tools/u3d_worker_helper.cpp src/render3d/u3d_bridge.cpp
                                 src/render3d/u3d_mesh.cpp
                                 src/render3d/mc3d_from_u3d.cpp
                                 src/render3d/mc3d_scene.cpp
                                 src/render3d/mc3d_isolated.cpp
                                 src/core/platform.cpp)
target_include_directories(u3d_worker_helper PRIVATE ${CMAKE_SOURCE_DIR})
target_sources(u3d_worker_helper PRIVATE src/render3d/helper_guard.cpp)
if(ENABLE_HARDENING)
    target_compile_definitions(u3d_worker_helper PRIVATE HELPER_GUARD_ENFORCE)
endif()
target_link_libraries(u3d_worker_helper PRIVATE u3d_decoder)
find_package(ZLIB REQUIRED)
add_executable(prc_worker_helper tools/prc_worker_helper.cpp
                                 src/render3d/prc_bridge.cpp
                                 src/render3d/prc_mesh.cpp
                                 src/render3d/mc3d_from_prc.cpp
                                 src/render3d/mc3d_scene.cpp
                                 src/render3d/mc3d_isolated.cpp
                                 src/core/platform.cpp)
target_include_directories(prc_worker_helper PRIVATE ${CMAKE_SOURCE_DIR})
target_sources(prc_worker_helper PRIVATE src/render3d/helper_guard.cpp)
if(ENABLE_HARDENING)
    target_compile_definitions(prc_worker_helper PRIVATE HELPER_GUARD_ENFORCE)
endif()
target_link_libraries(prc_worker_helper PRIVATE ZLIB::ZLIB)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(src/render3d/prc_bridge.cpp
        PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
endif()
if(PDFVIEWER_VARIANT STREQUAL "safe")
    set(PDFVIEWER_LOGO_SUFFIX "-safe")
else()
    set(PDFVIEWER_LOGO_SUFFIX "")
endif()
set(ICONS_GRESOURCE_XML ${CMAKE_BINARY_DIR}/icons.gresource.xml)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/icons.gresource.xml)
file(READ ${CMAKE_SOURCE_DIR}/assets/icons.gresource.xml ICONS_GRESOURCE_CONTENT)
string(REPLACE "linux/app-icon.svg" "linux/app-icon${PDFVIEWER_LOGO_SUFFIX}.svg"
       ICONS_GRESOURCE_CONTENT "${ICONS_GRESOURCE_CONTENT}")
file(WRITE ${ICONS_GRESOURCE_XML} "${ICONS_GRESOURCE_CONTENT}")
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
file(GLOB ICON_ASSET_FILES ${CMAKE_SOURCE_DIR}/assets/icons/*.svg)
set(ICON_RESOURCES_C ${CMAKE_BINARY_DIR}/icons_resources.c)
add_custom_command(
    OUTPUT ${ICON_RESOURCES_C}
    COMMAND ${CMAKE_COMMAND}
            -DICONS_DIR=${CMAKE_SOURCE_DIR}/assets/icons
            -P ${CMAKE_SOURCE_DIR}/cmake/CheckIcons.cmake
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --sourcedir=${CMAKE_SOURCE_DIR}/assets
            --generate-source
            --target=${ICON_RESOURCES_C}
            ${ICONS_GRESOURCE_XML}
    DEPENDS ${ICONS_GRESOURCE_XML} ${ICON_ASSET_FILES}
            ${CMAKE_SOURCE_DIR}/assets/linux/app-icon${PDFVIEWER_LOGO_SUFFIX}.svg
            ${CMAKE_SOURCE_DIR}/cmake/CheckIcons.cmake
    COMMENT "Checking and compiling UI icons into a GResource (icons_resources.c)"
)
file(GLOB IMAGES_BACKGROUND_RGB_FILES ${CMAKE_SOURCE_DIR}/assets/images_background/*.rgb)
set(IMAGES_BACKGROUND_RESOURCES_C ${CMAKE_BINARY_DIR}/images_background_resources.c)
add_custom_command(
    OUTPUT ${IMAGES_BACKGROUND_RESOURCES_C}
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --sourcedir=${CMAKE_SOURCE_DIR}/assets
            --generate-source
            --target=${IMAGES_BACKGROUND_RESOURCES_C}
            ${CMAKE_SOURCE_DIR}/assets/images_background.gresource.xml
    DEPENDS ${CMAKE_SOURCE_DIR}/assets/images_background.gresource.xml ${IMAGES_BACKGROUND_RGB_FILES}
    COMMENT "Compiling ASCII gallery backgrounds into a GResource (images_background_resources.c)"
)
set(TRUST_ASSET_FILES ${CMAKE_SOURCE_DIR}/assets/trust/eu-qualified-cas.pem
    ${CMAKE_SOURCE_DIR}/assets/trust/eu-tsa.pem ${CMAKE_SOURCE_DIR}/assets/trust/eu-trust-list.ini)
set(TRUST_RESOURCES_C ${CMAKE_BINARY_DIR}/trust_resources.c)
add_custom_command(
    OUTPUT ${TRUST_RESOURCES_C}
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --sourcedir=${CMAKE_SOURCE_DIR}/assets
            --generate-source
            --target=${TRUST_RESOURCES_C}
            ${CMAKE_SOURCE_DIR}/assets/trust.gresource.xml
    DEPENDS ${CMAKE_SOURCE_DIR}/assets/trust.gresource.xml ${TRUST_ASSET_FILES}
    COMMENT "Compiling the EU trust list into a GResource (trust_resources.c)"
)
add_custom_target(eu_trust_resources DEPENDS ${TRUST_RESOURCES_C})
set(PROJECT_INFO_ROOT ${CMAKE_SOURCE_DIR})
set(PROJECT_INFO_LEGAL_DIR ${CMAKE_BINARY_DIR}/legal)
set(PROJECT_INFO_HEADER ${CMAKE_BINARY_DIR}/generated/project_info.h)
set(PROJECT_INFO_STRICT ${ENABLE_HARDENING})
include(cmake/ProjectInfo.cmake)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/project_info.ini)
set(LEGAL_RESOURCES_C ${CMAKE_BINARY_DIR}/legal_resources.c)
add_custom_command(
    OUTPUT ${LEGAL_RESOURCES_C}
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --sourcedir=${PROJECT_INFO_LEGAL_DIR}
            --generate-source
            --target=${LEGAL_RESOURCES_C}
            ${CMAKE_SOURCE_DIR}/assets/legal.gresource.xml
    DEPENDS ${CMAKE_SOURCE_DIR}/assets/legal.gresource.xml ${PROJECT_INFO_LEGAL_DIR}/3D-MODULES-LICENSE.md
    COMMENT "Compiling the 3D Modules licence into a GResource (legal_resources.c)"
)
find_package(Python3 COMPONENTS Interpreter QUIET)
add_executable(pdfviewer
    ${ICON_RESOURCES_C}
    ${IMAGES_BACKGROUND_RESOURCES_C}
    ${TRUST_RESOURCES_C}
    main.cpp
    src/app/application.cpp
    src/app/app_state.cpp
    src/app/app_persistence.cpp
    src/app/app_bridge.cpp
    src/app/open_failure.cpp
    src/app/document_open.cpp
    src/app/cli_apply.cpp
    src/ui/window_shell.cpp
    src/ui/theme.cpp
    src/ui/win32_integration.cpp
    src/ui/toc_panel.cpp
    src/ui/gtk_helpers.cpp
    src/ui/icon_assets.cpp
    src/ui/menu_widgets.cpp
    src/ui/app_menus.cpp
    src/ui/toolbar.cpp
    src/ui/toolbar_bars.cpp
    src/ui/priority_bar.cpp
    src/ui/tab_slot.cpp
    src/ui/tab_title.cpp
    src/dialogs/settings_dialog.cpp
    src/dialogs/metadata_dialog.cpp
    src/dialogs/exif_dialog.cpp
    src/dialogs/performance_dialog.cpp
    src/dialogs/optimize_dialog.cpp
    src/tools/search_engine.cpp
    src/worker/pdfengine_worker.cpp
    src/worker/worker_links.cpp
    src/worker/worker_annots.cpp
    src/worker/worker_render.cpp
    src/worker/worker_search.cpp
    src/worker/worker_extract.cpp
    src/worker/worker_source.cpp
    src/worker/worker_doc_ops.cpp
    src/worker/pdf_optimize.cpp
    src/worker/sig_verify.cpp
    src/worker/sig_revisions.cpp
    src/worker/sig_validation.cpp
    src/worker/eu_trust_list.cpp
    src/view/canvas_view.cpp
    src/view/canvas_background.cpp
    src/view/undercover_bin.cpp
    src/view/tall_area.cpp
    src/model/tab_layout.cpp
    src/model/tab_search.cpp
    src/model/tab_navigation.cpp
    src/app/tab_lifecycle.cpp
    src/model/tab_selection.cpp
    src/model/tab_hover.cpp
    src/model/link_actions.cpp
    src/model/tab_annotations.cpp
    src/ui/window_actions.cpp
    src/tools/protect_bar.cpp
    src/tools/source_window.cpp
    src/core/app_log.cpp
    src/core/job.cpp
    src/model/tab_contract.cpp
    src/core/types.cpp
    src/core/exif_reader.cpp
    src/app/deliver_result.cpp
    src/app/file_watch.cpp
    src/app/render_watchdog.cpp
    src/core/result.cpp
    src/core/document_format.cpp
    src/core/platform.cpp
    src/core/security.cpp
    src/core/i18n.cpp
    src/core/rich_text.cpp
    src/core/search_match.cpp
    src/core/cli_options.cpp
    src/core/cli_optimize_args.cpp
    src/cli/optimize_cli.cpp
    src/ui/rich_text_view.cpp
)
if(PDFVIEWER_WITH_3D)
    target_sources(pdfviewer PRIVATE
        src/render3d/mc3d_scene.cpp
        src/render3d/mc3d_isolated.cpp
        src/render3d/helper_guard.cpp
        src/app/license_3d.cpp
        ${LEGAL_RESOURCES_C}
        src/render3d/gl3d.cpp
        src/worker/pdf3d_views.cpp
        src/worker/worker_3d.cpp
    )
else()
    target_sources(pdfviewer PRIVATE src/render3d/no3d.cpp)
endif()
if(PDFVIEWER_WITH_FORMS)
    target_sources(pdfviewer PRIVATE
        src/model/tab_forms.cpp
        src/worker/worker_forms_js.cpp)
else()
    target_sources(pdfviewer PRIVATE src/model/no_forms.cpp)
endif()
if(PDFVIEWER_WITH_SESSION)
    target_sources(pdfviewer PRIVATE
        src/app/doc_state.cpp
        src/app/doc_state_tab.cpp)
endif()
if(PDFVIEWER_WITH_ANNOTATIONS)
    target_sources(pdfviewer PRIVATE
        src/tools/annot_bar.cpp
        src/ui/markup_style_bar.cpp
        src/dialogs/watermark_dialog.cpp
        src/dialogs/link_dialog.cpp
        src/model/tab_watermark.cpp
        src/model/watermark_tiles.cpp
    )
else()
    target_sources(pdfviewer PRIVATE src/model/no_watermark.cpp)
endif()
if(PDFVIEWER_WITH_ORGANIZE)
    target_sources(pdfviewer PRIVATE
        src/tools/organize_bar.cpp
        src/view/organize_view.cpp
        src/view/organize_dnd.cpp
        src/model/organize_ops.cpp
    )
endif()
if(PDFVIEWER_WITH_ORGANIZE)
    target_sources(pdfviewer PRIVATE
        src/worker/page_plan_apply.cpp
        src/app/organize_jobs.cpp
    )
endif()
if(PDFVIEWER_WITH_3D)
    add_dependencies(pdfviewer u3d_worker_helper prc_worker_helper)
endif()
find_program(XGETTEXT_EXECUTABLE xgettext)
find_program(MSGMERGE_EXECUTABLE msgmerge)
find_program(MSGFMT_EXECUTABLE msgfmt)
if(XGETTEXT_EXECUTABLE)
    get_target_property(PDFVIEWER_SOURCES pdfviewer SOURCES)
    set(PDFVIEWER_PO_SOURCES "")
    foreach(pdfviewer_src ${PDFVIEWER_SOURCES})
        if(pdfviewer_src MATCHES "\\.(cpp|c)$")
            list(APPEND PDFVIEWER_PO_SOURCES ${pdfviewer_src})
        endif()
    endforeach()
    add_custom_target(pot
        COMMAND ${XGETTEXT_EXECUTABLE}
                --keyword=_ --keyword=N_
                --from-code=UTF-8
                --language=C++
                --package-name=pdfviewer
                --package-version=${PROJECT_VERSION}
                --msgid-bugs-address=
                --add-comments
                -o ${CMAKE_SOURCE_DIR}/po/pdfviewer.pot
                ${PDFVIEWER_PO_SOURCES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Regenerating po/pdfviewer.pot from source strings"
        VERBATIM
    )
endif()
if(MSGMERGE_EXECUTABLE)
    add_custom_target(update-po
        COMMAND ${MSGMERGE_EXECUTABLE} --update --backup=none
                ${CMAKE_SOURCE_DIR}/po/it.po ${CMAKE_SOURCE_DIR}/po/pdfviewer.pot
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Updating po/it.po from po/pdfviewer.pot"
        VERBATIM
    )
    if(TARGET pot)
        add_dependencies(update-po pot)
    endif()
endif()
if(MSGFMT_EXECUTABLE)
    set(PDFVIEWER_LOCALE_DIR ${CMAKE_BINARY_DIR}/locale)
    set(PDFVIEWER_IT_MO ${PDFVIEWER_LOCALE_DIR}/it/LC_MESSAGES/pdfviewer.mo)
    add_custom_command(
        OUTPUT ${PDFVIEWER_IT_MO}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PDFVIEWER_LOCALE_DIR}/it/LC_MESSAGES
        COMMAND ${MSGFMT_EXECUTABLE} -o ${PDFVIEWER_IT_MO} ${CMAKE_SOURCE_DIR}/po/it.po
        DEPENDS ${CMAKE_SOURCE_DIR}/po/it.po
        COMMENT "Compiling po/it.po -> locale/it/LC_MESSAGES/pdfviewer.mo"
        VERBATIM
    )
    add_custom_target(locales ALL DEPENDS ${PDFVIEWER_IT_MO})
    add_dependencies(pdfviewer locales)
    if(PDFVIEWER_EMBED_DEV_LOCALE_FALLBACK)
        target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_BUILD_LOCALE_DIR="${PDFVIEWER_LOCALE_DIR}")
    endif()
endif()
target_include_directories(pdfviewer PRIVATE
    ${GTK4_INCLUDE_DIRS}
    ${EPOXY_INCLUDE_DIRS}
    ${GTKSOURCEVIEW_INCLUDE_DIRS}
    ${ZXCVBN_INCLUDE_DIR}
)
target_link_directories(pdfviewer PRIVATE ${GTK4_LIBRARY_DIRS} ${GTKSOURCEVIEW_LIBRARY_DIRS})
target_link_libraries(pdfviewer PRIVATE
    ${GTK4_LIBRARIES}
    pdfviewer_pdfengine
    ${EPOXY_LIBRARIES}
    ${GTKSOURCEVIEW_LIBRARIES}
    ${ZXCVBN_LIBRARY}
    m
    ${CMAKE_DL_LIBS}
)
if(WIN32)
    enable_language(RC)
    set(PDFVIEWER_ICO_FILE ${CMAKE_SOURCE_DIR}/assets/windows/pdfviewer${PDFVIEWER_LOGO_SUFFIX}.ico)
    configure_file(assets/windows/pdfviewer.rc.in ${CMAKE_BINARY_DIR}/pdfviewer.rc @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${PDFVIEWER_ICO_FILE})
    target_sources(pdfviewer PRIVATE ${CMAKE_BINARY_DIR}/pdfviewer.rc)
    set_source_files_properties(${CMAKE_BINARY_DIR}/pdfviewer.rc PROPERTIES OBJECT_DEPENDS ${PDFVIEWER_ICO_FILE})
    target_link_libraries(pdfviewer PRIVATE dwmapi)
endif()
set_target_properties(pdfviewer PROPERTIES OUTPUT_NAME ${PDFVIEWER_CONFIG_DIR_NAME})
target_compile_options(pdfviewer PRIVATE -Wall -Wextra -O2)
target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_APP_VERSION="${PROJECT_VERSION}")
target_include_directories(pdfviewer PRIVATE ${CMAKE_BINARY_DIR}/generated)
target_compile_definitions(pdfviewer PRIVATE
    PDFVIEWER_VARIANT_NAME="${PDFVIEWER_VARIANT}"
    PDFVIEWER_APP_ID="${PDFVIEWER_APP_ID}"
    PDFVIEWER_CONFIG_DIR_NAME="${PDFVIEWER_CONFIG_DIR_NAME}"
)
if(PDFVIEWER_WITH_3D)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_3D=1)
endif()
if(PDFVIEWER_WITH_FORMS)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_FORMS=1)
endif()
if(PDFVIEWER_WITH_JS)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_JS=1)
endif()
if(PDFVIEWER_WITH_EXTERNAL_LINKS)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_EXTERNAL_LINKS=1)
endif()
if(PDFVIEWER_WITH_SESSION)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_SESSION=1)
endif()
if(PDFVIEWER_WITH_ANNOTATIONS)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_ANNOTATIONS=1)
endif()
if(PDFVIEWER_WITH_NETWORK)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_NETWORK=1)
    pkg_check_modules(LIBSSL REQUIRED libssl>=1.1.0)
    target_sources(pdfviewer PRIVATE
        src/net/update_check.cpp
        src/net/update_https.cpp
        src/net/update_manifest.cpp)
    target_include_directories(pdfviewer PRIVATE ${LIBSSL_INCLUDE_DIRS})
    target_link_directories(pdfviewer PRIVATE ${LIBSSL_LIBRARY_DIRS})
    target_link_libraries(pdfviewer PRIVATE ${LIBSSL_LIBRARIES})
    if(WIN32)
        target_sources(pdfviewer PRIVATE src/net/update_roots_win.cpp)
        target_link_libraries(pdfviewer PRIVATE crypt32)
    endif()
endif()
if(PDFVIEWER_WITH_ORGANIZE)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_ORGANIZE=1)
endif()
if(PDFVIEWER_WITH_CLI_OPTIONS)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_WITH_CLI_OPTIONS=1)
endif()
if(ENABLE_HARDENING)
    target_compile_definitions(pdfviewer PRIVATE ENABLE_HARDENING)
    if(WIN32)
        set_target_properties(pdfviewer PROPERTIES WIN32_EXECUTABLE ON)
        if(TARGET u3d_worker_helper)
            set_target_properties(u3d_worker_helper PROPERTIES WIN32_EXECUTABLE ON)
        endif()
        if(TARGET prc_worker_helper)
            set_target_properties(prc_worker_helper PROPERTIES WIN32_EXECUTABLE ON)
        endif()
    endif()
    if(NOT MSVC)
        target_compile_options(pdfviewer PRIVATE -fno-ident)
        set(_own_executables pdfviewer u3d_worker_helper prc_worker_helper)
        if(WIN32)
            foreach(_t IN LISTS _own_executables)
                if(TARGET ${_t})
                    target_link_options(${_t} PRIVATE -Wl,--gc-sections)
                endif()
            endforeach()
        endif()
        find_program(STRIP_TOOL NAMES strip ${CMAKE_STRIP})
        if(STRIP_TOOL)
            foreach(_t IN LISTS _own_executables)
                if(TARGET ${_t})
                    add_custom_command(TARGET ${_t} POST_BUILD
                        COMMAND ${STRIP_TOOL} --strip-all --remove-section=.comment $<TARGET_FILE:${_t}>
                        COMMENT "Stripping debug symbols from $<TARGET_FILE_NAME:${_t}>"
                    )
                endif()
            endforeach()
        endif()
    endif()
endif()
if(PDFVIEWER_HAVE_PDF_WAS_REPAIRED)
    target_compile_definitions(pdfviewer PRIVATE PDFVIEWER_HAVE_PDF_WAS_REPAIRED)
endif()
add_custom_command(TARGET pdfviewer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "=================================================="
    COMMAND ${CMAKE_COMMAND} -E echo "--- Build completed successfully: target pdfviewer ---"
    COMMAND ${CMAKE_COMMAND} -E echo "=================================================="
    COMMENT "Build completion notice"
)
if(WIN32)
    get_filename_component(PDFVIEWER_MSYS_BIN ${PKG_CONFIG_EXECUTABLE} DIRECTORY)
    get_filename_component(PDFVIEWER_MSYS_ROOT ${PDFVIEWER_MSYS_BIN} DIRECTORY)
    file(GLOB GLIB_SPAWN_HELPERS "${PDFVIEWER_MSYS_BIN}/gspawn-*.exe")
    if(GLIB_SPAWN_HELPERS)
        add_custom_command(TARGET pdfviewer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy ${GLIB_SPAWN_HELPERS} $<TARGET_FILE_DIR:pdfviewer>
            COMMENT "Copying the GLib gspawn helpers to the output directory"
        )
    endif()
    set(PDFVIEWER_DIST_DIR ${CMAKE_BINARY_DIR}/dist)
    set(PDFVIEWER_DIST_EXTRA_DEPS "")
    set(PDFVIEWER_DIST_HELPER "")
    set(PDFVIEWER_DIST_PRC_HELPER "")
    set(PDFVIEWER_DIST_COPY_HELPER ${CMAKE_COMMAND} -E true)
    if(PDFVIEWER_WITH_3D)
        set(PDFVIEWER_DIST_EXTRA_DEPS u3d_worker_helper prc_worker_helper)
        set(PDFVIEWER_DIST_HELPER $<TARGET_FILE:u3d_worker_helper>)
        set(PDFVIEWER_DIST_PRC_HELPER $<TARGET_FILE:prc_worker_helper>)
        set(PDFVIEWER_DIST_COPY_HELPER
            ${CMAKE_COMMAND} -E copy $<TARGET_FILE:u3d_worker_helper> $<TARGET_FILE:prc_worker_helper> ${PDFVIEWER_DIST_DIR})
    endif()
    add_custom_target(dist
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${PDFVIEWER_DIST_DIR}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PDFVIEWER_DIST_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:pdfviewer> ${PDFVIEWER_DIST_DIR}
        COMMAND ${PDFVIEWER_DIST_COPY_HELPER}
        COMMAND ${CMAKE_COMMAND}
                -DDIST_DIR=${PDFVIEWER_DIST_DIR}
                -DEXE=$<TARGET_FILE:pdfviewer>
                -DHELPER=${PDFVIEWER_DIST_HELPER}
                -DPRC_HELPER=${PDFVIEWER_DIST_PRC_HELPER}
                -DMSYS_ROOT=${PDFVIEWER_MSYS_ROOT}
                -DMSYS_BIN=${PDFVIEWER_MSYS_BIN}
                -DAPP_ROOT=${CMAKE_SOURCE_DIR}
                -DLEGAL_DIR=${PROJECT_INFO_LEGAL_DIR}
                -DLIBTIFF_NOJBIG_DLL=${CMAKE_SOURCE_DIR}/build-libtiff-nojbig/libtiff-6.dll
                -P ${CMAKE_SOURCE_DIR}/cmake/WindowsDist.cmake
        DEPENDS pdfviewer ${PDFVIEWER_DIST_EXTRA_DEPS}
        COMMENT "Assembling the portable Windows folder in ${PDFVIEWER_DIST_DIR}"
        VERBATIM
    )
endif()
