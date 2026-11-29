# The PS4 build's own libraries and link, before lib/PS2Recomp, whose raylib needs SDL
# (cmake/ps4.toolchain.cmake sets GHC_PS4).
#
# The picture is the PC's: VulkanFrontend and SceneRenderer, on Mesa's RADV Vulkan driver ported to the
# PS4's GPU (iHaiDeeZ's, in the PS4 SDK as static libraries), presented on VideoOut by ps4-kit's
# window system integration. SDL3 is 3.4.18 with the PS4 patch of the Wind Waker HD PS4 port
# (github.com/Nabiscan58/WWHD-Recomp-PS4-Port, MIT; cmake/ps4/sdl3-3.4.18-ps4.patch): a VideoOut
# "window" with Vulkan through that integration, ScePad joysticks and sceAudioOut sound. ps4-kit's
# runtime (heap on direct memory, the libc's fixes, crash log) comes with its linker wraps.

include(FetchContent)

# --- SDL3, patched for the PS4 --------------------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
# Its virtual joysticks (host/ps4_input.cpp's PS3 guitar) come with HIDAPI, which has no device
# backend here to use.
foreach(GHC_SDL_ON SDL_HIDAPI SDL_VIRTUAL_JOYSTICK)
    set(${GHC_SDL_ON} ON CACHE BOOL "" FORCE)
endforeach()
foreach(GHC_SDL_OFF SDL_DUMMYVIDEO SDL_DUMMYAUDIO SDL_OFFSCREEN SDL_OPENGL SDL_OPENGLES SDL_VULKAN SDL_GPU
        SDL_RENDER SDL_CAMERA SDL_HIDAPI_LIBUSB SDL_HIDAPI_JOYSTICK SDL_DBUS SDL_IBUS SDL_LIBUDEV SDL_ALSA
        SDL_PULSEAUDIO SDL_PIPEWIRE SDL_JACK SDL_SNDIO SDL_OSS SDL_DISKAUDIO SDL_LIBURING SDL_X11 SDL_WAYLAND
        SDL_KMSDRM SDL_TRAY SDL_DIALOG)
    set(${GHC_SDL_OFF} OFF CACHE BOOL "" FORCE)
endforeach()
find_package(Git REQUIRED)
FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz
    PATCH_COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace -p1 "${CMAKE_CURRENT_LIST_DIR}/ps4/sdl3-3.4.18-ps4.patch"
    SYSTEM)
FetchContent_MakeAvailable(SDL3)

# raylib's SDL platform asks for SDL2 and includes "SDL.h"; SDL3's SDL.h, with SDL_ENABLE_OLD_NAMES, is
# what raylib 5.5 builds against there. Its picture is never used: VulkanFrontend draws.
add_library(ghc_sdl_for_raylib INTERFACE)
target_link_libraries(ghc_sdl_for_raylib INTERFACE SDL3::SDL3)
target_include_directories(ghc_sdl_for_raylib SYSTEM INTERFACE "${sdl3_SOURCE_DIR}/include/SDL3")
add_library(SDL2::SDL2 ALIAS ghc_sdl_for_raylib)
set(SDL2_DIR "${CMAKE_CURRENT_LIST_DIR}/ps4" CACHE PATH "Where raylib finds SDL2, SDL3 in its place" FORCE)
set(PLATFORM "SDL" CACHE STRING "" FORCE)
set(OPENGL_VERSION "ES 2.0" CACHE STRING "" FORCE)

# --- ps4-kit ----------------------------------------------------------------------------------------
set(PS4_MESA_BUILD "${GHC_PS4_SDK}/build/mesa" CACHE PATH "" FORCE)
set(PS4_KIT_NETFS OFF CACHE BOOL "" FORCE) # no SMB/NFS shares
include("${GHC_PS4_KIT}/ps4-kit.cmake")

