# Only for the dial's chip (ESP-IDF). The Mac builds use the CMakeLists.txt one folder up.
idf_component_register(SRCS canvas.cpp view.cpp dial.cpp weather.cpp arrange.cpp assets.gen.cpp INCLUDE_DIRS .)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -fno-math-errno)
target_compile_definitions(${COMPONENT_LIB} PUBLIC HAVELO_SHARP=${CONFIG_HAVELO_SHARP})
