#include "World3D.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {

constexpr float kNear = 0.15f;

struct Face {
    std::vector<Point2F> points;
    float depth;
    Color color;
};

Vec3 toView(const Vec3& p, const Camera& c) {
    const float cy = std::cos(c.yaw), sy = std::sin(c.yaw);
    const float cp = std::cos(c.pitch), sp = std::sin(c.pitch);
    const float px = p.x - c.position.x;
    const float py = p.y - c.position.y;
    const float pz = p.z - c.position.z;
    const float x = px * cy - pz * sy;
    const float z = px * sy + pz * cy;
    return Vec3{x, py * cp + z * sp, -py * sp + z * cp};
}

// Kamera uzayindaki cokgeni yakin duzleme gore kirpip ekrana yansitir.
bool makeFace(const std::vector<Vec3>& view, Color color, const Camera& camera,
              int width, int height, Face& out) {
    const float focal = (height * 0.5f) /
                        std::tan(camera.fov * 3.14159265f / 360.f);
    out.points.clear();
    out.color = color;
    float depth = 0.f;
    auto emit = [&](const Vec3& v) {
        out.points.push_back(Point2F{width * 0.5f + v.x / v.z * focal,
                                           height * 0.5f - v.y / v.z * focal});
        depth += v.z;
    };
    for (size_t i = 0; i < view.size(); ++i) {
        const Vec3& a = view[i];
        const Vec3& b = view[(i + 1) % view.size()];
        if (a.z >= kNear) {
            emit(a);
        }
        if ((a.z >= kNear) != (b.z >= kNear)) {
            const float t = (kNear - a.z) / (b.z - a.z);
            emit(Vec3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, kNear});
        }
    }
    if (out.points.size() < 3) {
        return false;
    }
    out.depth = depth / static_cast<float>(out.points.size());
    return true;
}

void paint(Renderer& renderer, std::vector<Face>& faces) {
    std::sort(faces.begin(), faces.end(),
              [](const Face& a, const Face& b) { return a.depth > b.depth; });
    for (const Face& f : faces) {
        renderer.polygon(f.points.data(), static_cast<int>(f.points.size()),
                         f.color);
    }
}

// Kutu: min/max yerel koseler; transform yereli kamera uzayina cevirir.
template <class Transform>
void addBox(std::vector<Face>& faces, Vec3 lo, Vec3 hi, Color color,
            const Transform& transform, const Camera& camera, int width,
            int height) {
    Vec3 v[8];
    for (int i = 0; i < 8; ++i) {
        v[i] = transform(Vec3{i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y,
                              i & 4 ? hi.z : lo.z});
    }
    static const int quads[6][4] = {{0, 1, 3, 2}, {5, 4, 6, 7}, {4, 0, 2, 6},
                                    {1, 5, 7, 3}, {2, 3, 7, 6}, {4, 5, 1, 0}};
    static const float light[6] = {0.82f, 0.62f, 0.7f, 0.92f, 1.15f, 0.45f};
    for (int q = 0; q < 6; ++q) {
        Face face;
        const std::vector<Vec3> quad{v[quads[q][0]], v[quads[q][1]],
                                     v[quads[q][2]], v[quads[q][3]]};
        if (makeFace(quad, Renderer::shade(color, light[q]), camera, width,
                     height, face)) {
            faces.push_back(face);
        }
    }
}

}  // namespace

