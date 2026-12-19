#include "Modes.h"
#include "Language.h"
#include "ColorUtil.h"
#include "Palette.h"
#include "World3D.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {

constexpr float kPi = 3.14159265358979323846f;

// Respawn'larda "önceki konum yok" anlaminda kullanilan uzak nokta.
const Vec3 kNoAvoid{100000.f, 100000.f, 100000.f};

float toRadians(float degrees) {
    return degrees * kPi / 180.f;
}

float clampValue(float v, float low, float high) {
    if (high < low) {
        return low;
    }
    return std::clamp(v, low, high);
}

float distance(float ax, float ay, float bx, float by) {
    const float dx = ax - bx;
    const float dy = ay - by;
    return std::sqrt(dx * dx + dy * dy);
}

Vec3 randomPoint(const ModeContext& ctx, float minZ, float maxZ) {
    return Vec3{randomFloat(ctx.rng, -5.f, 5.f),
                randomFloat(ctx.rng, -3.f, 3.f),
                randomFloat(ctx.rng, minZ, maxZ)};
}

float distance3(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Hit sonrasi hedefin eski yerine cok yakin tekrar dogmasini engeller.
Vec3 randomPointAway(const ModeContext& ctx, float minZ, float maxZ,
                     const Vec3& from, float minDistance) {
    Vec3 point = randomPoint(ctx, minZ, maxZ);
    for (int attempt = 0;
         attempt < 24 && distance3(point, from) < minDistance; ++attempt) {
        point = randomPoint(ctx, minZ, maxZ);
    }
    return point;
}

void drawTargets(Renderer& renderer, const TargetSet3D& targets,
                 const ModeContext& ctx) {
    for (const auto& t : targets.targets()) {
        if (!t.active) {
            continue;
        }
        const Projected p = projectSphere(t.pos, t.radius, ctx.camera,
                                          ctx.w, ctx.h);
        if (p.visible && p.r > 1.f) {
            renderer.sphere(p.x, p.y, p.r, t.color);
        }
    }
}

class GridshotMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Gridshot; }
    const char* name() const override { return "GRIDSHOT"; }
    const char* description() const override {
        return "Duvar uzerindeki 3 hedef arasinda hizli flick.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        slots_.clear();
        lastAvoid_ = kNoAvoid;
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                slots_.push_back(Vec3{-3.6f + col * 3.6f,
                                      -2.2f + row * 2.2f, 12.f});
            }
        }
        const int count = std::max(1, ctx.cfg.getInt("grid_targets", 3));
        for (int i = 0; i < count; ++i) {
            spawnTarget(ctx);
        }
    }

    void update(ModeContext& ctx) override {
        if (!ctx.fire) {
            return;
        }
        const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
        if (hit >= 0) {
            const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
            ctx.stats.registerHit(reaction, 100);
            lastAvoid_ = targets_.at(hit).pos;
            targets_.removeAt(hit);
            spawnTarget(ctx);
        } else {
            ctx.stats.registerMiss();
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        std::vector<int> free;
        for (size_t i = 0; i < slots_.size(); ++i) {
            bool occupied = false;
            for (const auto& t : targets_.targets()) {
                const float dx = t.pos.x - slots_[i].x;
                const float dy = t.pos.y - slots_[i].y;
                const float dz = t.pos.z - slots_[i].z;
                if (t.active && dx * dx + dy * dy + dz * dz < 1.f) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied) {
                free.push_back(static_cast<int>(i));
            }
        }
        if (free.empty()) {
            for (size_t i = 0; i < slots_.size(); ++i) {
                free.push_back(static_cast<int>(i));
            }
        }
        // Vurulan yuva ve hemen yanindakiler yerine uzaktaki bir yuvayi sec.
        std::vector<int> candidates;
        for (int index : free) {
            if (distance3(slots_[index], lastAvoid_) >= 4.5f) {
                candidates.push_back(index);
            }
        }
        int slot = 0;
        if (!candidates.empty()) {
            slot = candidates[randomInt(
                ctx.rng, 0, static_cast<int>(candidates.size()) - 1)];
        } else {
            float best = -1.f;
            for (int index : free) {
                const float d = distance3(slots_[index], lastAvoid_);
                if (d > best) {
                    best = d;
                    slot = index;
                }
            }
        }
        lastAvoid_ = slots_[slot];
        const float radius = ctx.cfg.getFloat("target_size", 22.f) / 22.f * 0.95f;
        targets_.spawn(slots_[slot], radius, ctx.elapsed, Vec3{}, 0.f,
                       configColor(ctx.cfg, "color_target", kColorRed));
    }

    TargetSet3D targets_;
    std::vector<Vec3> slots_;
    Vec3 lastAvoid_ = kNoAvoid;
};

class SpotshotMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Spotshot; }
    const char* name() const override { return "SPOTSHOT"; }
    const char* description() const override {
        return "Belirip kaybolan tek hedef. Saf reaksiyon.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        cooldown_ = 0.f;
        lastAvoid_ = kNoAvoid;
        spawnTarget(ctx);
    }

    void update(ModeContext& ctx) override {
        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
                ctx.stats.registerHit(reaction, 120);
                lastAvoid_ = targets_.at(hit).pos;
                targets_.removeAt(hit);
                cooldown_ = ctx.cfg.getFloat("spot_delay", 0.12f);
            } else {
                ctx.stats.registerMiss();
            }
        }
        if (cooldown_ > 0.f) {
            cooldown_ -= ctx.dt;
            if (cooldown_ <= 0.f && targets_.activeCount() == 0) {
                spawnTarget(ctx);
            }
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float radius = ctx.cfg.getFloat("target_size", 22.f) / 22.f * 1.15f;
        const Vec3 point = randomPointAway(ctx, 9.f, 17.f, lastAvoid_, 6.f);
        lastAvoid_ = point;
        targets_.spawn(point, radius, ctx.elapsed, Vec3{}, 0.f,
                       configColor(ctx.cfg, "color_target", kColorRed));
    }

    TargetSet3D targets_;
    float cooldown_ = 0.f;
    Vec3 lastAvoid_ = kNoAvoid;
};

class TrackingMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Tracking; }
    const char* name() const override { return "TRACKING"; }
    const char* description() const override {
        return "3 eksende kayan hedefi sol tusla takip et.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        targets_.spawn(Vec3{0.f, 0.f, 12.f}, radius(ctx), ctx.elapsed, Vec3{},
                       0.f, configColor(ctx.cfg, "color_target", kColorRed));
    }

    void update(ModeContext& ctx) override {
        if (targets_.activeCount() == 0) {
            reset(ctx);
        }
        const float speed = ctx.cfg.getFloat("tracking_speed", 1.f);
        const float t = ctx.elapsed * speed;
        Target3D& target = targets_.at(0);
        target.pos = Vec3{3.6f * std::sin(t * 0.83f),
                          2.2f * std::sin(t * 1.27f + 0.9f),
                          12.f + 2.f * std::sin(t * 0.61f)};
        target.radius = radius(ctx);

        const Projected p = projectSphere(target.pos, target.radius,
                                          ctx.camera, ctx.w, ctx.h);
        const bool onTarget = ctx.fireHeld && p.visible &&
                              distance(ctx.w * 0.5f, ctx.h * 0.5f, p.x, p.y)
                                  <= p.r;
        if (onTarget) {
            ctx.stats.onTargetTime += ctx.dt;
            ctx.stats.score += static_cast<int>(ctx.dt * 120.f);
            target.color = configColor(ctx.cfg, "color_tracking", kColorCyan);
        } else {
            target.color = configColor(ctx.cfg, "color_target", kColorRed);
        }
        ctx.stats.totalActiveTime += ctx.dt;
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
        const float ratio = ctx.stats.totalActiveTime > 0.f
                                ? ctx.stats.onTargetTime / ctx.stats.totalActiveTime
                                : 0.f;
        renderer.text(ctx.w / 2, ctx.h - 76,
                      tr(ctx.cfg, "SOL TUSU BASILI TUT - HEDEFI TAKIP ET", "HOLD LEFT CLICK - TRACK THE TARGET", "MANTÉN PULSADO EL CLIC IZQUIERDO - SIGUE EL OBJETIVO"),
                      Palette::sub(), 13, false, true);
        renderer.bar(ctx.w / 2 - 150, ctx.h - 50, 300, 10, ratio, kColorCyan);
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), tr(ctx.cfg, "HEDEFTE %.0f%%", "%.0f%% ON TARGET", "%.0f%% EN EL OBJETIVO"), ratio * 100.f);
        renderer.textMono(ctx.w / 2, ctx.h - 32, buffer, Palette::text(), 12,
                          true, true);
    }

private:
    static float radius(const ModeContext& ctx) {
        return ctx.cfg.getFloat("target_size", 22.f) / 22.f * 1.7f;
    }

    TargetSet3D targets_;
};

class StrafingMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Strafing; }
    const char* name() const override { return "STRAFING"; }
    const char* description() const override {
        return "Yatay seken hedefler. Takip + flick.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        lastAvoid_ = kNoAvoid;
        const int count = std::max(1, ctx.cfg.getInt("strafe_targets", 3));
        for (int i = 0; i < count; ++i) {
            spawnTarget(ctx);
        }
    }

    void update(ModeContext& ctx) override {
        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
                ctx.stats.registerHit(reaction, 140);
                lastAvoid_ = targets_.at(hit).pos;
                targets_.removeAt(hit);
                spawnTarget(ctx);
            } else {
                ctx.stats.registerMiss();
            }
        }
        targets_.update(ctx.dt, WorldBounds{});
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float speed = ctx.cfg.getFloat("strafe_speed", 260.f) / 30.f *
                            randomFloat(ctx.rng, 0.85f, 1.15f);
        const float vx = ctx.rng() % 2 == 0 ? speed : -speed;
        const float radius = ctx.cfg.getFloat("target_size", 22.f) / 22.f * 0.85f;
        const Vec3 point = randomPointAway(ctx, 12.f, 12.f, lastAvoid_, 4.5f);
        lastAvoid_ = point;
        targets_.spawn(point, radius, ctx.elapsed, Vec3{vx, 0.f, 0.f}, 0.f,
                       configColor(ctx.cfg, "color_secondary", kColorOrange));
    }

    TargetSet3D targets_;
    Vec3 lastAvoid_ = kNoAvoid;
};

class PrecisionMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Precision; }
    const char* name() const override { return "PRECISION"; }
    const char* description() const override {
        return "Uzak ve kucuk hedefler. Mikro hassasiyet.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        lastAvoid_ = kNoAvoid;
        for (int i = 0; i < 2; ++i) {
            spawnTarget(ctx);
        }
    }

    void update(ModeContext& ctx) override {
        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
                ctx.stats.registerHit(reaction, 250);
                lastAvoid_ = targets_.at(hit).pos;
                targets_.removeAt(hit);
                spawnTarget(ctx);
            } else {
                ctx.stats.registerMiss();
            }
        }
        targets_.update(ctx.dt, WorldBounds{});
        while (targets_.activeCount() < 2) {
            spawnTarget(ctx);
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float radius = ctx.cfg.getFloat("precision_size", 11.f) / 11.f * 0.55f;
        const Vec3 point = randomPointAway(ctx, 18.f, 26.f, lastAvoid_, 6.f);
        lastAvoid_ = point;
        targets_.spawn(point, radius, ctx.elapsed,
                       Vec3{randomFloat(ctx.rng, -0.6f, 0.6f),
                            randomFloat(ctx.rng, -0.4f, 0.4f), 0.f},
                       5.f, configColor(ctx.cfg, "color_precision", kColorViolet));
    }

    TargetSet3D targets_;
    Vec3 lastAvoid_ = kNoAvoid;
};

class SwitchMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Switch; }
    const char* name() const override { return "SWITCH"; }
    const char* description() const override {
        return "Birincil -> ikincil renk sirayla vur. Hedef degistirme.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        const float radius = ctx.cfg.getFloat("switch_size", 20.f) / 20.f * 0.95f;
        targets_.spawn(randomPoint(ctx, 11.f, 13.f), radius, ctx.elapsed,
                       Vec3{}, 0.f,
                       configColor(ctx.cfg, "color_target", kColorRed));
        targets_.spawn(randomPoint(ctx, 11.f, 13.f), radius, ctx.elapsed,
                       Vec3{}, 0.f,
                       configColor(ctx.cfg, "color_secondary", kColorOrange));
        next_ = 0;
    }

    void update(ModeContext& ctx) override {
        if (!ctx.fire) {
            return;
        }
        const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
        if (hit == next_ && hit >= 0) {
            const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
            ctx.stats.registerHit(reaction, 160);
            respawn(hit, ctx);
            next_ = 1 - next_;
        } else {
            ctx.stats.registerMiss();
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
        renderer.text(ctx.w / 2, 84, "SIRADAKI", Palette::dim(), 11, true, true);
        renderer.fillRect(ctx.w / 2 - 7, 102, 14, 14,
                          next_ == 0
                              ? configColor(ctx.cfg, "color_target", kColorRed)
                              : configColor(ctx.cfg, "color_secondary", kColorOrange));
    }

private:
    void respawn(int index, const ModeContext& ctx) {
        Target3D& t = targets_.at(index);
        const Vec3 oldPos = t.pos;
        const Vec3 otherPos = targets_.at(1 - index).pos;
        Vec3 point = randomPoint(ctx, 11.f, 13.f);
        for (int attempt = 0;
             attempt < 24 &&
             (distance3(point, oldPos) < 4.f || distance3(point, otherPos) < 4.f);
             ++attempt) {
            point = randomPoint(ctx, 11.f, 13.f);
        }
        t.pos = point;
        t.radius = ctx.cfg.getFloat("switch_size", 20.f) / 20.f * 0.95f;
        t.bornAt = ctx.elapsed;
        t.age = 0.f;
        t.active = true;
        t.color = index == 0
                      ? configColor(ctx.cfg, "color_target", kColorRed)
                      : configColor(ctx.cfg, "color_secondary", kColorOrange);
    }

    TargetSet3D targets_;
    int next_ = 0;
};

class FlickMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Flick; }
    const char* name() const override { return "FLICK"; }
    const char* description() const override {
        return "Kamera merkezine gore rastgele acilarda hedefler.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        lastAvoid_ = kNoAvoid;
        spawnTarget(ctx);
    }

    void update(ModeContext& ctx) override {
        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
                ctx.stats.registerHit(reaction, 180);
                lastAvoid_ = targets_.at(hit).pos;
                targets_.removeAt(hit);
                spawnTarget(ctx);
            } else {
                ctx.stats.registerMiss();
            }
        }
        targets_.update(ctx.dt, WorldBounds{});
        if (targets_.activeCount() == 0) {
            if (!ctx.fire) {
                ctx.stats.registerMiss();
            }
            spawnTarget(ctx);
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float spread = std::max(0.12f, ctx.cfg.getFloat("flick_distance", 0.42f));
        const float distance = 11.f;
        Vec3 world{};
        for (int attempt = 0; attempt < 24; ++attempt) {
            const float angle = randomFloat(ctx.rng, 0.f, 2.f * kPi);
            const float magnitude = randomFloat(ctx.rng, 0.16f, spread);
            world = cameraOffsetToWorld(
                ctx.camera,
                std::tan(magnitude * std::cos(angle)) * distance,
                std::tan(magnitude * std::sin(angle)) * distance,
                distance);
            if (distance3(world, lastAvoid_) >= 3.5f) {
                break;
            }
        }
        lastAvoid_ = world;
        targets_.spawn(world,
                       ctx.cfg.getFloat("flick_size", 18.f) / 18.f * 0.8f,
                       ctx.elapsed, Vec3{}, ctx.cfg.getFloat("flick_life", 1.4f),
                        configColor(ctx.cfg, "color_target", kColorRed));
    }

    TargetSet3D targets_;
    Vec3 lastAvoid_ = kNoAvoid;
};

class ReflexMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Reflex; }
    const char* name() const override { return "REFLEX"; }
    const char* description() const override {
        return "Kisa omurlu coklu hedef. Ne kadar hizli vurursan o kadar bonus.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        lastAvoid_ = kNoAvoid;
        const int count = std::max(1, ctx.cfg.getInt("reflex_count", 4));
        for (int i = 0; i < count; ++i) {
            spawnTarget(ctx);
        }
    }

    void update(ModeContext& ctx) override {
        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const Target3D& shot = targets_.at(hit);
                const float reaction = ctx.elapsed - shot.bornAt;
                const int speedBonus = static_cast<int>(
                    std::max(0.f, shot.life - shot.age) * 80.f);
                ctx.stats.registerHit(reaction, 130 + speedBonus);
                lastAvoid_ = targets_.at(hit).pos;
                targets_.removeAt(hit);
            } else {
                ctx.stats.registerMiss();
            }
        }

        const int before = targets_.activeCount();
        targets_.update(ctx.dt, WorldBounds{});
        const int after = targets_.activeCount();
        for (int i = after; i < before; ++i) {
            ctx.stats.registerMiss();
        }
        const int count = std::max(1, ctx.cfg.getInt("reflex_count", 4));
        while (targets_.activeCount() < count) {
            spawnTarget(ctx);
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float radius = ctx.cfg.getFloat("target_size", 22.f) / 22.f * 0.75f;
        const float life = ctx.cfg.getFloat("reflex_life", 0.9f) *
                           randomFloat(ctx.rng, 0.8f, 1.3f);
        const Vec3 point = randomPointAway(ctx, 9.f, 16.f, lastAvoid_, 4.f);
        lastAvoid_ = point;
        targets_.spawn(point, radius, ctx.elapsed, Vec3{}, life,
                       configColor(ctx.cfg, "color_target", kColorRed));
    }

    TargetSet3D targets_;
    Vec3 lastAvoid_ = kNoAvoid;
};

class EvolveMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Evolve; }
    const char* name() const override { return "EVOLVE"; }
    const char* description() const override {
        return "Her isabetle kuculup hizlanir. Kacirinca sifirlanir.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        lastAvoid_ = kNoAvoid;
        level_ = 0;
        spawnTarget(ctx);
    }

    void update(ModeContext& ctx) override {
        targets_.update(ctx.dt, WorldBounds{});
        if (!ctx.fire) {
            return;
        }
        const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
        if (hit >= 0) {
            const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
            ctx.stats.registerHit(reaction, 150);
            ++level_;
            lastAvoid_ = targets_.at(hit).pos;
            targets_.removeAt(hit);
            spawnTarget(ctx);
        } else {
            ctx.stats.registerMiss();
            level_ = 0;
            if (targets_.activeCount() > 0) {
                lastAvoid_ = targets_.at(0).pos;
            }
            targets_.clear();
            spawnTarget(ctx);
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), tr(ctx.cfg, "SEVIYE %d", "LEVEL %d", "NIVEL %d"), level_ + 1);
        renderer.textMono(ctx.w / 2, 88, buffer, Palette::gold(), 15, true, true);
    }

private:
    void spawnTarget(const ModeContext& ctx) {
        const float radius = std::max(0.22f,
                                      0.95f * std::pow(0.9f, static_cast<float>(level_)));
        const float speed = ctx.cfg.getFloat("evolve_speed", 1.5f) *
                            std::pow(1.12f, static_cast<float>(level_));
        const float angle = randomFloat(ctx.rng, 0.f, 2.f * kPi);
        const Vec3 velocity{std::cos(angle) * speed,
                            std::sin(angle) * speed * 0.7f, 0.f};
        const Vec3 point = randomPointAway(ctx, 10.f, 14.f, lastAvoid_, 5.f);
        lastAvoid_ = point;
        targets_.spawn(point, radius, ctx.elapsed, velocity, 0.f,
                       configColor(ctx.cfg, "color_target", kColorRed));
    }

    TargetSet3D targets_;
    int level_ = 0;
    Vec3 lastAvoid_ = kNoAvoid;
};

class OrbitMode final : public Mode {
public:
    ModeID id() const override { return ModeID::Orbit; }
    const char* name() const override { return "ORBIT"; }
    const char* description() const override {
        return "Etrafinda donen hedefi yakalamak icin kamerayi cevir.";
    }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        angle_ = randomFloat(ctx.rng, 0.f, 2.f * kPi);
        targets_.spawn(Vec3{}, 0.95f, ctx.elapsed);
    }

    void update(ModeContext& ctx) override {
        angle_ += ctx.cfg.getFloat("orbit_speed", 0.6f) * ctx.dt;
        const float radius = ctx.cfg.getFloat("orbit_radius", 9.f);
        Target3D& target = targets_.at(0);
        target.pos = Vec3{radius * std::sin(angle_),
                          1.2f * std::sin(angle_ * 2.f),
                          radius * std::cos(angle_)};
        target.radius = 0.95f;
        target.color = configColor(ctx.cfg, "color_target", kColorRed);

        if (ctx.fire) {
            const int hit = targets_.hitTest(ctx.camera, ctx.w, ctx.h);
            if (hit >= 0) {
                const float reaction = ctx.elapsed - targets_.at(hit).bornAt;
                ctx.stats.registerHit(reaction, 200);
                const float previous = angle_;
                angle_ = randomFloat(ctx.rng, 0.f, 2.f * kPi);
                for (int attempt = 0; attempt < 24; ++attempt) {
                    float delta = std::fabs(angle_ - previous);
                    delta = std::min(delta, 2.f * kPi - delta);
                    if (delta >= 0.8f) {
                        break;
                    }
                    angle_ = randomFloat(ctx.rng, 0.f, 2.f * kPi);
                }
                targets_.at(hit).bornAt = ctx.elapsed;
            } else {
                ctx.stats.registerMiss();
            }
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        drawTargets(renderer, targets_, ctx);
        renderer.text(ctx.w / 2, ctx.h - 70,
                      tr(ctx.cfg, "HEDEF YORUNGEDE - KAMERAYI CEVIR", "TARGET IN ORBIT - TURN THE CAMERA", "OBJETIVO EN ÓRBITA - GIRA LA CÁMARA"), Palette::sub(),
                      12, false, true);
    }

private:
    TargetSet3D targets_;
    float angle_ = 0.f;
};


// ---- Yurume modlari -------------------------------------------------------