# The thread_locals' segment where its alignment puts it. ps4-kit's link script gathers .tdata and
# .tbss into one .tls section placed wherever the section before it ends: 0x84fe990, not on the
# 64 bytes the segment asks. ld.lld and the PS4's loader then put the thread pointer apart by 0x30,
# so ps4-kit's first allocation read its heap arena from two other thread_locals' -2 and -1 and
# crashed in static init (early.log). Aligned, they agree; apart, .tbss stays NOBITS, zeroed by the
# loader rather than copied.
file(READ "${PS4_LINK_SCRIPT}" GHC_PS4_LINK_TEXT)
string(REGEX REPLACE "\\.tls : {[^}]*}"
    ".tdata : ALIGN(0x40) {\n\t\t*(.tdata .tdata.*);\n\t}\n\n\t.tbss : {\n\t\t*(.tbss .tbss.*);\n\t}"
    GHC_PS4_LINK_TEXT_SPLIT "${GHC_PS4_LINK_TEXT}")
if(GHC_PS4_LINK_TEXT_SPLIT STREQUAL GHC_PS4_LINK_TEXT)
    message(FATAL_ERROR "${PS4_LINK_SCRIPT}: no .tls section to split")
endif()
file(WRITE "${PS4_LINK_SCRIPT}" "${GHC_PS4_LINK_TEXT_SPLIT}")

# Sony's libraries, through OpenOrbis' stubs. Piglet's for raylib's GL calls, which never run.
set(GHC_PS4_LIBS -lScePigletv2VSH -lSceAudioOut -lScePad -lSceUserService -lSceVideoOut -lSceSysmodule
    -lSceSystemService -lSceNet)

# The whole app as ps4-kit's ps4_kit_app makes it, with OpenOrbis' Windows tools: its runtime, its
# app-only wraps, RADV and the VideoOut integration, then eboot.bin with the homebrew identity under
# which RADV gets the 4.5 GiB of direct memory.
function(ghc_ps4_app target vulkan_headers)
    set(PS4_MESA_SRC "${vulkan_headers}") # its include/ is all ps4_kit_link_mesa takes from it
    ps4_kit_link_mesa(${target})
    target_link_libraries(${target} PRIVATE ps4kit_runtime)
    foreach(fn ${PS4_KIT_APP_WRAPS})
        target_link_options(${target} PRIVATE --wrap=${fn})
    endforeach()
    foreach(fn ${PS4_KIT_STDIO_WRAPS})
        target_link_options(${target} PRIVATE --wrap=${fn} --undefined=${fn})
    endforeach()
    foreach(fn openat fstatat unlinkat fchdir fchmodat getcwd realpath utimensat malloc_usable_size)
        target_link_options(${target} PRIVATE --undefined=${fn})
    endforeach()
    target_link_options(${target} PRIVATE --no-dependent-libraries --wrap=system)
    target_link_libraries(${target} PRIVATE ${GHC_PS4_LIBS})

    if(CMAKE_HOST_WIN32)
        set(fself "${OPENORBIS}/bin/windows/create-fself.exe")
    elseif(CMAKE_HOST_APPLE)
        set(fself "${OPENORBIS}/bin/macos/create-fself-macos")
    else()
        set(fself "${OPENORBIS}/bin/linux/create-fself")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E env "OO_PS4_TOOLCHAIN=${OPENORBIS}"
                "${fself}" "-in=$<TARGET_FILE:${target}>" "-out=$<TARGET_FILE_DIR:${target}>/${target}.oelf"
                --eboot "$<TARGET_FILE_DIR:${target}>/eboot.bin" --paid ${PS4_PAID} --authinfo ${PS4_AUTH_INFO}
        COMMAND "${CMAKE_COMMAND}" "-DOELF=$<TARGET_FILE_DIR:${target}>/${target}.oelf"
                -P "${GHC_PS4_KIT}/toolchain/check-oelf.cmake"
        VERBATIM)
endfunction()
