idf_component_register(
    SRCS "main.c"
         "display/display.c"
         "display/canvas.c"
         "display/animation.c"
         "display/template.c"
         "display/element/text.c"
         "display/element/shape.c"
         "display/font/font_8x16.c"
    INCLUDE_DIRS "."
                 "display"
    REQUIRES driver esp_lcd nvs_flash json
)