// Kamera ile hedef arasinda engel var mi (dogru parcasi - kutu testi).
bool lineOfSight(const Vec3& a, const Vec3& b,
                 const std::vector<Crate>& crates) {
    const float origin[3] = {a.x, a.y, a.z};
    const float dir[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
    for (const Crate& c : crates) {
        const float lo[3] = {c.x - c.half, kFloorY, c.z - c.half};
        const float hi[3] = {c.x + c.half, kFloorY + c.height, c.z + c.half};
        float enter = 0.f, leave = 1.f;
        for (int i = 0; i < 3 && enter <= leave; ++i) {
            if (std::fabs(dir[i]) < 1e-6f) {
                if (origin[i] < lo[i] || origin[i] > hi[i]) {
                    leave = -1.f;
                }
                continue;
            }
            float t0 = (lo[i] - origin[i]) / dir[i];
            float t1 = (hi[i] - origin[i]) / dir[i];
            if (t0 > t1) {
                std::swap(t0, t1);
            }
            enter = std::max(enter, t0);
            leave = std::min(leave, t1);
        }
        if (enter <= leave) {
            return false;
        }
    }
    return true;
}

float flatDistance(const Vec3& a, const Vec3& b) {
    return distance(a.x, a.z, b.x, b.z);
}

class WalkMode : public Mode {
public:
    explicit WalkMode(ModeID id) : id_(id) {}
    ModeID id() const override { return id_; }
    const char* name() const override { return modeName(id_); }
    const char* description() const override { return modeDescription(id_); }

    void reset(const ModeContext& ctx) override {
        targets_.clear();
        zoneHits_ = 0;
        zoneX_ = 0.f;
        zoneZ_ = 8.f;
        const int count = id_ == ModeID::Hunter ? 5
                          : id_ == ModeID::Cover ? 4 : 3;
        for (int i = 0; i < count; ++i) {
            spawnTarget(ctx);
        }
    }

    void update(ModeContext& ctx) override {
        if (id_ == ModeID::Chase) {
            chase(ctx);
        }
        if (!ctx.fire) {
            return;
        }
        const int hit = aimed(ctx);
        const bool allowed =
            hit >= 0 &&
            (id_ != ModeID::Approach ||
             flatDistance(ctx.body, targets_.at(hit).pos) <= kRange) &&
            (id_ != ModeID::Zone || inZone(ctx));
        if (!allowed) {
            ctx.stats.registerMiss();
            return;
        }
        ctx.stats.registerHit(ctx.elapsed - targets_.at(hit).bornAt, 150);
        targets_.removeAt(hit);
        spawnTarget(ctx);
        if (id_ == ModeID::Zone && ++zoneHits_ % 3 == 0) {
            zoneX_ = randomFloat(ctx.rng, -8.f, 8.f);
            zoneZ_ = randomFloat(ctx.rng, -6.f, 14.f);
        }
    }

    void draw(Renderer& renderer, const ModeContext& ctx) const override {
        if (id_ == ModeID::Zone) {
            drawFloorRing(renderer, ctx.camera, zoneX_, zoneZ_, kZoneRadius,
                          inZone(ctx) ? kColorCyan : kColorOrange, ctx.w, ctx.h);
        }
        std::vector<Target3D> shown = targets_.targets();
        const char* hint = tr(ctx.cfg, "ETRAFINI TARA - HEDEFLER HER YONDE", "SCAN AROUND - TARGETS ARE EVERYWHERE", "ESCANE A TU ALREDEDOR - OBJETIVOS EN TODAS PARTES");
        if (id_ == ModeID::Approach) {
            hint = tr(ctx.cfg, "GRI HEDEF UZAKTA - YAKLASINCA VURABILIRSIN", "GRAY TARGET IS FAR - MOVE CLOSER TO HIT", "OBJETIVO GRIS LEJANO - ACÉRCATE PARA GOLPEARLO");
            for (Target3D& t : shown) {
                if (flatDistance(ctx.body, t.pos) > kRange) {
                    t.color = Color{120, 128, 148};
                }
            }
        } else if (id_ == ModeID::Chase) {
            hint = tr(ctx.cfg, "HEDEFLER PESINDE - DEGMEDEN VUR, GERI CEKIL", "TARGETS ARE CHASING - HIT AND BACK AWAY", "OBJETIVOS TE PERSIGUEN - GOLPEA Y RETROCEDE");
        } else if (id_ == ModeID::Cover) {
            hint = tr(ctx.cfg, "SUTUNLARIN ARKASINA BAK", "CHECK BEHIND THE PILLARS", "MIRA DETRÁS DE LOS PILARES");
        } else if (id_ == ModeID::Zone) {
            hint = inZone(ctx) ? tr(ctx.cfg, "BOLGEDESIN - ATES ET", "YOU ARE IN THE ZONE - FIRE", "ESTÁS EN LA ZONA - DISPARA")
                               : tr(ctx.cfg, "HALKANIN ICINE GIR", "ENTER THE RING", "ENTRA EN EL ANILLO");
        }
        drawScene(renderer, ctx.camera, levelCrates(id_), shown, ctx.w, ctx.h);
        renderer.text(ctx.w / 2, 130, hint, Palette::text(), 13, true, true);
    }

private:
    static constexpr float kRange = 9.f;
    static constexpr float kZoneRadius = 2.6f;

    bool inZone(const ModeContext& ctx) const {
        return distance(ctx.body.x, ctx.body.z, zoneX_, zoneZ_) <= kZoneRadius;
    }

    // Nisangahtaki, engelle kapanmamis en yakin hedef.
    int aimed(const ModeContext& ctx) const {
        int best = -1;
        float bestDepth = 1e9f;
        const auto& items = targets_.targets();
        for (size_t i = 0; i < items.size(); ++i) {
            const Projected p = projectSphere(items[i].pos, items[i].radius,
                                              ctx.camera, ctx.w, ctx.h);
            if (p.visible && p.depth < bestDepth &&
                distance(ctx.w * 0.5f, ctx.h * 0.5f, p.x, p.y) <= p.r + 1.f &&
                lineOfSight(ctx.camera.position, items[i].pos,
                            levelCrates(id_))) {
                best = static_cast<int>(i);
                bestDepth = p.depth;
            }
        }
        return best;
    }

    void chase(ModeContext& ctx) {
        for (size_t i = 0; i < targets_.targets().size(); ++i) {
            Target3D& t = targets_.at(static_cast<int>(i));
            const float d = flatDistance(t.pos, ctx.body);
            if (d < 1.2f) {
                ctx.stats.registerMiss();
                targets_.removeAt(static_cast<int>(i));
                spawnTarget(ctx);
                return;
            }
            const float step = 2.6f * ctx.dt / d;
            t.pos.x += (ctx.body.x - t.pos.x) * step;
            t.pos.z += (ctx.body.z - t.pos.z) * step;
            t.pos.y += (ctx.body.y - 0.8f - t.pos.y) * ctx.dt;
        }
    }

    void spawnTarget(const ModeContext& ctx) {
        Vec3 point{};
        for (int attempt = 0; attempt < 40; ++attempt) {
            if (id_ == ModeID::Cover) {
                // Rastgele bir sutunun oyuncuya gore arkasi.
                const auto& pillars = levelCrates(id_);
                const Crate& c = pillars[static_cast<size_t>(randomInt(
                    ctx.rng, 0, static_cast<int>(pillars.size()) - 1))];
                const float dx = c.x - ctx.body.x, dz = c.z - ctx.body.z;
                const float len = std::max(0.1f, std::sqrt(dx * dx + dz * dz));
                point = Vec3{c.x + dx / len * 2.4f,
                             randomFloat(ctx.rng, -2.2f, -0.4f),
                             c.z + dz / len * 2.4f};
            } else {
                point = Vec3{randomFloat(ctx.rng, -13.f, 13.f),
                             randomFloat(ctx.rng, -2.2f, 0.4f),
                             randomFloat(ctx.rng, -13.f, 25.f)};
            }
            const float minDistance = id_ == ModeID::Cover ? 5.f : 9.f;
            bool free = std::fabs(point.x) < 14.f && point.z > -15.f &&
                        point.z < 27.f &&
                        flatDistance(point, ctx.body) >= minDistance;
            for (const Crate& c : levelCrates(id_)) {
                free = free && !(std::fabs(point.x - c.x) < c.half + 0.8f &&
                                 std::fabs(point.z - c.z) < c.half + 0.8f);
            }
            for (const Target3D& other : targets_.targets()) {
                free = free && flatDistance(point, other.pos) >= 3.f;
            }
            if (free) {
                break;
            }
        }
        targets_.spawn(point, 0.75f, ctx.elapsed, Vec3{}, 0.f,
                       configColor(ctx.cfg, "color_target", kColorRed));
    }

    ModeID id_;
    TargetSet3D targets_;
    int zoneHits_ = 0;
    float zoneX_ = 0.f, zoneZ_ = 8.f;
};

}  // namespace

