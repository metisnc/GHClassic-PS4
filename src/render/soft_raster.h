#pragma once

// A Frame (render/frame.h) drawn by the CPU, for a host with no GPU it can
// program: the PS4's, whose system has no shader compiler. What it draws is
// the PS2's look as host/scene_renderer.cpp's mesh shaders give it (mesh.vert
// and mesh.frag): VU1's lighting programs, the GS's texture modulate, its
// blends, depth tests and destination alpha. Not yet: tex gens, rendered
// textures and screen copies, mip levels, the 360's shading and post.
//
// Plain C++, no platform in it.

#include "render/frame.h"

#include <cstdint>
#include <vector>

namespace gh2
{
    class SoftRaster
    {
    public:
        // Draws `frame` at `height` lines, as wide as its display aspect
        // makes them, into its own buffers.
        void draw(const Frame &frame, uint32_t height);

        // The last frame scaled into `out`, `width` x `height` pixels of
        // 0xAARRGGBB a row after another, centred with black either side.
        void scaleTo(uint32_t *out, uint32_t width, uint32_t height) const;

        // What the last draw took: its triangles and the pixels it wrote.
        uint64_t triangles() const { return m_triangles; }
        uint64_t pixels() const { return m_pixels; }

    private:
        struct Target
        {
            uint32_t width = 0, height = 0;
            std::vector<uint32_t> color; // 0xAARRGGBB, alpha the GS's: 0x80 and up is its bit
            std::vector<float> depth;    // z / w, nearer greater, cleared to 0
        };
        Target m_target;
        uint64_t m_triangles = 0, m_pixels = 0;
    };
}
