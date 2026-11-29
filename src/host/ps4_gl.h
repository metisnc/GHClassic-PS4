#pragma once

// The PS4's picture: Piglet, its OpenGL ES 2.0 and EGL, on the main thread
// the frontend runs on. Each step of its start, and what went wrong, goes in
// boot.log.

#include <cstdint>

namespace gh2::ps4_gl
{
    // Piglet and its shader compiler loaded, an EGL window surface of that
    // size made current, the system's splash screen hidden. False, and why in
    // the logs, if any of it fails.
    bool open(uint32_t width, uint32_t height);
    bool isOpen();

    // The first test of the picture: a colour that changes with `frame`, and
    // a triangle drawn by a shader compiled at run time, then presented.
    void testFrame(uint64_t frame);

    void close();
}
