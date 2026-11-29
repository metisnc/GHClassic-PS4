# The PS4 build's own libraries, before lib/PS2Recomp, whose raylib needs SDL
# (cmake/ps4.toolchain.cmake sets GHC_PS4).
#
# SDL3 with its dummy video and audio drivers for now: the game runs without
# a picture or sound while the PS4's own (Piglet's OpenGL ES, sceAudioOut,
# scePad) are written. raylib, which the runtime takes its pad and window calls
# from, is built on that SDL3 for OpenGL ES 2, the PS4's Piglet.

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
# Its virtual joysticks (host/ps4_input.cpp's controllers) come with HIDAPI,
# which has no device backend here to use.
foreach(GHC_SDL_ON SDL_DUMMYVIDEO SDL_DUMMYAUDIO SDL_HIDAPI SDL_VIRTUAL_JOYSTICK)
    set(${GHC_SDL_ON} ON CACHE BOOL "" FORCE)
endforeach()
foreach(GHC_SDL_OFF SDL_OFFSCREEN SDL_OPENGL SDL_OPENGLES SDL_VULKAN SDL_GPU SDL_RENDER SDL_CAMERA
        SDL_HIDAPI_LIBUSB SDL_HIDAPI_JOYSTICK SDL_DBUS SDL_IBUS SDL_LIBUDEV SDL_ALSA SDL_PULSEAUDIO SDL_PIPEWIRE SDL_JACK SDL_SNDIO SDL_OSS
        SDL_DISKAUDIO SDL_LIBURING SDL_X11 SDL_WAYLAND SDL_KMSDRM)
    set(${GHC_SDL_OFF} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.18
    GIT_SHALLOW TRUE
    SYSTEM)
FetchContent_MakeAvailable(SDL3)

# raylib's SDL platform asks for SDL2 and includes "SDL.h"; SDL3's SDL.h, with
# SDL_ENABLE_OLD_NAMES, is what raylib 5.5 builds against there.
add_library(ghc_sdl_for_raylib INTERFACE)
target_link_libraries(ghc_sdl_for_raylib INTERFACE SDL3::SDL3)
target_include_directories(ghc_sdl_for_raylib SYSTEM INTERFACE "${sdl3_SOURCE_DIR}/include/SDL3")
add_library(SDL2::SDL2 ALIAS ghc_sdl_for_raylib)
set(SDL2_DIR "${CMAKE_CURRENT_LIST_DIR}/ps4" CACHE PATH "Where raylib finds SDL2, SDL3 in its place" FORCE)
set(PLATFORM "SDL" CACHE STRING "" FORCE)
set(OPENGL_VERSION "ES 2.0" CACHE STRING "" FORCE)

# OpenOrbis' libc++.a was built against Linux's errno numbers, libkernel and
# the C headers here use FreeBSD's: a condition_variable's timed wait that
# timed out (60) read as an error (not 110) and threw. Its pthread_cond_timedwait
# is pointed at host/ps4_support.cpp's, which numbers the timeout its way; the
# rest of the build keeps libkernel's own.
set(GHC_PS4_LIBCXX "${CMAKE_BINARY_DIR}/ps4/libc++.a")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/ps4")
execute_process(
    COMMAND "${GHC_PS4_OBJCOPY}" --redefine-sym pthread_cond_timedwait=ghc_ps4_libcxx_cond_timedwait
            "${OO_PS4_TOOLCHAIN}/lib/libc++.a" "${GHC_PS4_LIBCXX}"
    RESULT_VARIABLE GHC_PS4_LIBCXX_RESULT
    ERROR_VARIABLE GHC_PS4_LIBCXX_ERROR)
if(NOT GHC_PS4_LIBCXX_RESULT EQUAL 0)
    message(FATAL_ERROR "patching libc++.a: ${GHC_PS4_LIBCXX_ERROR}")
endif()

# Sony's libraries, through OpenOrbis' stubs, after the patched libc++.
set(GHC_PS4_LIBS
    "${GHC_PS4_LIBCXX}"
    -lScePigletv2VSH -lSceAudioOut -lScePad -lSceUserService -lSceVideoOut -lSceSysmodule -lSceSystemService -lkernel -lc)

# The eboot: create-fself makes the ELF one the PS4 loads.
function(ghc_ps4_eboot target)
    if(CMAKE_HOST_WIN32)
        set(GHC_FSELF "${OO_PS4_TOOLCHAIN}/bin/windows/create-fself.exe")
    elseif(CMAKE_HOST_APPLE)
        set(GHC_FSELF "${OO_PS4_TOOLCHAIN}/bin/macos/create-fself-macos")
    else()
        set(GHC_FSELF "${OO_PS4_TOOLCHAIN}/bin/linux/create-fself")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E env "OO_PS4_TOOLCHAIN=${OO_PS4_TOOLCHAIN}"
                "${GHC_FSELF}" "-in=$<TARGET_FILE:${target}>" "-out=$<TARGET_FILE_DIR:${target}>/${target}.oelf"
                --eboot "$<TARGET_FILE_DIR:${target}>/eboot.bin" --paid 0x3800000000000011
        VERBATIM)
endfunction()
