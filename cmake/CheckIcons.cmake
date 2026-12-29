file(GLOB icon_files ${ICONS_DIR}/*.svg)
set(bad_icons "")
foreach(icon ${icon_files})
    file(READ ${icon} content)
    if(content MATCHES "fill=\"none\"" AND content MATCHES "stroke=\"[^\"]+\"")
        get_filename_component(name ${icon} NAME)
        list(APPEND bad_icons ${name})
    endif()
endforeach()
if(bad_icons)
    list(LENGTH bad_icons n)
    string(REPLACE ";" "\n    " bad_list "${bad_icons}")
    message(FATAL_ERROR
        "${n} icons are drawn with STROKES and would be invisible with GTK 4.20+:\n"
        "    ${bad_list}\n\n"
        "Convert them to fills (paths with fill, no stroke).")
endif()
