// SPDX-License-Identifier: GPL-3.0-or-later
// Native integration check for the Lighthouse track in SuperTuxKart 1.5.
#include "tracks/quad.hpp"
#include "tracks/graph.hpp"
#include <irrlicht.h>
#include <mini_glm.hpp>
#include <ge_main.hpp>
#include <SDL.h>
#include <btBulletCollisionCommon.h>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

// Defaults from tracks/graph.cpp. The full Graph also depends on the renderer.
const float Graph::MIN_HEIGHT_TESTING = -1.0f;
const float Graph::MAX_HEIGHT_TESTING = 5.0f;

using namespace irr::io;


// The isolated device test has no game input manager or network session.
extern "C" void handle_joystick(SDL_Event&) {}
extern "C" void reset_network_body() {}
bool GLContextDebugBit = false;
static video::IVideoDriver* driver;
namespace GE {
GEConfig* getGEConfig() { static GEConfig config{}; return &config; }
video::IVideoDriver* getDriver() { return driver; }
}
namespace FileUtils {
FILE* fopenU8Path(const std::string& path, const char* mode) { return fopen(path.c_str(), mode); }
}



static bool getPoint(const char* spec, const std::vector<Quad*>& quads, Vec3& out)
{
    if (!spec) return false;
    unsigned q, corner;
    if (sscanf(spec, "%u:%u", &q, &corner) == 2) {
        if (q >= quads.size() || corner >= 4) return false;
        out = (*quads[q])[corner];
        return true;
    }
    float x, y, z;
    if (sscanf(spec, "%f %f %f", &x, &y, &z) != 3) return false;
    out = Vec3(x, y, z);
    return true;
}

static bool driveline(std::vector<Quad*>& quads)
{
    std::unique_ptr<IrrXMLReader> xml(createIrrXMLReader("quads.xml"));
    if (!xml) return false;
    while (xml->read()) {
        if (xml->getNodeType() != EXN_ELEMENT || strcmp(xml->getNodeName(), "quad")) continue;
        Vec3 p[4];
        char attr[] = "p0";
        for (int i = 0; i < 4; i++) {
            attr[1] = '0' + i;
            if (!getPoint(xml->getAttributeValue(attr), quads, p[i])) return false;
        }
        auto *q = new Quad(p[0], p[1], p[2], p[3], Vec3(0, 1, 0), quads.size());
        quads.push_back(q);
        if (!q->pointInside(q->getCenter())) return false;
    }
    return quads.size() == 115;
}

struct Group {
    std::vector<video::S3DVertex> vertices;
    std::vector<u16> indices;
    std::string texture;
};
static std::vector<Group> groups;

// Load a static, little-endian SPM v1 mesh for collision and rendering.
// Layout follows src/graphics/sp_mesh_loader.cpp, including optional attributes.
struct Stream {
    const unsigned char *p, *end;
    bool read(void* dst, size_t n) {
        if (n > size_t(end - p)) return false;
        if (dst) memcpy(dst, p, n);
        p += n;
        return true;
    }
    template<class T> bool get(T& dst) { return read(&dst, sizeof(dst)); }
};

static bool collisionMesh(Stream s, btTriangleMesh& mesh)
{
    unsigned char header[4];
    unsigned short materials, sectors;
    if (!s.get(header) || memcmp(header, "SP\x0a", 3) || !s.read(nullptr, 24) ||
        !s.get(materials)) return false;
    std::vector<std::string> names(materials);
    for (unsigned i = 0; i < materials; i++) {
        unsigned char a, b;
        if (!s.get(a)) return false;
        names[i].resize(a);
        if (!s.read(names[i].data(), a) || !s.get(b) || b) return false;
        if (names[i].find('/') != std::string::npos || names[i].find("..") != std::string::npos)
            return false;
    }
    if (!s.get(sectors)) return false;
    while (sectors--) {
        unsigned short batches;
        if (!s.get(batches)) return false;
        while (batches--) {
            unsigned count, indices;
            unsigned short material;
            if (!s.get(count) || !count || count > 65535 || !s.get(indices) ||
                indices % 3 || !s.get(material) || material >= materials) return false;
            groups.emplace_back();
            Group& group = groups.back();
            group.texture = names[material];
            group.vertices.resize(count);
            for (auto& v : group.vertices) {
                if (!s.read(&v.Pos, 12)) return false;
                if (header[3] & 1) {
                    uint32_t normal;
                    if (!s.get(normal)) return false;
                    v.Normal = MiniGLM::decompressVector3(normal);
                }
                v.Color = video::SColor(255,255,255,255);
                if (header[3] & 2) {
                    unsigned char c;
                    if (!s.get(c)) return false;
                    if (c != 128) {
                        unsigned char rgb[3];
                        if (!s.get(rgb)) return false;
                        v.Color = video::SColor(255, rgb[0], rgb[1], rgb[2]);
                    }
                }
                if (!group.texture.empty()) {
                    short uv[2];
                    if (!s.get(uv)) return false;
                    v.TCoords.set(MiniGLM::toFloat32(uv[0]), MiniGLM::toFloat32(uv[1]));
                    if ((header[3] & 4) && !s.read(nullptr, 4)) return false;
                }
            }
            for (unsigned i = 0; i < indices; i += 3) {
                unsigned short idx[3] = {};
                for (auto& j : idx)
                    if (!s.read(&j, count > 255 ? 2 : 1) || j >= count) return false;
                for (auto j : idx) group.indices.push_back(j);
                mesh.addTriangle(Vec3(group.vertices[idx[0]].Pos), Vec3(group.vertices[idx[1]].Pos),
                                 Vec3(group.vertices[idx[2]].Pos));
            }
        }
    }
    return s.p == s.end && mesh.getNumTriangles() > 0;
}

