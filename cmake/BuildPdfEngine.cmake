if(NOT EXISTS ${CMAKE_SOURCE_DIR}/engine/mupdf/Makefile)
    message(FATAL_ERROR
        "MuPDF sources missing in engine/mupdf/.\n"
        "Download them with:\n"
        "    python scripts/fetch_pdfengine.py")
endif()
set(PDFENGINE_PIN_FILE ${CMAKE_SOURCE_DIR}/scripts/fetch_pdfengine.py)
set(PDFENGINE_VERSION_HEADER ${CMAKE_SOURCE_DIR}/engine/mupdf/include/mupdf/fitz/version.h)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${PDFENGINE_PIN_FILE} ${PDFENGINE_VERSION_HEADER})
file(STRINGS ${PDFENGINE_PIN_FILE} _pdfengine_pin_line REGEX "^PDFENGINE_VERSION = ")
file(STRINGS ${PDFENGINE_VERSION_HEADER} _pdfengine_ver_line REGEX "#define FZ_VERSION ")
string(REGEX REPLACE ".*\"([0-9][0-9.]*)\".*" "\\1" PDFENGINE_PINNED_VERSION "${_pdfengine_pin_line}")
string(REGEX REPLACE ".*\"([0-9][0-9.]*)\".*" "\\1" PDFENGINE_SOURCE_VERSION "${_pdfengine_ver_line}")
if(NOT PDFENGINE_PINNED_VERSION MATCHES "^[0-9]" OR NOT PDFENGINE_SOURCE_VERSION MATCHES "^[0-9]")
    message(FATAL_ERROR
        "Cannot read the MuPDF version (pinned: '${PDFENGINE_PINNED_VERSION}', "
        "in the sources: '${PDFENGINE_SOURCE_VERSION}').\n"
        "Check PDFENGINE_VERSION in scripts/fetch_pdfengine.py and FZ_VERSION in "
        "engine/mupdf/include/mupdf/fitz/version.h.")
endif()
if(NOT PDFENGINE_SOURCE_VERSION STREQUAL PDFENGINE_PINNED_VERSION)
    message(FATAL_ERROR
        "MuPDF in engine/mupdf/ is ${PDFENGINE_SOURCE_VERSION}, the project pins "
        "${PDFENGINE_PINNED_VERSION}.\n"
        "Update the sources with:\n"
        "    python scripts/fetch_pdfengine.py --force")
endif()
message(STATUS "MuPDF ${PDFENGINE_SOURCE_VERSION} (version pinned by the project)")
find_program(MAKE_EXECUTABLE NAMES make gmake mingw32-make REQUIRED)
set(PDFENGINE_SRC ${CMAKE_SOURCE_DIR}/engine/mupdf)
if(PDFVIEWER_WITH_JS)
    set(PDFENGINE_MUJS_FLAG "mujs=yes")
    set(PDFENGINE_OUT_SUBDIR "build/release")
else()
    set(PDFENGINE_MUJS_FLAG "mujs=no")
    set(PDFENGINE_OUT_SUBDIR "build/release-nojs")
endif()
set(PDFENGINE_BUILD_DIR ${PDFENGINE_SRC}/${PDFENGINE_OUT_SUBDIR})
set(PDFENGINE_LIB ${PDFENGINE_BUILD_DIR}/libmupdf.a)
set(PDFENGINE_THIRD_LIB ${PDFENGINE_BUILD_DIR}/libmupdf-third.a)
set(PDFENGINE_PKCS7_LIB ${PDFENGINE_BUILD_DIR}/libmupdf-pkcs7.a)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBCRYPTO REQUIRED libcrypto>=1.1.0)
set(PDFENGINE_TOFU_FLAGS "-DTOFU_CJK_EXT")
set(PDFENGINE_OUTPUT_FLAGS "-DFZ_ENABLE_DOCX_OUTPUT=0 -DFZ_ENABLE_ODT_OUTPUT=0")
set(PDFENGINE_QUIET_FLAGS "-w")
set(PDFENGINE_ARCH_FLAGS "")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i[3-6]86)$")
    set(PDFENGINE_ARCH_FLAGS "-msse4.1")
