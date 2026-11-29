// PsRnd::DoPointTests, native: whether each tested point shows, from the
// frame's own draws instead of the GS's Z buffer.
//
// A flare asks whether its point shows (Rnd::TestPoint, 0x1d55b8, from
// RndFlare::DrawFlare, 0x1f9370), which keeps the point's pixel and Z in a
// list of the Rnd's (+0xe8: a node's pixel at +0x8 and +0xc, Z at +0x10 and
// object at +0x14). At the next frame's start retail (0x19a7f0) reads the Z
// buffer back at each pixel and stores, at the object's +0x104, whether what
// the last frame drew there is further than the point: one test, for the
// whole flare, and nothing as near as the point lets it show.
//
// There is no Z buffer to read on the game thread. The last frame's draws
// are here whole, so the same question is put to them: does any triangle
// that writes Z, through the camera the point was tested with, cross the
// line from the eye to the point. A skinned mesh is not tested (its verts
// are posed on the GPU), nor is a texture's alpha, so a character never
// hides a flare and a cut-out always does: an approximation of the GS's.

#include "render/native_points.h"

#include "guest.h"
#include "hook.h"
#include "milo/layout.h"
#include "ps2_runtime_macros.h"
#include "render/frame.h"
#include "render/native_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gh2
{
    namespace
    {
        constexpr uint32_t kTests = 0xe8u;       // the Rnd's list of tests, its sentinel node
        constexpr uint32_t kTestObject = 0x14u;  // a node's object
        constexpr uint32_t kObjectShows = 0x104u; // the object's answer
        // How much further than the point still hides it, as a part of its
        // distance: retail compares 16-bit Zs, so one drawn at the point
        // does. An approximation of that resolution.
        constexpr float kSlack = 0.002f;

        struct TestTag;

        void onTestPoint(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            Frame::PointTest test;
            test.object = GPR_U32(ctx, 6);
            for (uint32_t i = 0; i < 3; ++i)
                test.point[i] = load<float>(rdram, GPR_U32(ctx, 5) + i * 4u);
            test.camera = currentCamera(rdram);
            building().tests.push_back(test);
        }

        // Whether the segment from `eye` to `point`, both in the mesh's own
        // space, crosses one of its triangles (Moller and Trumbore's test).
        bool crosses(const MeshData &mesh, const float eye[3], const float point[3])
        {
            const float d[3] = {point[0] - eye[0], point[1] - eye[1], point[2] - eye[2]};
            for (size_t i = 0; i + 2u < mesh.indices.size(); i += 3u)
            {
                const float *a = mesh.verts[mesh.indices[i]].pos;
                const float *b = mesh.verts[mesh.indices[i + 1u]].pos;
                const float *c = mesh.verts[mesh.indices[i + 2u]].pos;
                const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const float e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const float p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
                if (std::fabs(det) < 1.0e-12f)
                    continue;
                const float inv = 1.0f / det;
                const float s[3] = {eye[0] - a[0], eye[1] - a[1], eye[2] - a[2]};
                const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv;
                if (u < 0.0f || u > 1.0f)
                    continue;
                const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
                const float v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * inv;
                if (v < 0.0f || u + v > 1.0f)
                    continue;
                const float t = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * inv;
                if (t > 0.0f && t <= 1.0f + kSlack)
                    return true;
            }
            return false;
        }

        // A world point in the space of a mesh drawn at `world`, whose rows
        // are its axes and position; false for one that cannot be inverted.
        bool toLocal(const Matrix &world, const float in[3], float out[3])
        {
            const float *m = world.data();
            const float c0[3] = {m[5] * m[10] - m[6] * m[9], m[6] * m[8] - m[4] * m[10], m[4] * m[9] - m[5] * m[8]};
            const float det = m[0] * c0[0] + m[1] * c0[1] + m[2] * c0[2];
            if (std::fabs(det) < 1.0e-12f)
                return false;
            const float r[3] = {in[0] - m[12], in[1] - m[13], in[2] - m[14]};
            // The inverse of the 3x3 of rows, applied to a row vector.
            const float inv[9] = {
                c0[0], m[2] * m[9] - m[1] * m[10], m[1] * m[6] - m[2] * m[5],
                c0[1], m[0] * m[10] - m[2] * m[8], m[2] * m[4] - m[0] * m[6],
                c0[2], m[1] * m[8] - m[0] * m[9],  m[0] * m[5] - m[1] * m[4],
            };
            for (int col = 0; col < 3; ++col)
                out[col] = (r[0] * inv[0 * 3 + col] + r[1] * inv[1 * 3 + col] + r[2] * inv[2 * 3 + col]) / det;
            return true;
        }

        // The last finished frame as its point tests need it: its cameras,
        // its tests, and the draws that can hide a point, each with what
        // hidden() asks of it. The frame itself goes to the host thread
        // whole, moved rather than copied.
        struct Kept
        {
            std::shared_ptr<const MeshData> mesh;
            Matrix world;
            uint32_t camera;
        };
        struct KeptFrame
        {
            std::vector<Camera> cameras;
            std::vector<Frame::PointTest> tests;
            std::vector<Kept> draws;
        } s_kept;

        // A mesh the frame's tests are put to, as hidden() took them: its
        // draw, the camera's eye in its space (toLocal, once for all the
        // tests), and the world box around it, which most lines from the
        // eye to a point miss whole.
        struct Blocker
        {
            const Kept *draw;
            float lo[3], hi[3];
        };

        // Each mesh's own box, kept while the mesh lives: a venue's meshes
        // last the song, and walking all their vertices every frame cost
        // more than the tests saved. The weak pointer tells a mesh freed,
        // and another made at its address, from the one boxed.
        struct MeshBox
        {
            std::weak_ptr<const MeshData> mesh;
            bool empty;
            float lo[3], hi[3];
        };
        std::unordered_map<const MeshData *, MeshBox> s_boxes;

        const MeshBox &boxOf(const std::shared_ptr<const MeshData> &mesh)
        {
            auto found = s_boxes.find(mesh.get());
            if (found != s_boxes.end() && found->second.mesh.lock() == mesh)
                return found->second;
            if (s_boxes.size() > 50000u)
                s_boxes.clear();
            MeshBox box{mesh, true, {1.0e30f, 1.0e30f, 1.0e30f}, {-1.0e30f, -1.0e30f, -1.0e30f}};
            for (const uint16_t index : mesh->indices)
                for (int i = 0; i < 3; ++i)
                {
                    box.lo[i] = std::min(box.lo[i], mesh->verts[index].pos[i]);
                    box.hi[i] = std::max(box.hi[i], mesh->verts[index].pos[i]);
                }
            box.empty = box.lo[0] > box.hi[0];
            return s_boxes[mesh.get()] = std::move(box);
        }

        // A camera's blockers: the frame's draws hidden() tested, in its
        // order and with its rules, each mesh's passes once.
        std::vector<Blocker> blockersFor(const KeptFrame &frame, const Camera &camera)
        {
            std::vector<Blocker> out;
            const Kept *last = nullptr;
            for (const Kept &draw : frame.draws)
            {
                // A camera is listed again after another's draws.
                if (std::memcmp(&frame.cameras[draw.camera], &camera, sizeof(Camera)) != 0)
                    continue;
                // A mesh's passes are one mesh.
                if (last && draw.mesh == last->mesh && draw.world == last->world)
                    continue;
                last = &draw;
                Blocker blocker{&draw, {}, {}};
                // The mesh's box in its space, then the world box of its
                // eight corners (rows are the axes, row 3 the position).
                const MeshBox &box = boxOf(draw.mesh);
                if (box.empty)
                    continue; // no triangles: crosses() finds nothing
                const float *lo = box.lo, *hi = box.hi;
                const float *m = draw.world.data();
                for (int i = 0; i < 3; ++i)
                {
                    blocker.lo[i] = blocker.hi[i] = m[12 + i];
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        const float a = m[axis * 4 + i] * lo[axis], b = m[axis * 4 + i] * hi[axis];
                        blocker.lo[i] += std::min(a, b);
                        blocker.hi[i] += std::max(a, b);
                    }
                }
                out.push_back(blocker);
            }
            return out;
        }

        // Whether the segment from `a` to `b`, run on to 1 + kSlack of its
        // length as crosses() takes it, meets the box. Widened so that a hit
        // crosses() would find is never missed for a rounding.
        bool meetsBox(const Blocker &blocker, const float a[3], const float b[3])
        {
            float t0 = 0.0f, t1 = 1.0f + kSlack;
            for (int i = 0; i < 3; ++i)
            {
                const float pad = 1.0e-3f * (1.0f + std::fabs(blocker.lo[i]) + std::fabs(blocker.hi[i]));
                const float lo = blocker.lo[i] - pad, hi = blocker.hi[i] + pad;
                const float d = b[i] - a[i];
                if (std::fabs(d) < 1.0e-20f)
                {
                    if (a[i] < lo || a[i] > hi)
                        return false;
                    continue;
                }
                float n = (lo - a[i]) / d, f = (hi - a[i]) / d;
                if (n > f)
                    std::swap(n, f);
                t0 = std::max(t0, n);
                t1 = std::min(t1, f);
                if (t0 > t1)
                    return false;
            }
            return true;
        }

        // Whether a tested point is hidden: any blocker whose triangles the
        // line from the eye to the point crosses, as hidden() was asked
        // before, its local sums unchanged.
        bool hidden(const Camera &camera, const std::vector<Blocker> &blockers, const Frame::PointTest &test)
        {
            for (const Blocker &blocker : blockers)
            {
                if (!meetsBox(blocker, camera.eye, test.point))
                    continue;
                // The eye and the point in the mesh's space, as hidden() took
                // them: a world it cannot invert hides nothing.
                float from[3], to[3];
                if (toLocal(blocker.draw->world, camera.eye, from) && toLocal(blocker.draw->world, test.point, to) &&
                    crosses(*blocker.draw->mesh, from, to))
                    return true;
            }
            return false;
        }

        void doPointTests(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            const uint32_t returnTo = GPR_U32(ctx, 31);
            const uint32_t sentinel = GPR_U32(ctx, 4) + kTests;
            const KeptFrame &frame = s_kept;
            // The last test of each object still in the Rnd's list.
            std::map<uint32_t, const Frame::PointTest *> asked;
            for (const Frame::PointTest &test : frame.tests)
                asked[test.object] = &test;
            // Each camera's blockers made once for all its tests. A solo's
            // strobes test dozens of points a frame against hundreds of
            // meshes: tested whole each time, that took half the PS4's game
            // thread and the song fell to 45 fps.
            std::map<uint32_t, std::vector<Blocker>> blockers;
            for (uint32_t node = load<uint32_t>(rdram, sentinel); node != sentinel && node != 0u; node = load<uint32_t>(rdram, node))
            {
                const uint32_t object = load<uint32_t>(rdram, node + kTestObject);
                const auto it = asked.find(object);
                if (it == asked.end())
                    continue;
                const Frame::PointTest &test = *it->second;
                bool shows = true;
                if (test.camera < frame.cameras.size())
                {
                    const Camera &camera = frame.cameras[test.camera];
                    auto found = blockers.find(test.camera);
                    if (found == blockers.end())
                        found = blockers.emplace(test.camera, blockersFor(frame, camera)).first;
                    shows = !hidden(camera, found->second, test);
                }
                store<uint32_t>(rdram, object + kObjectShows, shows ? 1u : 0u);
            }
            ctx->pc = returnTo;
        }
    }

    void keepForPointTests(const Frame &frame)
    {
        s_kept.cameras = frame.cameras;
        s_kept.tests = frame.tests;
        s_kept.draws.clear();
        // Only what can hide a point: hidden()'s own rules, the camera's
        // aside (a test's camera is matched as the tests are run).
        for (const DrawCall &draw : frame.draws)
        {
            if (draw.screen || draw.skinned || !draw.mesh || draw.camera >= frame.cameras.size())
                continue;
            const uint32_t z = draw.material.zMode;
            if (z != milo::mat::kZNormal && z != milo::mat::kZForce && z != milo::mat::kZDecal)
                continue;
            s_kept.draws.push_back({draw.mesh, draw.world, draw.camera});
        }
    }

    void installNativePoints(PS2Runtime &runtime, const Addresses &addresses)
    {
        EntryHook<TestTag>::install(runtime, addresses.rndTestPoint, onTestPoint);
        runtime.replaceFunction(addresses.psRndDoPointTests, doPointTests);
    }
}