static bool loadTrack(btTriangleMesh& mesh)
{
    std::unique_ptr<IrrXMLReader> xml(createIrrXMLReader("scene.xml"));
    if (!xml) return false;
    while (xml->read()) {
        if (xml->getNodeType() != EXN_ELEMENT || strcmp(xml->getNodeName(), "track")) continue;
        const char* model = xml->getAttributeValue("model");
        if (!model || strcmp(model, "lighthouse_track.spm")) return false;
        FILE* f = fopen(model, "rb");
        if (!f) return false;
        std::vector<unsigned char> bytes(1024258); // Lighthouse 1.5
        size_t n = fread(bytes.data(), 1, bytes.size(), f);
        bool complete = n == bytes.size() && fgetc(f) == EOF;
        fclose(f);
        return complete && collisionMesh({bytes.data(), bytes.data() + n}, mesh);
    }
    return false;
}

// Use a separate thread so blocked I/O and GPU waits count towards the limit.
// krnl's _exit stops the entire process, including a sleeping watchdog.
static uint64_t deadlineMs;

static uint64_t monotonicMs()
{
    timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) _exit(1);
    return uint64_t(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}

[[noreturn]] static void timeout()
{
    static const char message[] = "STK Lighthouse benchmark timed out after 30 seconds\n";
    write(STDERR_FILENO, message, sizeof(message) - 1);
    _exit(124);
}

static void* watchdog(void*)
{
    for (;;) {
        const uint64_t now = monotonicMs();
        if (now >= deadlineMs) timeout();
        const uint64_t left = deadlineMs - now;
        usleep((left > 250 ? 250 : left) * 1000);
    }
}

