#pragma once

#include "host/scene_stats.h"
#include "render/frame.h"

#include <volk.h>

#include <cstdint>
#include <iterator>
#include <memory>

typedef struct VmaAllocator_T *VmaAllocator;

namespace gh2
{
    // Draws a Frame's recorded draws into a target image, at the size given.
    class SceneRenderer
    {
    public:
        SceneRenderer();
        ~SceneRenderer();

        // `samples` per pixel in every pass, resolved before anything reads
        // the result. `everySample`: the device shades each of them apart
        // (sampleRateShading), which the 360's surfaces are then drawn with.
        bool initialize(VkDevice device, VmaAllocator allocator, VkSampleCountFlagBits samples, bool everySample);
        void shutdown();

        // Renders into `target` (R8G8B8A8, width x height), which ends in
        // TRANSFER_SRC_OPTIMAL. `serial` counts host frames; a GPU resource is
        // freed once no frame in flight can still use it.
        bool record(VkCommandBuffer cmd, const Frame &frame, VkImage target, uint32_t width, uint32_t height,
                    uint64_t serial);

        // The counts from the last record (and the retiring after it).
        [[nodiscard]] SceneStats stats() const;

    private:
        // With the 360's shading and post, or the PS2's.
        bool create(VkDevice device, VmaAllocator allocator, VkSampleCountFlagBits samples, bool everySample, bool x360);

        struct State;
        std::unique_ptr<State> m_state;
    };
}
