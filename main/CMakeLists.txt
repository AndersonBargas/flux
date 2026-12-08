file(GLOB U8G2_SOURCES "vendor/u8g2/*.c")
file(GLOB FONT_SOURCES "fonts/*.c")

idf_component_register(
    SRCS
        "main.c"
        "app.c"
        "book.c"
        "canvas.c"
        "compat.c"
        "dates.c"
        "i18n.c"
        "modals.c"
        "money.c"
        "screens.c"
        "home_clay.c"
        "store.c"
        "ui.c"
        "ui_components.c"
        ${U8G2_SOURCES}
        ${FONT_SOURCES}
    INCLUDE_DIRS
        "."
        "vendor/u8g2"
        "../include"
)

# Native modules are freestanding: no libc imports, no stack protector, and no
# assert calls. Compat.c supplies the few routines the renderer needs.
target_compile_definitions(${COMPONENT_LIB} PRIVATE NDEBUG)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -fno-builtin
    -fno-stack-protector
    -Wno-unused-parameter)
