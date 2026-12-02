# Portabler Kern: keine IDF-Abhängigkeiten (siehe docs/code-style.md).
file(GLOB CORE_SRCS "${CMAKE_CURRENT_LIST_DIR}/src/*.c")
idf_component_register(SRCS ${CORE_SRCS} INCLUDE_DIRS "include")