endif()
include(ProcessorCount)
ProcessorCount(NPROC)
if(NPROC EQUAL 0)
    set(NPROC 1)
endif()
add_custom_command(
    OUTPUT ${PDFENGINE_LIB} ${PDFENGINE_THIRD_LIB} ${PDFENGINE_PKCS7_LIB}
    COMMAND ${MAKE_EXECUTABLE} -C ${PDFENGINE_SRC} -j${NPROC}
            build=release
            OUT=${PDFENGINE_OUT_SUBDIR}
            ${PDFENGINE_MUJS_FLAG}
            HAVE_X11=no HAVE_GLUT=no HAVE_CURL=no
            USE_SYSTEM_LIBS=no
            XCFLAGS=${PDFENGINE_TOFU_FLAGS}\ ${PDFENGINE_OUTPUT_FLAGS}\ ${PDFENGINE_ARCH_FLAGS}\ ${PDFENGINE_QUIET_FLAGS}
            libs
    COMMAND ${MAKE_EXECUTABLE} -C ${PDFENGINE_SRC} -j${NPROC}
            build=release
            OUT=${PDFENGINE_OUT_SUBDIR}
            ${PDFENGINE_MUJS_FLAG}
            HAVE_X11=no HAVE_GLUT=no HAVE_CURL=no
            USE_SYSTEM_LIBS=no
            XCFLAGS=${PDFENGINE_TOFU_FLAGS}\ ${PDFENGINE_OUTPUT_FLAGS}\ ${PDFENGINE_ARCH_FLAGS}\ ${PDFENGINE_QUIET_FLAGS}
            ${PDFENGINE_OUT_SUBDIR}/libmupdf-pkcs7.a
    COMMENT "Compiling MuPDF from source (engine/mupdf, ${PDFENGINE_MUJS_FLAG}, may take minutes)"
    VERBATIM
)
add_custom_target(pdfengine_build DEPENDS ${PDFENGINE_LIB} ${PDFENGINE_THIRD_LIB} ${PDFENGINE_PKCS7_LIB})
add_library(pdfengine_core STATIC IMPORTED GLOBAL)
set_target_properties(pdfengine_core PROPERTIES
    IMPORTED_LOCATION ${PDFENGINE_LIB}
    INTERFACE_INCLUDE_DIRECTORIES ${PDFENGINE_SRC}/include)
add_library(pdfengine_third STATIC IMPORTED GLOBAL)
set_target_properties(pdfengine_third PROPERTIES IMPORTED_LOCATION ${PDFENGINE_THIRD_LIB})
add_library(pdfengine_pkcs7 STATIC IMPORTED GLOBAL)
set_target_properties(pdfengine_pkcs7 PROPERTIES IMPORTED_LOCATION ${PDFENGINE_PKCS7_LIB})
add_library(pdfviewer_pdfengine INTERFACE)
target_link_libraries(pdfviewer_pdfengine INTERFACE
    pdfengine_pkcs7 pdfengine_core pdfengine_third ${LIBCRYPTO_LIBRARIES})
target_link_directories(pdfviewer_pdfengine INTERFACE ${LIBCRYPTO_LIBRARY_DIRS})
target_include_directories(pdfviewer_pdfengine INTERFACE ${LIBCRYPTO_INCLUDE_DIRS})
target_include_directories(pdfviewer_pdfengine INTERFACE ${PDFENGINE_SRC}/include)
add_dependencies(pdfviewer_pdfengine pdfengine_build)
target_include_directories(pdfviewer_pdfengine INTERFACE ${PDFENGINE_SRC}/thirdparty/zlib)
