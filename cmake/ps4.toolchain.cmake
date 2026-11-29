# A jailbroken PS4's homebrew: OpenOrbis' sysroot (its libc, libc++ 11,
# libkernel and Sony's stub libraries) with any clang and ld.lld that target
# x86_64 ELF, llvm-mingw's included. The PS4's CPU is an AMD Jaguar: SSE4.1
# and AVX, no AVX2, so btver2 is as far as code may assume.
#
#   cmake -S . -B build/ps4 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/ps4.toolchain.cmake
#         -DOO_PS4_TOOLCHAIN=<OpenOrbis' PS4Toolchain> [-DGHC_PS4_LLVM=<folder with clang and ld.lld>]

set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(GHC_PS4 ON)

# Seen by try_compile's projects too, which read this file again.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OO_PS4_TOOLCHAIN GHC_PS4_LLVM)
if(NOT OO_PS4_TOOLCHAIN)
    set(OO_PS4_TOOLCHAIN "$ENV{OO_PS4_TOOLCHAIN}")
endif()
if(NOT EXISTS "${OO_PS4_TOOLCHAIN}/link.x")
    message(FATAL_ERROR "OO_PS4_TOOLCHAIN must name OpenOrbis' PS4Toolchain folder (the one with link.x)")
endif()
file(TO_CMAKE_PATH "${OO_PS4_TOOLCHAIN}" OO_PS4_TOOLCHAIN)
set(OO_PS4_TOOLCHAIN "${OO_PS4_TOOLCHAIN}" CACHE PATH "OpenOrbis' PS4Toolchain folder")
set(ENV{OO_PS4_TOOLCHAIN} "${OO_PS4_TOOLCHAIN}")
if(GHC_PS4_LLVM)
    set(ENV{GHC_PS4_LLVM} "${GHC_PS4_LLVM}")
elseif(DEFINED ENV{GHC_PS4_LLVM})
    set(GHC_PS4_LLVM "$ENV{GHC_PS4_LLVM}")
endif()

if(GHC_PS4_LLVM)
    file(TO_CMAKE_PATH "${GHC_PS4_LLVM}" GHC_PS4_LLVM)
    set(_bin "${GHC_PS4_LLVM}/")
else()
    set(_bin "")
endif()
if(CMAKE_HOST_WIN32)
    set(_exe ".exe")
endif()
set(CMAKE_C_COMPILER "${_bin}clang${_exe}")
set(CMAKE_CXX_COMPILER "${_bin}clang++${_exe}")
set(CMAKE_AR "${_bin}llvm-ar${_exe}" CACHE FILEPATH "")
set(CMAKE_RANLIB "${_bin}llvm-ranlib${_exe}" CACHE FILEPATH "")
set(GHC_PS4_OBJCOPY "${_bin}llvm-objcopy${_exe}" CACHE FILEPATH "llvm-objcopy, which patches libc++.a (cmake/ps4.cmake)")
set(GHC_PS4_LD "${_bin}ld.lld${_exe}" CACHE FILEPATH "ld.lld, which links the eboot's ELF")

set(CMAKE_C_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_SYSROOT "${OO_PS4_TOOLCHAIN}")

# OpenOrbis' headers in place of the compiler's own C and C++ ones. Its libc's
# headers hide POSIX's nanosleep and locale_t without _GNU_SOURCE. They are
# musl's, Linux-shaped (<endian.h>, no <sys/endian.h>), so __FreeBSD__, which
# the FreeBSD target defines, would send libraries looking for FreeBSD's.
# wchar_t is 16 bits there, as in Sony's own SDK.
set(_flags "-fPIC -funwind-tables -march=btver2 -fshort-wchar -D_GNU_SOURCE -D__PS4__ -U__FreeBSD__ -nostdlibinc")
set(CMAKE_C_FLAGS_INIT "${_flags} -isystem \"${OO_PS4_TOOLCHAIN}/include\"")
# Every C++ file also gets cmake/ps4/ghc_ps4_compat.h: the C++20 that libc++ 11 lacks.
set(CMAKE_CXX_FLAGS_INIT "${_flags} -nostdinc++ -isystem \"${OO_PS4_TOOLCHAIN}/include/c++/v1\" -isystem \"${OO_PS4_TOOLCHAIN}/include\" -include \"${CMAKE_CURRENT_LIST_DIR}/ps4/ghc_ps4_compat.h\"")

# Executables link with ld.lld against link.x and crt1.o, as OpenOrbis'
# samples do, but through clang, which takes the compiler flags libraries
# hand the link (-pthread) where ld.lld alone would not; -nostdlib keeps the
# FreeBSD driver's own start files and libraries out. create-fself then makes
# the eboot (cmake/ps4.cmake).
set(_link "-fuse-ld=lld -nostdlib -pie -Wl,-m,elf_x86_64 -Wl,--script,\"${OO_PS4_TOOLCHAIN}/link.x\" -Wl,--eh-frame-hdr")
set(CMAKE_C_LINK_EXECUTABLE
    "<CMAKE_C_COMPILER> --target=x86_64-pc-freebsd12-elf ${_link} <LINK_FLAGS> -o <TARGET> \"${OO_PS4_TOOLCHAIN}/lib/crt1.o\" <OBJECTS> <LINK_LIBRARIES> -L\"${OO_PS4_TOOLCHAIN}/lib\" -lc -lkernel")
set(CMAKE_CXX_LINK_EXECUTABLE
    "<CMAKE_CXX_COMPILER> --target=x86_64-pc-freebsd12-elf ${_link} <LINK_FLAGS> -o <TARGET> \"${OO_PS4_TOOLCHAIN}/lib/crt1.o\" <OBJECTS> <LINK_LIBRARIES> -L\"${OO_PS4_TOOLCHAIN}/lib\" -lc++ -lc -lkernel")
# Compiler checks build a static library, which needs no PS4 link.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH "${OO_PS4_TOOLCHAIN}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