void drawArena(Renderer& renderer, const Camera& camera, bool grid,
               float brightness, int width, int height) {
    const float x = 15.f, z0 = -16.f, z1 = 28.f, top = 2.2f, y = kFloorY;
    auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color) {
        Face face;
        if (makeFace({toView(a, camera), toView(b, camera), toView(c, camera),
                      toView(d, camera)},
                     Renderer::shade(color, brightness), camera, width, height,
                     face)) {
            renderer.polygon(face.points.data(),
                             static_cast<int>(face.points.size()), face.color);
        }
    };
    // Disbukey oda icinden bakildigi icin siralama gerekmez.
    quad({-x, y, z0}, {x, y, z0}, {x, y, z1}, {-x, y, z1}, {29, 35, 52});
    quad({-x, y, z1}, {x, y, z1}, {x, top, z1}, {-x, top, z1}, {42, 49, 72});
    quad({-x, y, z0}, {-x, y, z1}, {-x, top, z1}, {-x, top, z0}, {34, 40, 61});
    quad({x, y, z0}, {x, y, z1}, {x, top, z1}, {x, top, z0}, {34, 40, 61});
    quad({-x, y, z0}, {x, y, z0}, {x, top, z0}, {-x, top, z0}, {42, 49, 72});

    auto segment = [&](Vec3 a, Vec3 b, Color color) {
        Vec3 va = toView(a, camera), vb = toView(b, camera);
        if (va.z < kNear && vb.z < kNear) {
            return;
        }
        if (va.z < kNear || vb.z < kNear) {
            const float t = (kNear - va.z) / (vb.z - va.z);
            const Vec3 hit{va.x + (vb.x - va.x) * t, va.y + (vb.y - va.y) * t,
                           kNear};
            (va.z < kNear ? va : vb) = hit;
        }
        const float focal = (height * 0.5f) /
                            std::tan(camera.fov * 3.14159265f / 360.f);
        renderer.lineA(width * 0.5f + va.x / va.z * focal,
                       height * 0.5f - va.y / va.z * focal,
                       width * 0.5f + vb.x / vb.z * focal,
                       height * 0.5f - vb.y / vb.z * focal, color, 0.55f, 1.f);
    };
    if (grid) {
        const Color line = Renderer::shade({76, 88, 122}, brightness);
        for (float gx = -x + 1.f; gx < x; gx += 3.f) {
            segment({gx, y, z0}, {gx, y, z1}, line);
        }
        for (float gz = z0 + 3.f; gz < z1; gz += 3.f) {
            segment({-x, y, gz}, {x, y, gz}, line);
        }
    }
    const Color trim = Renderer::shade({96, 110, 150}, brightness);
    segment({-x, top, z1}, {x, top, z1}, trim);
    segment({-x, top, z0}, {-x, top, z1}, trim);
    segment({x, top, z0}, {x, top, z1}, trim);
}

