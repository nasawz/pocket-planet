# Listed by name: an incremental build does not notice new files found by a glob.
file(GLOB XH_LUA_ENGINE "${CMAKE_CURRENT_SOURCE_DIR}/lua/*.c")
set(SOURCES "${SOURCES}" ${XH_LUA_ENGINE}
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_core.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_gfx.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_store.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_planet.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_sound.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/xh_port_ws63.c"
    PARENT_SCOPE)