Projected projectSphere(const Vec3& pos, float radius, const Camera& camera,
                        int width, int height) {
    const float cy = std::cos(camera.yaw);
    const float sy = std::sin(camera.yaw);
    const float cp = std::cos(camera.pitch);
    const float sp = std::sin(camera.pitch);

    const float px = pos.x - camera.position.x;
    const float py = pos.y - camera.position.y;
    const float pz = pos.z - camera.position.z;
    const float x1 = px * cy - pz * sy;
    const float z1 = px * sy + pz * cy;
    const float y2 = py * cp + z1 * sp;
    const float z2 = -py * sp + z1 * cp;
    if (z2 <= 0.15f) {
        return Projected{};
    }

    const float focal = (height * 0.5f) /
                        std::tan(toRadians(camera.fov) * 0.5f);
    Projected result;
    result.visible = true;
    result.depth = z2;
    result.x = width * 0.5f + (x1 / z2) * focal;
    result.y = height * 0.5f - (y2 / z2) * focal;
    result.r = (radius / z2) * focal;
    return result;
}

Vec3 cameraOffsetToWorld(const Camera& camera, float x, float y, float z) {
    const float cp = std::cos(camera.pitch);
    const float sp = std::sin(camera.pitch);
    const float y1 = y * cp - z * sp;
    const float z1 = y * sp + z * cp;
    const float cy = std::cos(camera.yaw);
    const float sy = std::sin(camera.yaw);
    return Vec3{camera.position.x + x * cy + z1 * sy,
                camera.position.y + y1,
                camera.position.z - x * sy + z1 * cy};
}

Vec3 cameraForward(const Camera& camera) {
    return Vec3{std::sin(camera.yaw), 0.f, std::cos(camera.yaw)};
}

Vec3 cameraRight(const Camera& camera) {
    return Vec3{std::cos(camera.yaw), 0.f, -std::sin(camera.yaw)};
}

void drawProp(Renderer& renderer, const PropModel& model, Vec3 position,
              Vec3 scale, float yaw, const Camera& camera, Color color,
              int width, int height) {
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    std::vector<Projected> projected(model.vertices.size());
    for (size_t i = 0; i < model.vertices.size(); ++i) {
        const PropVertex& v = model.vertices[i];
        const float lx = v.x * cy - v.z * sy;
        const float lz = v.x * sy + v.z * cy;
        const Vec3 world{position.x + lx * scale.x,
                         position.y + v.y * scale.y,
                         position.z + lz * scale.z};
        projected[i] = projectSphere(world, 0.f, camera, width, height);
    }
    for (const PropEdge& edge : model.edges) {
        if (edge.a < 0 || edge.b < 0 ||
            edge.a >= static_cast<int>(projected.size()) ||
            edge.b >= static_cast<int>(projected.size())) {
            continue;
        }
        const Projected& a = projected[static_cast<size_t>(edge.a)];
        const Projected& b = projected[static_cast<size_t>(edge.b)];
        if (!a.visible || !b.visible) {
            continue;
        }
        renderer.line(static_cast<int>(a.x), static_cast<int>(a.y),
                      static_cast<int>(b.x), static_cast<int>(b.y), color, 1);
    }
}