void drawScene(Renderer& renderer, const Camera& camera,
               const std::vector<Crate>& crates,
               const std::vector<Target3D>& targets, int width, int height) {
    std::vector<Face> faces;
    auto transform = [&](const Vec3& p) { return toView(p, camera); };
    for (const Crate& c : crates) {
        addBox(faces, {c.x - c.half, kFloorY, c.z - c.half},
               {c.x + c.half, kFloorY + c.height, c.z + c.half},
               c.height > 2.f ? Color{92, 104, 140} : Color{176, 132, 84},
               transform, camera, width, height);
    }
    std::sort(faces.begin(), faces.end(),
              [](const Face& a, const Face& b) { return a.depth > b.depth; });
    std::vector<std::pair<float, const Target3D*>> balls;
    for (const Target3D& t : targets) {
        if (t.active) {
            balls.emplace_back(toView(t.pos, camera).z, &t);
        }
    }
    std::sort(balls.begin(), balls.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    size_t next = 0;
    auto ball = [&](const Target3D& t) {
        const Projected p = projectSphere(t.pos, t.radius, camera, width, height);
        if (p.visible && p.r > 1.f) {
            renderer.sphere(p.x, p.y, p.r, t.color);
        }
    };
    for (const Face& f : faces) {
        while (next < balls.size() && balls[next].first > f.depth) {
            ball(*balls[next++].second);
        }
        renderer.polygon(f.points.data(), static_cast<int>(f.points.size()),
                         f.color);
    }
    while (next < balls.size()) {
        ball(*balls[next++].second);
    }
}

void drawFloorRing(Renderer& renderer, const Camera& camera, float x, float z,
                   float radius, Color color, int width, int height) {
    constexpr int n = 40;
    for (int i = 0; i < n; ++i) {
        const float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n;
        const Projected p = projectSphere(
            {x + radius * std::sin(a), kFloorY, z + radius * std::cos(a)}, 0.f,
            camera, width, height);
        const Projected q = projectSphere(
            {x + radius * std::sin(b), kFloorY, z + radius * std::cos(b)}, 0.f,
            camera, width, height);
        if (p.visible && q.visible) {
            renderer.lineA(p.x, p.y, q.x, q.y, color, 0.95f, 3.f);
        }
    }
}

void drawAvatar(Renderer& renderer, const Camera& camera, const Player& player,
                float yaw, int width, int height) {
    std::vector<Face> faces;
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float feet = player.eye.y + kFloorY;
    const float swing = std::sin(player.phase) * 0.7f * player.stride;
    // pivot etrafinda one-arkaya sallanan, karakter yonune donen parca.
    auto part = [&](Vec3 lo, Vec3 hi, float pivotY, float angle, Color color) {
        const float c = std::cos(angle), s = std::sin(angle);
        auto transform = [&](const Vec3& p) {
            const float dy = p.y - pivotY;
            const float ly = pivotY + dy * c - p.z * s;
            const float lz = dy * s + p.z * c;
            return toView({player.eye.x + p.x * cy + lz * sy, feet + ly,
                           player.eye.z - p.x * sy + lz * cy},
                          camera);
        };
        addBox(faces, lo, hi, color, transform, camera, width, height);
    };
    const Color suit{58, 134, 196}, legs{52, 60, 82}, skin{232, 184, 144};
    const Color gun{36, 40, 52}, boot{28, 30, 40};
    for (int side = -1; side <= 1; side += 2) {
        const float a = side < 0 ? swing : -swing;
        const float x = side * 0.25f;
        part({x - 0.2f, 0.25f, -0.2f}, {x + 0.2f, 1.55f, 0.2f}, 1.55f, a, legs);
        part({x - 0.21f, 0.f, -0.2f}, {x + 0.21f, 0.25f, 0.32f}, 1.55f, a, boot);
    }
    part({-0.55f, 1.55f, -0.3f}, {0.55f, 2.85f, 0.3f}, 1.55f, 0.f, suit);
    part({-0.36f, 2.9f, -0.34f}, {0.36f, 3.6f, 0.34f}, 2.9f, 0.f, skin);
    part({-0.85f, 1.65f, -0.16f}, {-0.56f, 2.8f, 0.16f}, 2.7f, -swing, suit);
    part({0.56f, 2.3f, -0.1f}, {0.84f, 2.6f, 0.75f}, 2.45f, 0.f, suit);
    part({0.6f, 2.35f, 0.75f}, {0.8f, 2.58f, 1.55f}, 2.45f, 0.f, gun);
    paint(renderer, faces);
}

void drawViewModel(Renderer& renderer, const Camera& camera,
                   const Player& player, float kick, int width, int height) {
    std::vector<Face> faces;
    const float bobX = std::cos(player.phase) * 0.025f * player.stride;
    const float bobY = std::fabs(std::sin(player.phase)) * 0.03f * player.stride;
    // Kamera uzayinda dogrudan cizilir; genis ekranda da kosede kalir.
    const float side = 0.42f * static_cast<float>(width) / height;
    auto transform = [&](const Vec3& p) {
        return Vec3{p.x + side + bobX, p.y - 0.14f - bobY + kick * 0.25f,
                    p.z + 0.25f - kick};
    };
    addBox(faces, {-0.07f, -0.5f, 0.9f}, {0.07f, -0.36f, 1.65f},
           {44, 50, 66}, transform, camera, width, height);
    addBox(faces, {-0.04f, -0.46f, 1.65f}, {0.04f, -0.38f, 1.95f},
           {79, 227, 193}, transform, camera, width, height);
    addBox(faces, {-0.09f, -0.75f, 0.95f}, {0.09f, -0.5f, 1.15f},
           {232, 184, 144}, transform, camera, width, height);
    addBox(faces, {-0.02f, -1.0f, 0.55f}, {0.22f, -0.7f, 1.0f},
           {58, 134, 196}, transform, camera, width, height);
    paint(renderer, faces);
}
