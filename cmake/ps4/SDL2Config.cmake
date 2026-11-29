# raylib's find_package(SDL2) on the PS4: cmake/ps4.cmake has made SDL2::SDL2,
# SDL3 under SDL2's name.
if(NOT TARGET SDL2::SDL2)
    message(FATAL_ERROR "SDL2::SDL2 comes from cmake/ps4.cmake, which must run first")
endif()
set(SDL2_FOUND TRUE)