void drawEnvironmentProps(Renderer& renderer, const Camera& camera,
                          const Config& config, int width, int height) {
    const std::vector<PropModel>& models = propLibrary();
    if (models.empty()) {
        return;
    }
    const Color base = Renderer::shade(
        configColor(config, "color_world", Palette::border()), 1.35f);
    const float brightness = config.getFloat("world_brightness", 1.f);
    const Color color = Renderer::shade(base, brightness);
    drawProp(renderer, models[0], Vec3{-7.f, -3.6f, 15.f},
             Vec3{2.4f, 7.f, 2.f}, 0.2f, camera, color, width, height);
    drawProp(renderer, models[0], Vec3{7.5f, -3.6f, 19.f},
             Vec3{2.8f, 7.5f, 2.f}, -0.35f, camera, color, width, height);
    if (models.size() > 1) {
        drawProp(renderer, models[1], Vec3{-8.5f, -3.6f, 22.f},
                 Vec3{3.f, 8.f, 3.f}, 0.8f, camera, color, width, height);
    }
    if (models.size() > 2) {
        drawProp(renderer, models[2], Vec3{8.5f, -3.6f, 24.f},
                 Vec3{7.f, 5.5f, 2.f}, -0.4f, camera, color, width, height);
    }
}

float randomFloat(std::mt19937& rng, float low, float high) {
    if (high < low) {
        std::swap(low, high);
    }
    std::uniform_real_distribution<float> dist(low, high);
    return dist(rng);
}

int randomInt(std::mt19937& rng, int low, int high) {
    if (high < low) {
        std::swap(low, high);
    }
    std::uniform_int_distribution<int> dist(low, high);
    return dist(rng);
}

Color configColor(const Config& config, const char* key, Color fallback) {
    return ColorUtil::parse(config.getString(key, ColorUtil::toString(fallback)),
                            fallback);
}

void TargetSet3D::clear() {
    items_.clear();
}

int TargetSet3D::spawn(Vec3 pos, float radius, float bornAt, Vec3 vel,
                       float life, Color color) {
    Target3D target;
    target.pos = pos;
    target.vel = vel;
    target.radius = radius;
    target.life = life;
    target.bornAt = bornAt;
    target.active = true;
    target.color = color;
    target.id = nextId_++;
    items_.push_back(target);
    return static_cast<int>(items_.size()) - 1;
}

void TargetSet3D::update(float dt, const WorldBounds& bounds) {
    for (auto& t : items_) {
        if (!t.active) {
            continue;
        }
        t.pos.x += t.vel.x * dt;
        t.pos.y += t.vel.y * dt;
        t.pos.z += t.vel.z * dt;

        if (t.pos.x < -bounds.halfX) {
            t.pos.x = -bounds.halfX;
            t.vel.x = std::abs(t.vel.x);
        } else if (t.pos.x > bounds.halfX) {
            t.pos.x = bounds.halfX;
            t.vel.x = -std::abs(t.vel.x);
        }
        if (t.pos.y < -bounds.halfY) {
            t.pos.y = -bounds.halfY;
            t.vel.y = std::abs(t.vel.y);
        } else if (t.pos.y > bounds.halfY) {
            t.pos.y = bounds.halfY;
            t.vel.y = -std::abs(t.vel.y);
        }
        t.pos.z = clampValue(t.pos.z, bounds.minZ, bounds.maxZ);

        if (t.life > 0.f) {
            t.age += dt;
            if (t.age >= t.life) {
                t.active = false;
            }
        }
    }
}

int TargetSet3D::hitTest(const Camera& camera, int width, int height) const {
    const float cx = width * 0.5f;
    const float cy = height * 0.5f;
    for (int i = static_cast<int>(items_.size()) - 1; i >= 0; --i) {
        const auto& t = items_[static_cast<size_t>(i)];
        if (!t.active) {
            continue;
        }
        const Projected p = projectSphere(t.pos, t.radius, camera, width, height);
        if (p.visible && distance(cx, cy, p.x, p.y) <= p.r + 1.f) {
            return i;
        }
    }
    return -1;
}

void TargetSet3D::removeAt(int index) {
    if (index >= 0 && index < static_cast<int>(items_.size())) {
        items_.erase(items_.begin() + index);
    }
}

int TargetSet3D::activeCount() const {
    int count = 0;
    for (const auto& t : items_) {
        if (t.active) {
            ++count;
        }
    }
    return count;
}

std::unique_ptr<Mode> createMode(ModeID id) {
    switch (id) {
        case ModeID::Gridshot: return std::make_unique<GridshotMode>();
        case ModeID::Spotshot: return std::make_unique<SpotshotMode>();
        case ModeID::Tracking: return std::make_unique<TrackingMode>();
        case ModeID::Strafing: return std::make_unique<StrafingMode>();
        case ModeID::Precision: return std::make_unique<PrecisionMode>();
        case ModeID::Switch: return std::make_unique<SwitchMode>();
        case ModeID::Flick: return std::make_unique<FlickMode>();
        case ModeID::Reflex: return std::make_unique<ReflexMode>();
        case ModeID::Evolve: return std::make_unique<EvolveMode>();
        case ModeID::Orbit: return std::make_unique<OrbitMode>();
        case ModeID::Hunter: return std::make_unique<WalkMode>(id);
        case ModeID::Approach: return std::make_unique<WalkMode>(id);
        case ModeID::Chase: return std::make_unique<WalkMode>(id);
        case ModeID::Cover: return std::make_unique<WalkMode>(id);
        case ModeID::Zone: return std::make_unique<WalkMode>(id);
        default: return nullptr;
    }
}

