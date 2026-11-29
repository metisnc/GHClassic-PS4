# A jailbroken PS4's homebrew, the way iHaiDeeZ's ps4-kit (github.com/iHaiDeeZ/ps4-kit, MIT) builds its
# ports: OpenOrbis' C library and CRT, libc++ 21 and the libc overlay (FreeBSD's values for the musl
# headers' clocks, mmap flags, signals and pthread types) from a prebuilt PS4 SDK
# (github.com/iHaiDeeZ/SMW, release sdk-1), any clang with ld.lld for the PS4's Jaguar, and ld.lld
# called directly as PacBrew's ps4.cmake does, which cmake/ps4.cmake's ps4-kit.cmake then gives its
# own crt1 and link script.
#
#   cmake -S . -B build/ps4 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/ps4.toolchain.cmake
#         -DOPENORBIS=<OpenOrbis' PS4Toolchain> -DGHC_PS4_SDK=<smw-ps4-sdk> -DGHC_PS4_KIT=<ps4-kit>
#         [-DGHC_PS4_LLVM=<folder with clang, ld.lld and llvm-ar>]

set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(GHC_PS4 ON)
set(PS4 ON) # SDL's PS4 patch, and ps4-kit, go by it

# Seen by try_compile's projects too, which read this file again.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OPENORBIS GHC_PS4_SDK GHC_PS4_KIT GHC_PS4_LLVM)
foreach(GHC_VAR OPENORBIS GHC_PS4_SDK GHC_PS4_KIT GHC_PS4_LLVM)
    if(NOT ${GHC_VAR} AND DEFINED ENV{${GHC_VAR}})
        set(${GHC_VAR} "$ENV{${GHC_VAR}}")
    endif()
    if(${GHC_VAR})
        file(TO_CMAKE_PATH "${${GHC_VAR}}" ${GHC_VAR})
        set(ENV{${GHC_VAR}} "${${GHC_VAR}}")
    endif()
endforeach()
if(NOT EXISTS "${OPENORBIS}/link.x")
    message(FATAL_ERROR "OPENORBIS must name OpenOrbis' PS4Toolchain folder (the one with link.x)")
endif()
if(NOT EXISTS "${GHC_PS4_SDK}/sysroot/lib/libc++.a")
    message(FATAL_ERROR "GHC_PS4_SDK must name the PS4 SDK (smw-ps4-sdk, with sysroot/ and build/mesa/)")
endif()
if(NOT EXISTS "${GHC_PS4_KIT}/ps4-kit.cmake")
    message(FATAL_ERROR "GHC_PS4_KIT must name a ps4-kit checkout")
endif()
set(PS4_SYSROOT "${GHC_PS4_SDK}/sysroot")

if(GHC_PS4_LLVM)
    set(_bin "${GHC_PS4_LLVM}/")
endif()
if(CMAKE_HOST_WIN32)
    set(_exe ".exe")
endif()
set(CMAKE_C_COMPILER "${_bin}clang${_exe}")
set(CMAKE_CXX_COMPILER "${_bin}clang++${_exe}")
set(CMAKE_ASM_COMPILER "${_bin}clang${_exe}")
set(CMAKE_LINKER "${_bin}ld.lld${_exe}" CACHE FILEPATH "" FORCE)
set(CMAKE_AR "${_bin}llvm-ar${_exe}" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${_bin}llvm-ranlib${_exe}" CACHE FILEPATH "" FORCE)
set(CMAKE_C_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_ASM_COMPILER_TARGET x86_64-pc-freebsd12-elf)

# ps4-kit's flags: the libc overlay (and ours, cmake/ps4/overlay) ahead of OpenOrbis' C headers, and
# code for the Jaguar (SSE4.2, AVX, BMI1, F16C, MOVBE; no AVX2). libc++ 21's headers come before the C
# headers.
set(_flags "-D_GNU_SOURCE -D__PS4__ -D__OPENORBIS__ -D__ORBIS__ -DPS4 -D__BSD_VISIBLE -D_BSD_SOURCE \
-fPIC -funwind-tables -march=btver2 -isysroot \"${OPENORBIS}\" -isystem \"${CMAKE_CURRENT_LIST_DIR}/ps4/overlay\" \
-isystem \"${PS4_SYSROOT}/libc-overlay\" -isystem \"${OPENORBIS}/include\"")
set(CMAKE_C_FLAGS_INIT "${_flags}")
set(CMAKE_ASM_FLAGS_INIT "${_flags}")
set(CMAKE_CXX_FLAGS_INIT "-nostdinc++ -isystem \"${PS4_SYSROOT}/include/c++/v1\" ${_flags}")
set(CMAKE_CXX_STANDARD_LIBRARIES
    "\"${PS4_SYSROOT}/lib/libc++.a\" \"${PS4_SYSROOT}/lib/libc++abi.a\" \"${OPENORBIS}/lib/libunwind.a\"")

# Linked by ld.lld itself, as PacBrew's ps4.cmake does: raw linker flags, link.x and crt1.o named so
# ps4-kit.cmake can put its own in their place. libkernel before libc, which some of libc's calls must
# bind past.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m elf_x86_64 -pie --script ${OPENORBIS}/link.x --eh-frame-hdr -L${OPENORBIS}/lib")
foreach(_lang C CXX)
    set(CMAKE_${_lang}_LINK_EXECUTABLE
        "<CMAKE_LINKER> <LINK_FLAGS> -o <TARGET> ${OPENORBIS}/lib/crt1.o <OBJECTS> <LINK_LIBRARIES> -lkernel -lc")
    # No -rdynamic, which a FreeBSD target would give an executable and ld.lld takes as unknown.
    set(CMAKE_SHARED_LIBRARY_LINK_${_lang}_FLAGS "")
endforeach()
# Compiler checks build static libraries, which need no PS4 link.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# pthreads are libkernel's: FindThreads is told, so nothing passes -pthread to ld.lld.
set(CMAKE_HAVE_LIBC_PTHREAD 1 CACHE INTERNAL "")
set(CMAKE_THREAD_LIBS_INIT "" CACHE INTERNAL "")
set(Threads_FOUND TRUE CACHE INTERNAL "")

set(CMAKE_FIND_ROOT_PATH "${PS4_SYSROOT}" "${OPENORBIS}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
