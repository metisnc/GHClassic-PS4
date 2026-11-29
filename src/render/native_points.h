#pragma once

#include "addresses.h"

class PS2Runtime;

namespace gh2
{
    struct Frame;

    void installNativePoints(PS2Runtime &runtime, const Addresses &addresses);

    // What the next frame's point tests read of a finished one, kept before
    // it is handed whole to the host thread (native_rnd.cpp's EndDrawing).
    void keepForPointTests(const Frame &frame);
}
