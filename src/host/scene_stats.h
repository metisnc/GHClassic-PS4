#pragma once

// What a renderer reports of each frame, for the frame log and the overlay
// (host/perf.h), apart from the renderer itself and its graphics API.

#include <cstdint>
#include <iterator>

namespace gh2
{
    // What the GPU's time on a frame is split into, in the order it is
    // spent: the shadow maps, the rendered textures, the world up to the
    // post stage, its samples made one a pixel, the rest of the post stage
    // but its last draw, that and what is drawn over it (the track and HUD),
    // and the gamma ramp.
    constexpr const char *kGpuSpans[] = {"shadows", "targets", "world", "resolve", "post", "hud", "output"};

    // What the last record did, for the frame log and the overlay.
    struct SceneStats
    {
        uint32_t meshesCreated = 0;
        uint32_t texturesCreated = 0;
        uint64_t uploadBytes = 0;
        uint32_t evicted = 0;
        // The GPU's milliseconds a span on the newest frame it has finished,
        // a few behind the one recorded. Zero where the device keeps no
        // times.
        float gpuMs[std::size(kGpuSpans)]{};
    };
}
