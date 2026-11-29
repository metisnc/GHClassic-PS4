#pragma once

// The PS4's picture through sceVideoOut alone, as Clone Hero PS4's GH PS3
// fork (metisnc/Clone-Hero-PS4-GHPS3) shows it on a 13.52 console: frames
// drawn by the CPU into a cached work buffer, copied whole into one of two
// linear 1920x1080 scan-out buffers, flipped at vertical blank. Piglet, the
// system's OpenGL ES, gave no EGL display there, and has no shader compiler.

#include <cstdint>

namespace gh2::ps4_video
{
    constexpr uint32_t kWidth = 1920u, kHeight = 1080u;

    // The video port and its buffers. False, and why in the logs, if not.
    bool open();
    bool isOpen();

    // The work buffer, kWidth x kHeight pixels of 0xAARRGGBB, row after row,
    // drawn into between presents.
    uint32_t *work();

    // The work buffer onto the screen at the next vertical blank, waiting for
    // the flip. The first hides the system's splash screen.
    void present();

    void close();
}