const char* modeName(ModeID id) {
    switch (id) {
        case ModeID::Gridshot: return "GRIDSHOT";
        case ModeID::Spotshot: return "SPOTSHOT";
        case ModeID::Tracking: return "TRACKING";
        case ModeID::Strafing: return "STRAFING";
        case ModeID::Precision: return "PRECISION";
        case ModeID::Switch: return "SWITCH";
        case ModeID::Flick: return "FLICK";
        case ModeID::Reflex: return "REFLEX";
        case ModeID::Evolve: return "EVOLVE";
        case ModeID::Orbit: return "ORBIT";
        case ModeID::Hunter: return "AVCI";
        case ModeID::Approach: return "YAKLAS";
        case ModeID::Chase: return "KOVALAMACA";
        case ModeID::Cover: return "SIPER";
        case ModeID::Zone: return "BOLGE";
        default: return "?";
    }
}

const char* modeName(ModeID id, const Config& cfg) {
    if (!isEnglish(cfg) && !isSpanish(cfg)) return modeName(id);
    switch (id) {
        case ModeID::Hunter: return "HUNTER";
        case ModeID::Approach: return "APPROACH";
        case ModeID::Chase: return "CHASE";
        case ModeID::Cover: return "COVER";
        case ModeID::Zone: return "ZONE";
        default: return modeName(id);
    }
}

const char* modeDescription(ModeID id) {
    static Config defaultConfig;
    return modeDescription(id, defaultConfig);
}

const char* modeDescription(ModeID id, const Config& cfg) {
    switch (id) {
        case ModeID::Gridshot:
            return tr(cfg, "Duvar uzerindeki 3 hedef arasinda hizli flick.", "Three targets on a wall. Practice quick flicks.", "Tres objetivos en una pared. Practica flicks rápidos.");
        case ModeID::Spotshot:
            return tr(cfg, "Belirip kaybolan tek hedef. Saf reaksiyon.", "A single target appears and disappears. Pure reaction.", "Un solo objetivo aparece y desaparece. Reacción pura.");
        case ModeID::Tracking:
            return tr(cfg, "3 eksende kayan hedefi sol tusla takip et.", "Track a target moving on three axes. Hold left click.", "Sigue un objetivo que se mueve en tres ejes. Mantén clic izquierdo.");
        case ModeID::Strafing:
            return tr(cfg, "Yatay seken hedefler. Takip + flick.", "Horizontally bouncing targets. Tracking + flicks.", "Objetivos que rebotan horizontalmente. Seguimiento + flicks.");
        case ModeID::Precision:
            return tr(cfg, "Uzak ve kucuk hedefler. Mikro hassasiyet.", "Small, distant targets. Micro precision.", "Objetivos pequeños y lejanos. Micro precisión.");
        case ModeID::Switch:
            return tr(cfg, "Birincil -> ikincil renk sirayla vur. Hedef degistirme.", "Hit primary and secondary targets in order. Switch targets.", "Golpea objetivos primarios y secundarios en orden. Cambia de objetivo.");
        case ModeID::Flick:
            return tr(cfg, "Kamera merkezine gore rastgele acilarda hedefler.", "Targets appear at random angles around the camera.", "Los objetivos aparecen en ángulos aleatorios alrededor de la cámara.");
        case ModeID::Reflex:
            return tr(cfg, "Kisa omurlu coklu hedef. Ne kadar hizli vurursan o kadar bonus.", "Multiple short-lived targets. Faster hits earn more bonus.", "Múltiples objetivos de corta vida. Los impactos más rápidos dan más bonus.");
        case ModeID::Evolve:
            return tr(cfg, "Her isabetle kuculup hizlanir. Kacirinca sifirlanir.", "Shrinks and speeds up with each hit. A miss resets it.", "Se encoge y acelera con cada impacto. Un fallo lo reinicia.");
        case ModeID::Orbit:
            return tr(cfg, "Etrafinda donen hedefi yakalamak icin kamerayi cevir.", "Turn the camera to catch the target orbiting around you.", "Gira la cámara para atrapar el objetivo que orbita a tu alrededor.");
        case ModeID::Hunter: return tr(cfg, "Arenada yuru; her yondeki hedefleri bul ve vur.", "Move through the arena; find and hit targets in every direction.", "Muévete por la arena; encuentra y golpea objetivos en todas las direcciones.");
        case ModeID::Approach: return tr(cfg, "Hedefler sadece yakindan vurulur. Ilerle ve ates et.", "Targets can only be hit up close. Move forward and fire.", "Los objetivos solo se pueden golpear de cerca. Avanza y dispara.");
        case ModeID::Chase: return tr(cfg, "Pesindeki hedefleri sana degmeden durdur.", "Stop the targets chasing you before they reach you.", "Detén los objetivos que te persiguen antes de que te alcancen.");
        case ModeID::Cover: return tr(cfg, "Sutunlarin arkasina saklanan hedefleri yandan yakala.", "Catch targets hiding behind pillars from the side.", "Atrapa objetivos ocultos detrás de pilares desde el lado.");
        case ModeID::Zone: return tr(cfg, "Halkanin icine girip vur; her 3 isabette yeri degisir.", "Enter the ring and shoot; it moves after every 3 hits.", "Entra en el anillo y dispara; se mueve cada 3 impactos.");
        default:
            return "";
    }
}

const char* modeBestKey(ModeID id) {
    switch (id) {
        case ModeID::Gridshot: return "best_gridshot";
        case ModeID::Spotshot: return "best_spotshot";
        case ModeID::Tracking: return "best_tracking";
        case ModeID::Strafing: return "best_strafing";
        case ModeID::Precision: return "best_precision";
        case ModeID::Switch: return "best_switch";
        case ModeID::Flick: return "best_flick";
        case ModeID::Reflex: return "best_reflex";
        case ModeID::Evolve: return "best_evolve";
        case ModeID::Orbit: return "best_orbit";
        case ModeID::Hunter: return "best_hunter";
        case ModeID::Approach: return "best_approach";
        case ModeID::Chase: return "best_chase";
        case ModeID::Cover: return "best_cover";
        case ModeID::Zone: return "best_zone";
        default: return "best_unknown";
    }
}