static bool render(const std::vector<core::vector3df>& route, bool benchmark)
{
    SIrrlichtCreationParameters params;
    params.DriverType = video::EDT_OPENGL;
    params.ForceLegacyDevice = true;
    params.WindowSize = benchmark ? core::dimension2du(1920, 1080) : core::dimension2du(640, 480);
    params.Bits = 32;
    auto* device = createDeviceEx(params);
    if (!device) return false;
    driver = device->getVideoDriver();
    std::vector<video::SMaterial> materials(groups.size());
    for (size_t i = 0; i < groups.size(); ++i) {
        auto& m = materials[i];
        m.Lighting = false;
        m.BackfaceCulling = false;
        if (groups[i].texture.empty()) continue;
        auto* tex = driver->getTexture(groups[i].texture.c_str());
        if (!tex) {
            fprintf(stderr, "Missing texture %s\n", groups[i].texture.c_str());
            device->drop();
            return false;
        }
        m.setTexture(0, tex);
        if (tex->hasAlpha()) m.MaterialType = video::EMT_TRANSPARENT_ALPHA_CHANNEL_REF;
    }
    const auto size = driver->getScreenSize();
    if (size != params.WindowSize) {
        fprintf(stderr, "Unexpected output size %ux%u\n", size.Width, size.Height);
        device->drop();
        return false;
    }
    core::matrix4 projection;
    projection.buildProjectionMatrixPerspectiveFovLH(1.1f, float(size.Width)/size.Height, 0.2f, 1000.f);
    driver->setTransform(video::ETS_PROJECTION, projection);
    const unsigned steps = 12;
    const auto position = [&](unsigned frame) {
        size_t i = (frame / steps) % route.size();
        float t = float(frame % steps) / steps;
        return route[i] * (1.f - t) + route[(i+1) % route.size()] * t;
    };
    const auto draw = [&](unsigned frame) {
        if (!device->run()) return false;
        core::matrix4 view;
        auto eye = position(frame);
        auto target = position(frame + steps);
        eye.Y += 3.0f;
        target.Y += 1.5f;
        view.buildCameraLookAtMatrixLH(eye, target, {0, 1, 0});
        driver->setTransform(video::ETS_VIEW, view);
        if (!driver->beginScene(true, true, video::SColor(255, 60, 90, 130))) return false;
        for (size_t i = 0; i < groups.size(); ++i) {
            const auto& g = groups[i];
            driver->setMaterial(materials[i]);
            driver->drawIndexedTriangleList(g.vertices.data(), g.vertices.size(),
                                            g.indices.data(), g.indices.size() / 3);
        }
        return driver->endScene();
    };
    Uint32 elapsed = 0;
    const unsigned frames = steps * route.size();
    bool ok = draw(0);
    if (ok && benchmark) {
        // Warm up the driver before timing a fixed number of camera positions.
        for (unsigned i = 1; ok && i < steps; ++i) ok = draw(i);
        auto finish = reinterpret_cast<void (*)()>(SDL_GL_GetProcAddress("glFinish"));
        if (!finish) ok = false;
        if (ok) finish();
        const Uint32 start = SDL_GetTicks();
        for (unsigned i = 0; ok && i < frames; ++i) ok = draw(i);
        if (ok) finish();
        elapsed = SDL_GetTicks() - start;
        if (!elapsed) ok = false;
    }
    device->drop();
    if (ok && benchmark) {
        if (monotonicMs() >= deadlineMs) timeout();
        unsigned fps100 = unsigned(frames * 100000ULL / elapsed);
        printf("STK Lighthouse mesh %ux%u: %u frames in %u ms, %u.%02u fps\n",
               size.Width, size.Height, frames, elapsed, fps100 / 100, fps100 % 100);
    }
    return ok;
}

extern "C" int main(int argc, char** argv)
{
    const bool benchmark = argc == 3 && !strcmp(argv[2], "--bench");
    if (benchmark) {
        deadlineMs = monotonicMs() + 30000;
        pthread_t timer;
        if (pthread_create(&timer, nullptr, watchdog, nullptr) != 0) {
            fprintf(stderr, "Cannot start benchmark watchdog\n");
            return 1;
        }
    }
    if ((!benchmark && argc != 2 && (argc != 3 || strcmp(argv[2], "--render"))) || chdir(argv[1])) {
        fprintf(stderr, "Usage: stk-track-test <Lighthouse track directory> [--render|--bench]\n");
        return 2;
    }
    std::vector<Quad*> quads;
    if (!driveline(quads)) {
        fprintf(stderr, "Invalid Lighthouse driveline at quad %u\n", unsigned(quads.size()));
        return 1;
    }
    btTriangleMesh mesh;
    if (!loadTrack(mesh)) {
        fprintf(stderr, "Lighthouse mesh load failed\n");
        return 1;
    }
    btBvhTriangleMeshShape shape(&mesh, true);
    btCollisionObject track;
    track.setCollisionShape(&shape);
    track.getWorldTransform().setIdentity();
    std::vector<core::vector3df> route;
    unsigned hits = 0;
    for (auto *q : quads) {
        btVector3 offset(0, 5, 0);
        btVector3 from = q->getCenter() + offset, to = q->getCenter() - offset;
        btCollisionWorld::ClosestRayResultCallback result(from, to);
        btTransform a, b;
        a.setIdentity(); b.setIdentity();
        a.setOrigin(from); b.setOrigin(to);
        btCollisionWorld::rayTestSingle(a, b, &track, &shape, track.getWorldTransform(), result);
        if (result.hasHit()) ++hits;
        route.push_back(q->getCenter().toIrrVector());
        delete q;
    }
    printf("STK 1.5 Lighthouse: %u quads, %d triangles, %u ray hits\n",
           unsigned(quads.size()), mesh.getNumTriangles(), hits);
    if (hits != quads.size() || mesh.getNumTriangles() != 42094) return 1;
    if (argc == 3 && !render(route, benchmark)) return 1;
    printf("STK Lighthouse %s passed\n", argc == 3 ? "render" : "collision");
    return 0;
}
