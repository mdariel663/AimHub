#include "App.h"
#include "World3D.h"
#include "Clipboard.h"
#include "ColorUtil.h"
#include "CrosshairCode.h"
#include "Language.h"
#include "Palette.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstdio>
#include <random>

namespace {

constexpr float kPi = 3.14159265358979323846f;

constexpr int kUiModeBase = 100;
constexpr int kUiMenuStart = 230;
constexpr int kUiModSliderBase = 700;
constexpr int kUiCountdown = 600;
constexpr int kUiSensX = 601;
constexpr int kUiSensY = 602;
constexpr int kUiInvertY = 603;
constexpr int kUiChPulse = 604;
constexpr int kUiHitmarker = 605;
constexpr int kUiHitmarkerSize = 606;
constexpr int kUiHitSound = 607;
constexpr int kUiHitSoundFreq = 608;
constexpr int kUiShowGrid = 609;
constexpr int kUiShowStars = 610;
constexpr int kUiShowVignette = 611;
constexpr int kUiShowScanlines = 612;
constexpr int kUiShowFps = 613;
constexpr int kUiShowTrail = 614;
constexpr int kUiWorldBrightness = 615;
constexpr int kUiShowProps = 617;
constexpr int kUiChStyle = 616;
constexpr int kUiMenuSettings = 200;
constexpr int kUiHomePlay = 210;
constexpr int kUiHomeAbout = 211;
constexpr int kUiHomeSettings = 212;
constexpr int kUiHomeExit = 213;
constexpr int kUiHomeBack = 220;
constexpr int kUiAboutBack = 221;
constexpr int kUiBack = 300;
constexpr int kUiSens = 310;
constexpr int kUiFov = 311;
constexpr int kUiDuration = 312;
constexpr int kUiChGap = 320;
constexpr int kUiChLen = 321;
constexpr int kUiChThick = 322;
constexpr int kUiChColorBase = 330;
constexpr int kUiChDot = 340;
constexpr int kUiChRing = 341;
constexpr int kUiChOutline = 342;
constexpr int kUiCopy = 350;
constexpr int kUiPaste = 351;
constexpr int kUiRandom = 352;
constexpr int kUiTargetColorBase = 400;
constexpr int kUiReset = 450;
constexpr int kUiSettingsTabBase = 460;
constexpr int kUiLanguageTurkish = 490;
constexpr int kUiLanguageEnglish = 491;
constexpr int kUiLanguageSpanish = 492;
constexpr int kUiModPageBase = 470;
constexpr int kUiMenuPageBase = 480;
constexpr int kUiRetry = 500;
constexpr int kUiNextMode = 501;
constexpr int kUiResultsMenu = 502;

const char* kModeTags[] = {
    "FLICK + CUADRÍCULA", "REACTION", "TRACKING", "STRAFE TRACK",
    "MICRO PRECISIÓN", "TARGET SWITCH", "ANGLE FLICK",
    "QUICK ACQUIRE", "RAMPING DIFFICULTY", "360 CAMERA",
    "YÜRÜ + BUL", "YAKIN MESAFE", "KAÇ + VUR", "AÇI ALMA", "POZİSYON",
};

const char* kModeTagsEn[] = {
    "FLICK + CUADRÍCULA", "REACTION", "TRACKING", "STRAFE TRACK",
    "MICRO PRECISIÓN", "TARGET SWITCH", "ANGLE FLICK",
    "QUICK ACQUIRE", "RAMPING DIFFICULTY", "360 CAMERA",
    "MOVE + FIND", "CLOSE RANGE", "DODGE + SHOOT", "TAKE ANGLES", "POSITIONING",
};

const char* kModeTagsEs[] = {
    "FLICK + CUADRÍCULA", "REACCIÓN", "SEGUIMIENTO", "SEGUIMIENTO LATERAL",
    "MICRO PRECISIÓN", "CAMBIO DE OBJETIVO", "FLICK ANGULAR",
    "ADQUISICIÓN RÁPIDA", "DIFICULTAD PROGRESIVA", "CÁMARA 360",
    "MOVER + BUSCAR", "CORTO ALCANCE", "ESQUIVAR + DISPARAR", "ÁNGULOS", "POSICIONAMIENTO",
};

const Color kModeAccent[] = {
    Color{255, 112, 112}, Color{251, 191, 36}, Color{79, 227, 193},
    Color{255, 150, 72}, Color{167, 139, 250}, Color{255, 120, 200},
    Color{88, 170, 255}, Color{80, 214, 255}, Color{132, 232, 120},
    Color{196, 170, 255},
    Color{79, 227, 193}, Color{251, 191, 36}, Color{255, 112, 112},
    Color{88, 170, 255}, Color{132, 232, 120},
};

const char* kModeDescriptions[] = {
    "Aynı anda birden fazla hedef. Merkezden hızlı geçiş ve doğruluk.",
    "Tek hedef belirip kaybolur. İlk bakışta yakalama.",
    "Hareket eden hedefi takip et, ateşi bırakma.",
    "Hedefler yana kayarken iz sür, ritmi koru.",
    "Küçük hedefler, yüksek puan. Mikro kontrol.",
    "Farklı renkli hedefler arasında doğru sırayla geç.",
    "Uzak açılara hızlı, tek hareketli geçiş.",
    "Kısa ömürlü hedefler; ne kadar hızlı vurursan o kadar bonus.",
    "Zorluk tur boyunca kademeli olarak artar.",
    "360° kamera; arkadaki hedefler için dön.",
    "Arenada yürü, her yöndeki hedefleri bul ve vur.",
    "Hedefler sadece yakından vurulur. İlerle ve ateş et.",
    "Peşindeki hedefleri sana değmeden durdur.",
    "Sütunların arkasındaki hedefleri yandan açı alarak yakala.",
    "Halkanın içine girip vur; her 3 isabette yeri değişir.",
};

const char* kModeDescriptionsEn[] = {
    "Multiple targets at once. Fast center transitions and accuracy.",
    "One target appears and disappears. Acquire it at first sight.",
    "Track the moving target without releasing fire.",
    "Track targets as they move sideways; keep your rhythm.",
    "Small targets, high scores. Micro control.",
    "Switch between differently colored targets in the right order.",
    "Quick, single-movement flicks to distant angles.",
    "Short-lived targets; faster hits earn more bonus.",
    "Difficulty increases gradually throughout the round.",
    "360° camera; turn to find targets behind you.",
    "Move through the arena and hit targets in every direction.",
    "Targets can only be hit up close. Move forward and fire.",
    "Stop the targets chasing you before they reach you.",
    "Catch targets hiding behind pillars from the side.",
    "Enter the ring and shoot; it moves after every 3 hits.",
};

const char* kModeDescriptionsEs[] = {
    "Varios objetivos a la vez. Transiciones rápidas desde el centro y precisión.",
    "Un objetivo aparece y desaparece. Captúralo a primera vista.",
    "Sigue el objetivo en movimiento sin dejar de disparar.",
    "Sigue los objetivos mientras se mueven lateralmente; mantén el ritmo.",
    "Objetivos pequeños, puntuación alta. Micro control.",
    "Cambia entre objetivos de distintos colores en el orden correcto.",
    "Flicks rápidos en un solo movimiento a ángulos lejanos.",
    "Objetivos de corta vida; los impactos más rápidos dan más bonus.",
    "La dificultad aumenta gradualmente durante la ronda.",
    "Cámara 360°; gira para encontrar objetivos detrás de ti.",
    "Muévete por la arena y golpea objetivos en todas las direcciones.",
    "Los objetivos solo se pueden golpear de cerca. Avanza y dispara.",
    "Detén los objetivos que te persiguen antes de que te alcancen.",
    "Atrapa objetivos ocultos detrás de pilares desde el lado.",
    "Entra en el anillo y dispara; se mueve cada 3 impactos.",
};

const char* kPrinciples[] = {
    "FARE SAG  ->  HEDEFLER SOLA",
    "FARE SOL  ->  HEDEFLER SAGA",
    "FARE ASAGI -> HEDEFLER YUKARI",
    "NISANGAH HER ZAMAN MERKEZDE",
    "SOL TIK -> ATEŞ ET"
};

const char* kPrinciplesEn[] = {
    "MOUSE RIGHT -> TARGETS LEFT", "MOUSE LEFT -> TARGETS RIGHT",
    "MOUSE DOWN -> TARGETS UP", "CROSSHAIR ALWAYS CENTERED", "LEFT CLICK -> FIRE"
};

const char* kPrinciplesEs[] = {
    "RATÓN A LA DERECHA → OBJETIVOS A LA IZQUIERDA", "RATÓN A LA IZQUIERDA → OBJETIVOS A LA DERECHA",
    "RATÓN ABAJO → OBJETIVOS ARRIBA", "MIRA SIEMPRE CENTRADA", "CLIC IZQUIERDO -> DISPARAR"
};


const char* kTargetColorKeys[] = {
    "color_target", "color_secondary", "color_precision", "color_tracking",
    "color_hit", "color_world"
};

const char* kTargetColorNames[] = {
    "BIRINCIL HEDEF", "IKINCIL HEDEF", "HASSAS HEDEF", "TAKIP HEDEFI",
    "VURUS / HIT", "DUNYA / GRID"
};

const char* kTargetColorNamesEn[] = {
    "PRIMARY TARGET", "SECONDARY TARGET", "PRECISION TARGET", "TRACKING TARGET",
    "HIT", "WORLD / GRID"
};

const char* kTargetColorNamesEs[] = {
    "OBJETIVO PRINCIPAL", "OBJETIVO SECUNDARIO", "OBJETIVO DE PRECISIÓN", "OBJETIVO DE SEGUIMIENTO",
    "IMPACTO", "MUNDO / CUADRÍCULA"
};

const Color kChColors[] = {
    Color{79, 227, 193}, Color{255, 255, 255}, Color{248, 105, 105},
    Color{255, 183, 77}, Color{167, 139, 250}, Color{120, 200, 255},
    Color{251, 191, 36}, Color{255, 120, 200}
};

const Color kTargetColors[] = {
    Color{248, 105, 105}, Color{255, 183, 77}, Color{167, 139, 250},
    Color{79, 227, 193}, Color{255, 255, 255}, Color{120, 200, 255}
};

struct ModeSliderDef {
    const char* key;
    const char* label;
    float min;
    float max;
    float step;
};

const ModeSliderDef kModeSliders[] = {
    {"target_size", "HEDEF BOYUTU", 6.f, 40.f, 1.f},
    {"grid_targets", "GRID HEDEF SAYISI", 1.f, 6.f, 1.f},
    {"spot_delay", "SPOT GECIKMESI", 0.05f, 1.f, 0.05f},
    {"tracking_speed", "TAKIP HIZI", 0.3f, 3.f, 0.1f},
    {"strafe_speed", "STRAFE HIZI", 80.f, 600.f, 20.f},
    {"strafe_targets", "STRAFE HEDEF", 1.f, 6.f, 1.f},
    {"precision_size", "PRECISION BOYUT", 4.f, 24.f, 1.f},
    {"switch_size", "SWITCH BOYUT", 8.f, 36.f, 1.f},
    {"flick_size", "FLICK BOYUT", 8.f, 36.f, 1.f},
    {"flick_life", "FLICK OMUR", 0.4f, 4.f, 0.1f},
    {"flick_distance", "FLICK MESAFE", 0.15f, 1.2f, 0.01f},
    {"reflex_count", "REFLEX SAYI", 1.f, 8.f, 1.f},
    {"reflex_life", "REFLEX OMUR", 0.3f, 3.f, 0.1f},
    {"evolve_speed", "EVOLVE HIZ", 0.4f, 5.f, 0.1f},
    {"orbit_radius", "ORBIT YARICAP", 4.f, 16.f, 0.5f},
    {"orbit_speed", "ORBIT HIZ", 0.1f, 2.5f, 0.1f},
};
constexpr int kModeSlidersPerPage = 10;
constexpr int kModeSliderCount =
    static_cast<int>(sizeof(kModeSliders) / sizeof(kModeSliders[0]));
constexpr int kModeSliderPages =
    (kModeSliderCount + kModeSlidersPerPage - 1) / kModeSlidersPerPage;

std::string modeKeyLabel(int index) {
    const int key = index % 10;
    return key == 9 ? "0" : std::to_string(key + 1);
}

}  // namespace

App::App(const PlatformWindow& window, int width, int height)
    : window_(window),
      width_(width),
      height_(height),
      renderer_(window, width, height),
      rng_(std::random_device{}()) {
    cfg_.load(configPath_);
    sensitivity_ = cfg_.getFloat("sensitivity", 0.0022f);
    fov_ = cfg_.getFloat("fov", 90.f);
    resetCamera();
    timeLeft_ = static_cast<float>(cfg_.getInt("duration", 45));
    cfg_.save(configPath_);
}

App::~App() {
    if (!cursorVisible_) {
        platformSetCursorVisible(window_, true);
    }
    platformReleaseCursorClip(window_);
}

void App::setCursorVisible(bool visible) {
    if (visible == cursorVisible_) {
        return;
    }
    platformSetCursorVisible(window_, visible);
    cursorVisible_ = visible;
}

void App::resetCamera() {
    camera_.yaw = 0.f;
    camera_.pitch = 0.f;
    camera_.fov = fov_;
    camera_.position = Vec3{0.f, 0.f, 0.f};
    player_ = Player{};
}

bool App::walkEnabled() const {
    return isWalkMode(currentMode_);
}

bool App::thirdPerson() const {
    return walkEnabled() && cfg_.getBool("third_person", false);
}

void App::updateMovement(float dt) {
    if (!walkEnabled()) {
        return;
    }
    MoveInput input;
    if (platformWindowHasFocus(window_)) {
        auto down = [this](int key) { return platformKeyHeld(window_, key); };
        input.forward = (down('W') ? 1.f : 0.f) - (down('S') ? 1.f : 0.f);
        input.strafe = (down('D') ? 1.f : 0.f) - (down('A') ? 1.f : 0.f);
        input.jump = down(VK_SPACE);
        input.sprint = down(VK_SHIFT);
    }
    stepPlayer(player_, input, camera_.yaw, dt, levelCrates(currentMode_));
    camera_.position = viewPosition(player_, camera_, thirdPerson());
}

void App::onFocusLost() {
    firePending_ = false;
    leftDown_ = false;
}

void App::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    width_ = width;
    height_ = height;
    renderer_.resize(width_, height_);
    if (!cfg_.getBool("fullscreen", false)) {
        cfg_.setInt("window_width", width_);
        cfg_.setInt("window_height", height_);
    }
}

void App::setDuration(int duration) {
    int value = std::clamp(duration, 10, 300);
    value = (value / 5) * 5;
    cfg_.setInt("duration", value);
    timeLeft_ = std::min(timeLeft_, static_cast<float>(value));
}

void App::toggleFullscreen() {
    const bool toFullscreen = !cfg_.getBool("fullscreen", false);
    platformSetFullscreen(window_, toFullscreen);
    cfg_.setBool("fullscreen", toFullscreen);
}

void App::onMouseMove(int x, int y) {
    mouse_.x = static_cast<float>(x);
    mouse_.y = static_cast<float>(y);
}

void App::onMouseDelta(int dx, int dy) {
    if (state_ != AppState::Playing && state_ != AppState::Countdown) {
        return;
    }
    if (paused_) {
        return;
    }
    const float scaleX = cfg_.getFloat("sens_x", 1.f);
    const float scaleY = cfg_.getFloat("sens_y", 1.f) *
                         (cfg_.getBool("invert_y", false) ? -1.f : 1.f);
    camera_.yaw += static_cast<float>(dx) * sensitivity_ * scaleX;
    camera_.pitch += static_cast<float>(dy) * sensitivity_ * scaleY;
    camera_.pitch = std::clamp(camera_.pitch, -1.35f, 1.35f);
    while (camera_.yaw > kPi) {
        camera_.yaw -= 2.f * kPi;
    }
    while (camera_.yaw < -kPi) {
        camera_.yaw += 2.f * kPi;
    }
}

void App::onLeftDown(int x, int y) {
    mouse_.x = static_cast<float>(x);
    mouse_.y = static_cast<float>(y);

    if (state_ == AppState::Playing) {
        leftDown_ = true;
        firePending_ = true;
        return;
    }
    if (state_ == AppState::Countdown) {
        return;
    }

    for (auto it = elements_.rbegin(); it != elements_.rend(); ++it) {
        if (isHovered(it->rect)) {
            handleUiClick(*it, x);
            return;
        }
    }
}

void App::onLeftUp() {
    leftDown_ = false;
}

void App::onKeyDown(int virtualKey, bool control, bool alt, bool shift) {
    (void)control;
    (void)alt;
    (void)shift;

    if (state_ == AppState::Settings) {
        if (virtualKey == VK_LEFT) {
            settingsTab_ = std::max(0, settingsTab_ - 1);
            return;
        }
        if (virtualKey == VK_RIGHT) {
            settingsTab_ = std::min(5, settingsTab_ + 1);
            return;
        }
    }

    const bool modeKeysActive = state_ == AppState::Playing ||
                                state_ == AppState::Results;
    if (state_ == AppState::Menu && virtualKey >= '1' && virtualKey <= '9') {
        const int index = menuPage_ * 10 + (virtualKey - '1');
        if (index < static_cast<int>(ModeID::Count)) {
            selectedMode_ = static_cast<ModeID>(index);
        }
        return;
    }
    if (state_ == AppState::Menu && virtualKey == '0') {
        const int index = menuPage_ * 10 + 9;
        if (index < static_cast<int>(ModeID::Count)) {
            selectedMode_ = static_cast<ModeID>(index);
        }
        return;
    }
    if (state_ == AppState::Menu &&
        (virtualKey == VK_UP || virtualKey == VK_DOWN)) {
        int index = static_cast<int>(selectedMode_) +
                    (virtualKey == VK_DOWN ? 1 : -1);
        const int count = static_cast<int>(ModeID::Count);
        index = (index + count) % count;
        selectedMode_ = static_cast<ModeID>(index);
        menuPage_ = index / 10;
        return;
    }
    if (state_ == AppState::Menu &&
        (virtualKey == VK_PRIOR || virtualKey == VK_NEXT)) {
        const int pages = (static_cast<int>(ModeID::Count) + 9) / 10;
        menuPage_ = (menuPage_ + (virtualKey == VK_NEXT ? 1 : pages - 1)) % pages;
        const int first = menuPage_ * 10;
        const int last = std::min(first + 9,
                                  static_cast<int>(ModeID::Count) - 1);
        const int current = static_cast<int>(selectedMode_);
        selectedMode_ = static_cast<ModeID>(
            current >= first && current <= last ? current : first);
        return;
    }
    if (state_ == AppState::Settings &&
        (virtualKey == VK_PRIOR || virtualKey == VK_NEXT)) {
        settingsModPage_ = (settingsModPage_ +
                            (virtualKey == VK_NEXT ? 1 : kModeSliderPages - 1)) %
                           kModeSliderPages;
        return;
    }
    if (modeKeysActive && virtualKey >= '1' && virtualKey <= '9') {
        const int page = static_cast<int>(currentMode_) / 10 * 10;
        startMode(static_cast<ModeID>(page + virtualKey - '1'));
        return;
    }
    if (modeKeysActive && virtualKey == '0') {
        startMode(static_cast<ModeID>(
            static_cast<int>(currentMode_) / 10 * 10 + 9));
        return;
    }

    switch (virtualKey) {
        case VK_ESCAPE:
            if (state_ == AppState::Home) {
                break;  // Giris ekraninda ESC cikis yapmaz.
            }
            if (state_ == AppState::Settings) {
                state_ = AppState::Home;
                cfg_.save(configPath_);
            } else if (state_ == AppState::About) {
                state_ = AppState::Home;
            } else if (state_ == AppState::Playing ||
                       state_ == AppState::Countdown ||
                       state_ == AppState::Results) {
                state_ = AppState::Menu;
                resetCamera();
            } else {
                state_ = AppState::Home;
            }
            break;
        case 'S':
        case 's':
            if (state_ == AppState::Home || state_ == AppState::Menu) {
                state_ = AppState::Settings;
            }
            break;
        case 'H':
        case 'h':
            if (state_ == AppState::Home || state_ == AppState::Menu) {
                state_ = AppState::About;
            }
            break;
        case VK_RETURN:
            if (state_ == AppState::Home) {
                state_ = AppState::Menu;
            } else if (state_ == AppState::Menu) {
                startMode(selectedMode_);
            }
            break;
        case 'R':
        case 'r':
            if (modeKeysActive) {
                startMode(currentMode_);
            }
            break;
        case 'M':
        case 'm':
        case VK_BACK:
            if (state_ != AppState::Home) {
                state_ = (state_ == AppState::About || state_ == AppState::Settings)
                             ? AppState::Home
                             : AppState::Menu;
                if (state_ == AppState::Menu) {
                    resetCamera();
                }
            }
            break;
        case 'V':
            if (state_ == AppState::Playing && !paused_ && walkEnabled()) {
                cfg_.setBool("third_person", !thirdPerson());
            }
            break;
        case VK_SPACE:
        case 'P':
        case 'p':
            // Yurume acikken SPACE ziplamaya aittir; duraklatma P'de.
            if (state_ == AppState::Playing &&
                (virtualKey != VK_SPACE || !walkEnabled())) {
                paused_ = !paused_;
                firePending_ = false;
            }
            break;
        case VK_F11:
            toggleFullscreen();
            break;
        case VK_OEM_PLUS:
        case VK_ADD:
            setDuration(cfg_.getInt("duration", 45) + 5);
            break;
        case VK_OEM_MINUS:
            setDuration(cfg_.getInt("duration", 45) - 5);
            break;
        default:
            break;
    }
}

void App::startMode(ModeID id) {
    if (static_cast<int>(id) < 0 ||
        static_cast<int>(id) >= static_cast<int>(ModeID::Count)) {
        return;
    }
    currentMode_ = id;
    selectedMode_ = id;
    mode_ = createMode(id);
    stats_.reset();
    elapsed_ = 0.f;
    timeLeft_ = static_cast<float>(cfg_.getInt("duration", 45));
    countdown_ = cfg_.getFloat("countdown", 3.f);
    state_ = AppState::Countdown;
    paused_ = false;
    newRecord_ = false;
    hitFlash_ = 0.f;
    missFlash_ = 0.f;
    fx_.clear();
    firePending_ = false;
    resetCamera();
}

void App::finishRound() {
    state_ = AppState::Results;
    const char* key = modeBestKey(currentMode_);
    const int best = cfg_.getInt(key, 0);
    newRecord_ = stats_.score > best;
    if (newRecord_) {
        cfg_.setInt(key, stats_.score);
    }
    cfg_.save(configPath_);
}

ModeContext App::makeContext(float dt) {
    return ModeContext{width_, height_, dt, elapsed_, firePending_, leftDown_,
                       camera_, cfg_, stats_, rng_, player_.eye};
}

void App::update(float dt) {
    uiTime_ += dt;
    // Gercek kare suresi: dt 0.05'e kirpildigi icin sayacta kullanilmaz.
    static auto lastFrame = std::chrono::steady_clock::now();
    const auto nowFrame = std::chrono::steady_clock::now();
    const float real = std::chrono::duration<float>(nowFrame - lastFrame).count();
    lastFrame = nowFrame;
    if (real > 0.0001f) {
        fps_ += (1.f / real - fps_) * std::clamp(real * 5.f, 0.f, 1.f);
    }
    hitmarkerTime_ = std::max(0.f, hitmarkerTime_ - dt);
    if (feedbackTime_ > 0.f) {
        feedbackTime_ -= dt;
        if (feedbackTime_ <= 0.f) {
            copyFeedback_ = pasteFeedback_ = pasteFailed_ = false;
        }
    }

    if (state_ == AppState::Home) {
        const float ease = std::clamp(dt * 10.f, 0.f, 1.f);
        for (int i = 0; i < 3; ++i) {
            const float target = isHovered(homeItemRects_[i]) ? 1.f : 0.f;
            homeHover_[i] += (target - homeHover_[i]) * ease;
        }
    }

    if (state_ == AppState::Menu) {
        const float ease = std::clamp(dt * 12.f, 0.f, 1.f);
        for (int i = 0; i < static_cast<int>(ModeID::Count); ++i) {
            const bool visibleOnPage = i / 10 == menuPage_;
            const float target = visibleOnPage && isHovered(modeItemRects_[i])
                                     ? 1.f : 0.f;
            modeHover_[i] += (target - modeHover_[i]) * ease;
        }
    }

    if (state_ == AppState::Countdown) {
        countdown_ -= dt;
        if (countdown_ <= 0.f) {
            state_ = AppState::Playing;
            elapsed_ = 0.f;
            stats_.reset();
            timeLeft_ = static_cast<float>(cfg_.getInt("duration", 45));
            if (walkEnabled()) {
                camera_.position = viewPosition(player_, camera_, thirdPerson());
            }
            if (mode_) {
                mode_->reset(makeContext(0.f));
            }
        }
        return;
    }

    if (state_ != AppState::Playing || paused_) {
        firePending_ = false;
        return;
    }

    elapsed_ += dt;
    timeLeft_ -= dt;
    if (timeLeft_ <= 0.f) {
        timeLeft_ = 0.f;
        firePending_ = false;
        finishRound();
        return;
    }

    updateMovement(dt);

    if (mode_) {
        const int hitsBefore = stats_.hits;
        const int missesBefore = stats_.misses;
        const int scoreBefore = stats_.score;
        ModeContext ctx = makeContext(dt);
        mode_->update(ctx);
        if (stats_.hits > hitsBefore) {
            hitFlash_ = 0.13f;
            hitmarkerTime_ = 0.18f;
            spawnHitFx(stats_.score - scoreBefore);
            if (cfg_.getBool("hit_sound", true)) {
                std::thread([](int f) { platformBeep(f, 18); }, cfg_.getInt("hit_sound_freq", 880)).detach();
            }
        }
        if (stats_.misses > missesBefore) {
            missFlash_ = 0.11f;
        }
    }
    firePending_ = false;
    updateFx(dt);
    hitFlash_ = std::max(0.f, hitFlash_ - dt);
    missFlash_ = std::max(0.f, missFlash_ - dt);
}

bool App::isHovered(const Rect& rect) const {
    return mouse_.x >= rect.left && mouse_.x <= rect.right &&
           mouse_.y >= rect.top && mouse_.y <= rect.bottom;
}

void App::addButton(int id, int x, int y, int w, int h) {
    UiElement element;
    element.id = id;
    element.kind = 0;
    element.rect = Rect{x, y, x + w, y + h};
    elements_.push_back(element);
}

void App::addSlider(int id, int x, int y, int w, int h,
                    float min, float max, float step) {
    UiElement element;
    element.id = id;
    element.kind = 1;
    element.rect = Rect{x, y, x + w, y + h};
    element.min = min;
    element.max = max;
    element.step = step;
    elements_.push_back(element);
}

void App::applySlider(int id, float value) {
    switch (id) {
        case kUiSens:
            sensitivity_ = value;
            cfg_.setFloat("sensitivity", value);
            break;
        case kUiFov:
            fov_ = value;
            camera_.fov = value;
            cfg_.setFloat("fov", value);
            break;
        case kUiDuration:
            setDuration(static_cast<int>(value));
            break;
        case kUiCountdown:
            cfg_.setFloat("countdown", value);
            break;
        case kUiSensX:
            cfg_.setFloat("sens_x", value);
            break;
        case kUiSensY:
            cfg_.setFloat("sens_y", value);
            break;
        case kUiHitmarkerSize:
            cfg_.setInt("hitmarker_size", static_cast<int>(value));
            break;
        case kUiHitSoundFreq:
            cfg_.setInt("hit_sound_freq", static_cast<int>(value));
            break;
        case kUiWorldBrightness:
            cfg_.setFloat("world_brightness", value);
            break;
        case kUiChStyle:
            cfg_.setInt("crosshair_style", static_cast<int>(value));
            break;
        case kUiChGap:
            cfg_.setInt("crosshair_gap", static_cast<int>(value));
            break;
        case kUiChLen:
            cfg_.setInt("crosshair_len", static_cast<int>(value));
            break;
        case kUiChThick:
            cfg_.setInt("crosshair_thickness", static_cast<int>(value));
            break;
        default:
            if (id >= kUiModSliderBase &&
                id < kUiModSliderBase + static_cast<int>(
                        sizeof(kModeSliders) / sizeof(kModeSliders[0]))) {
                const auto& def = kModeSliders[id - kUiModSliderBase];
                cfg_.setFloat(def.key, value);
            }
            break;
    }
    cfg_.save(configPath_);
}

void App::applyColor(int id) {
    if (id >= kUiChColorBase && id < kUiChColorBase + 8) {
        const int index = id - kUiChColorBase;
        cfg_.setString("crosshair_color", ColorUtil::toString(kChColors[index]));
    } else if (id >= kUiTargetColorBase && id < kUiTargetColorBase + 36) {
        const int offset = id - kUiTargetColorBase;
        const int row = offset / 6;
        const int index = offset % 6;
        if (row < 6) {
            cfg_.setString(kTargetColorKeys[row],
                           ColorUtil::toString(kTargetColors[index]));
        }
    }
    cfg_.save(configPath_);
}

void App::resetSettings() {
    sensitivity_ = 0.0022f;
    fov_ = 90.f;
    camera_.fov = fov_;
    cfg_.setFloat("sensitivity", sensitivity_);
    cfg_.setFloat("fov", fov_);
    cfg_.setFloat("sens_x", 1.f);
    cfg_.setFloat("sens_y", 1.f);
    cfg_.setBool("invert_y", false);
    cfg_.setInt("duration", 45);
    cfg_.setFloat("countdown", 3.f);

    cfg_.setFloat("target_size", 22.f);
    cfg_.setInt("grid_targets", 3);
    cfg_.setFloat("spot_delay", 0.12f);
    cfg_.setFloat("tracking_speed", 1.f);
    cfg_.setFloat("strafe_speed", 260.f);
    cfg_.setInt("strafe_targets", 3);
    cfg_.setFloat("precision_size", 11.f);
    cfg_.setFloat("switch_size", 20.f);
    cfg_.setFloat("flick_size", 18.f);
    cfg_.setFloat("flick_life", 1.4f);
    cfg_.setFloat("flick_distance", 0.42f);
    cfg_.setInt("reflex_count", 4);
    cfg_.setFloat("reflex_life", 0.9f);
    cfg_.setFloat("evolve_speed", 1.5f);
    cfg_.setFloat("orbit_radius", 9.f);
    cfg_.setFloat("orbit_speed", 0.6f);

    cfg_.setString("crosshair_color", "0,255,170");
    cfg_.setInt("crosshair_gap", 6);
    cfg_.setInt("crosshair_len", 10);
    cfg_.setInt("crosshair_thickness", 2);
    cfg_.setBool("crosshair_dot", true);
    cfg_.setBool("crosshair_ring", true);
    cfg_.setBool("crosshair_outline", false);
    cfg_.setInt("crosshair_style", 0);
    cfg_.setBool("crosshair_pulse", false);
    cfg_.setBool("hitmarker", true);
    cfg_.setInt("hitmarker_size", 12);
    cfg_.setBool("hit_sound", true);
    cfg_.setInt("hit_sound_freq", 880);
    cfg_.setBool("show_grid", true);
    cfg_.setBool("show_stars", true);
    cfg_.setBool("show_vignette", true);
    cfg_.setBool("show_scanlines", false);
    cfg_.setBool("show_fps", true);
    cfg_.setBool("show_trail", true);
    cfg_.setBool("show_props", true);
    cfg_.setBool("third_person", false);
    cfg_.setFloat("world_brightness", 1.f);

    cfg_.setString("color_target", "248,105,105");
    cfg_.setString("color_secondary", "255,183,77");
    cfg_.setString("color_precision", "167,139,250");
    cfg_.setString("color_tracking", "79,227,193");
    cfg_.setString("color_hit", "79,227,193");
    cfg_.setString("color_world", "42,49,60");
    timeLeft_ = 45.f;
    cfg_.save(configPath_);
}

void App::handleUiClick(const UiElement& element, int clickX) {
    if (element.kind == 1) {
        const float width = static_cast<float>(
            std::max<int>(1, element.rect.right - element.rect.left));
        const float fraction = std::clamp(
            (static_cast<float>(clickX) - element.rect.left) / width, 0.f, 1.f);
        float value = element.min + fraction * (element.max - element.min);
        value = std::round(value / element.step) * element.step;
        applySlider(element.id, value);
        return;
    }

    const int id = element.id;
    if (id >= kUiSettingsTabBase && id < kUiSettingsTabBase + 6) {
        settingsTab_ = id - kUiSettingsTabBase;
        return;
    }
    if (id >= kUiModPageBase && id < kUiModPageBase + kModeSliderPages) {
        settingsModPage_ = id - kUiModPageBase;
        return;
    }
    const int menuPages =
        (static_cast<int>(ModeID::Count) + 9) / 10;
    if (id >= kUiMenuPageBase && id < kUiMenuPageBase + menuPages) {
        menuPage_ = id - kUiMenuPageBase;
        selectedMode_ = static_cast<ModeID>(menuPage_ * 10);
        return;
    }
    if (id >= kUiModeBase && id < kUiModeBase + static_cast<int>(ModeID::Count)) {
        selectedMode_ = static_cast<ModeID>(id - kUiModeBase);
        menuPage_ = static_cast<int>(selectedMode_) / 10;
        return;
    }
    if (id == kUiMenuStart) {
        startMode(selectedMode_);
        return;
    }
    if (id >= kUiChColorBase && id < kUiChColorBase + 8) {
        applyColor(id);
        return;
    }
    if (id >= kUiTargetColorBase && id < kUiTargetColorBase + 36) {
        applyColor(id);
        return;
    }

    auto toggleBool = [&](const char* key, bool fallback) {
        cfg_.setBool(key, !cfg_.getBool(key, fallback));
        cfg_.save(configPath_);
    };

    switch (id) {
        case kUiHomePlay:
            state_ = AppState::Menu;
            break;
        case kUiHomeAbout:
            state_ = AppState::About;
            break;
        case kUiHomeSettings:
            state_ = AppState::Settings;
            break;
        case kUiHomeExit:
            exit_ = true;
            break;
        case kUiHomeBack:
        case kUiAboutBack:
            state_ = AppState::Home;
            break;
        case kUiMenuSettings:
            state_ = AppState::Settings;
            break;
        case kUiBack:
            state_ = AppState::Home;
            cfg_.save(configPath_);
            break;
        case kUiChDot:
            cfg_.setBool("crosshair_dot", !cfg_.getBool("crosshair_dot", true));
            cfg_.save(configPath_);
            break;
        case kUiChRing:
            cfg_.setBool("crosshair_ring", !cfg_.getBool("crosshair_ring", true));
            cfg_.save(configPath_);
            break;
        case kUiChOutline:
            toggleBool("crosshair_outline", false);
            break;
        case kUiInvertY: toggleBool("invert_y", false); break;
        case kUiChPulse: toggleBool("crosshair_pulse", false); break;
        case kUiHitmarker: toggleBool("hitmarker", true); break;
        case kUiHitSound: toggleBool("hit_sound", true); break;
        case kUiShowGrid: toggleBool("show_grid", true); break;
        case kUiShowStars: toggleBool("show_stars", true); break;
        case kUiShowVignette: toggleBool("show_vignette", true); break;
        case kUiShowScanlines: toggleBool("show_scanlines", false); break;
        case kUiShowFps: toggleBool("show_fps", true); break;
        case kUiShowTrail: toggleBool("show_trail", true); break;
        case kUiShowProps: toggleBool("show_props", true); break;
        case kUiCopy:
            copyFeedback_ = copyToClipboard(encodeCrosshair(cfg_));
            pasteFeedback_ = pasteFailed_ = false;
            feedbackTime_ = 1.6f;
            break;
        case kUiPaste: {
            const std::string code = pasteFromClipboard();
            pasteFailed_ = !decodeCrosshair(cfg_, code);
            pasteFeedback_ = !pasteFailed_;
            copyFeedback_ = false;
            feedbackTime_ = 1.6f;
            if (pasteFeedback_) {
                cfg_.save(configPath_);
            }
            break;
        }
        case kUiRandom:
            randomizeCrosshair(cfg_);
            cfg_.save(configPath_);
            break;
        case kUiReset:
            resetSettings();
            break;
        case kUiLanguageTurkish:
            cfg_.setString("language", "tr");
            cfg_.save(configPath_);
            break;
        case kUiLanguageEnglish:
            cfg_.setString("language", "en");
            cfg_.save(configPath_);
            break;
        case kUiLanguageSpanish:
            cfg_.setString("language", "es");
            cfg_.save(configPath_);
            break;
        case kUiRetry:
            startMode(currentMode_);
            break;
        case kUiNextMode:
            startMode(static_cast<ModeID>(
                (static_cast<int>(currentMode_) + 1) % static_cast<int>(ModeID::Count)));
            break;
        case kUiResultsMenu:
            state_ = AppState::Menu;
            resetCamera();
            break;
        default:
            break;
    }
}

void App::drawWorld() {
    renderer_.clear(Palette::bg());

    // Vignette sadece arka plani karartmali. Opak bantlar cizgilerden sonra
    // cizilirse zemin cizgilerinin ustunu kapatir ve sadece merkezde
    // kucuk bir delikte gorunmelerine yol acar; bu yuzden once ciziyoruz.
    if (cfg_.getBool("show_vignette", true)) {
        const int bands = 26;
        const int bandW = std::max(2, width_ / (bands * 2));
        const int bandH = std::max(2, height_ / (bands * 2));
        for (int i = 0; i < bands; ++i) {
            const float strength = 0.42f * (1.f - static_cast<float>(i) / bands);
            const Color edge = Renderer::mix(Palette::bg(), Color{0, 0, 0},
                                             strength);
            const int innerW = width_ - 2 * i * bandW;
            const int innerH = height_ - 2 * i * bandH;
            renderer_.fillRect(i * bandW, i * bandH, innerW, bandH, edge);
            renderer_.fillRect(i * bandW, height_ - (i + 1) * bandH,
                               innerW, bandH, edge);
            renderer_.fillRect(i * bandW, i * bandH, bandW, innerH, edge);
            renderer_.fillRect(width_ - (i + 1) * bandW, i * bandH,
                               bandW, innerH, edge);
        }
    }

    // Yildizlar: ekran uzayinda sabit, hafif yanip sonen noktalar.
    if (cfg_.getBool("show_stars", true)) {
        const Color starColor = Renderer::shade(Palette::text(), 0.42f);
        for (int i = 0; i < 110; ++i) {
            const float sx = std::fmod(static_cast<float>(i) * 173.31f + 47.f,
                                       static_cast<float>(std::max(1, width_)));
            const float sy = std::fmod(static_cast<float>(i) * 97.77f + 13.f,
                                       std::max(1.f, static_cast<float>(height_) * 0.78f));
            const float twinkle = 0.65f + 0.35f * std::sin(uiTime_ * 1.5f + i);
            renderer_.fillRect(static_cast<int>(sx), static_cast<int>(sy),
                               twinkle > 0.85f ? 2 : 1, 1,
                               Renderer::shade(starColor, twinkle));
        }
    }

    const Color worldBase = Renderer::shade(
        configColor(cfg_, "color_world", Palette::border()),
        cfg_.getFloat("world_brightness", 1.f));
    const Color nearColor = Renderer::shade(worldBase, 1.15f);
    const Color farColor = Renderer::shade(worldBase, 0.6f);
    const float floorY = -3.6f;
    const float extent = 48.f;
    const float step = 4.f;
    // Grid dunya orijinine degil kameraya gore hizalanir; boylece neresine
    // bakarsan bak her yonde zemin devam eder.
    const float gridX = camera_.position.x;
    const float gridZ = camera_.position.z;
    const bool arena = walkEnabled();
    const float brightness = cfg_.getFloat("world_brightness", 1.f);
    if (arena) {
        drawArena(renderer_, camera_, cfg_.getBool("show_grid", true),
                  brightness, width_, height_);
    }

    // Kisa parcalar halinde ciziyoruz; boylece kamera 360 derece dondugunde
    // arka planda kalan grid cizgileri birden bire kaybolmuyor.
    auto segment = [&](const Vec3& a, const Vec3& b, float depth) {
        const Projected pa = projectSphere(a, 0.f, camera_, width_, height_);
        const Projected pb = projectSphere(b, 0.f, camera_, width_, height_);
        if (!pa.visible || !pb.visible) {
            return;
        }
        const Color color = Renderer::mix(
            nearColor, farColor, std::clamp(depth / extent, 0.f, 1.f));
        renderer_.line(static_cast<int>(pa.x), static_cast<int>(pa.y),
                       static_cast<int>(pb.x), static_cast<int>(pb.y),
                       color, 1);
    };

    if (!arena && cfg_.getBool("show_grid", true)) {
        for (float x = gridX - extent; x <= gridX + extent; x += step) {
            for (float z = gridZ - extent; z < gridZ + extent; z += step) {
                segment(Vec3{x, floorY, z}, Vec3{x, floorY, z + step},
                        std::fabs(z - gridZ));
            }
        }
        for (float z = gridZ - extent; z <= gridZ + extent; z += step) {
            for (float x = gridX - extent; x < gridX + extent; x += step) {
                segment(Vec3{x, floorY, z}, Vec3{x + step, floorY, z},
                        std::fabs(x - gridX));
            }
        }
    }

    // Ufuk halkasi: her yonde ayni derinlikte kapali bir cizgi.
    const float horizonRadius = 160.f;
    const int horizonSegments = 72;
    const Color horizonColor = Renderer::shade(worldBase, 0.7f);
    for (int i = 0; !arena && i < horizonSegments; ++i) {
        const float a0 = 2.f * kPi * static_cast<float>(i) / horizonSegments;
        const float a1 = 2.f * kPi * static_cast<float>(i + 1) / horizonSegments;
        const Projected p0 = projectSphere(
            Vec3{gridX + horizonRadius * std::sin(a0), camera_.position.y,
                 gridZ + horizonRadius * std::cos(a0)},
            0.f, camera_, width_, height_);
        const Projected p1 = projectSphere(
            Vec3{gridX + horizonRadius * std::sin(a1), camera_.position.y,
                 gridZ + horizonRadius * std::cos(a1)},
            0.f, camera_, width_, height_);
        if (p0.visible && p1.visible) {
            renderer_.line(static_cast<int>(p0.x), static_cast<int>(p0.y),
                           static_cast<int>(p1.x), static_cast<int>(p1.y),
                           horizonColor, 1);
        }
    }

    if (!arena && cfg_.getBool("show_props", true)) {
        drawEnvironmentProps(renderer_, camera_, cfg_, width_, height_);
    }

    if (cfg_.getBool("show_scanlines", false)) {
        for (int y = 0; y < height_; y += 4) {
            renderer_.fillRect(0, y, width_, 1,
                               Renderer::shade(Palette::bg(), 0.65f));
        }
    }
}

void App::drawCrosshair() {
    Color color = ColorUtil::parse(cfg_.getString("crosshair_color", "0,255,170"));
    if (hitFlash_ > 0.f) {
        color = configColor(cfg_, "color_hit", kColorCyan);
    } else if (missFlash_ > 0.f) {
        color = Palette::red();
    }

    const float cx = width_ * 0.5f;
    const float cy = height_ * 0.5f;
    const float pulse = cfg_.getBool("crosshair_pulse", false)
                            ? 1.f + 0.09f * std::sin(uiTime_ * 6.f) : 1.f;
    const int gap = static_cast<int>((firePending_
                        ? std::max(2, cfg_.getInt("crosshair_gap", 6) - 2)
                        : cfg_.getInt("crosshair_gap", 6)) * pulse);
    const int len = static_cast<int>(cfg_.getInt("crosshair_len", 10) * pulse);
    const int thick = cfg_.getInt("crosshair_thickness", 2);
    const int style = std::clamp(cfg_.getInt("crosshair_style", 0), 0, 2);

    if (cfg_.getBool("crosshair_outline", false)) {
        renderer_.crosshair(cx, cy, Color{8, 10, 14}, gap + 2, len + 2, thick + 2);
    }
    if (style == 0 || style == 2) {
        renderer_.crosshair(cx, cy, color, gap, len, thick);
    }
    if (style == 1) {
        renderer_.circle(cx, cy, std::max(2.f, gap * 0.5f), color, color, 0);
    }
    if (style == 2) {
        const int r = gap + len;
        const int arm = std::max(5, len / 2);
        renderer_.line(cx - r, cy - r, cx - r + arm, cy - r, color, thick);
        renderer_.line(cx - r, cy - r, cx - r, cy - r + arm, color, thick);
        renderer_.line(cx + r, cy - r, cx + r - arm, cy - r, color, thick);
        renderer_.line(cx + r, cy - r, cx + r, cy - r + arm, color, thick);
        renderer_.line(cx - r, cy + r, cx - r + arm, cy + r, color, thick);
        renderer_.line(cx - r, cy + r, cx - r, cy + r - arm, color, thick);
        renderer_.line(cx + r, cy + r, cx + r - arm, cy + r, color, thick);
        renderer_.line(cx + r, cy + r, cx + r, cy + r - arm, color, thick);
    }
    if (cfg_.getBool("crosshair_dot", true)) {
        renderer_.circle(cx, cy, 2.f, color, color, 0);
    }
    if (cfg_.getBool("crosshair_ring", true)) {
        renderer_.ring(cx, cy, (20.f + gap) * pulse,
                       Renderer::shade(color, 0.25f), 1);
    }

    if (hitmarkerTime_ > 0.f && cfg_.getBool("hitmarker", true)) {
        const float fade = std::clamp(hitmarkerTime_ / 0.18f, 0.f, 1.f);
        const int size = std::max(8, cfg_.getInt("hitmarker_size", 12));
        const Color mark = Renderer::mix(Palette::bg(),
                                         configColor(cfg_, "color_hit", kColorCyan),
                                         fade);
        const int inner = size / 2;
        const int x = static_cast<int>(cx);
        const int y = static_cast<int>(cy);
        renderer_.line(x - size, y - size, x - inner, y - inner, mark, 2);
        renderer_.line(x + size, y - size, x + inner, y - inner, mark, 2);
        renderer_.line(x - size, y + size, x - inner, y + inner, mark, 2);
        renderer_.line(x + size, y + size, x + inner, y + inner, mark, 2);
    }
}

void App::drawBackdrop() {
    const int key = width_ * 10000 + height_;
    if (!renderer_.beginBackdrop(key)) {
        const float span = static_cast<float>(std::max(width_, height_));
        renderer_.roundRectGrad(0, 0, width_, height_, 0, Palette::ink(),
                                Color{13, 9, 26}, false);
        renderer_.glow(width_ * 0.88f, height_ * 0.06f, span * 0.60f,
                       Palette::violet(), 0.34f);
        renderer_.glow(width_ * 0.06f, height_ * 1.02f, span * 0.55f,
                       Palette::accent(), 0.22f);
        renderer_.glow(width_ * 0.50f, -height_ * 0.20f, span * 0.50f,
                       Color{60, 110, 255}, 0.14f);
        // İnce nokta ızgarası: düz çizgi ızgaradan çok daha sakin durur.
        for (int y = 18; y < height_; y += 28) {
            for (int x = 18; x < width_; x += 28) {
                renderer_.fillRect(x, y, 1, 1, Color{34, 38, 60});
            }
        }
        // Kenar karartması.
        renderer_.roundRectGrad(0, 0, width_, 70, 0, Color{4, 5, 11},
                                Color{4, 5, 11}, false, 0.0f);
        renderer_.endBackdrop();
    }
    // Yükselen parçacıklar.
    for (int i = 0; i < 28; ++i) {
        const float fx = std::fmod(i * 0.61803f, 1.f);
        const float speed = 14.f + static_cast<float>(i % 7) * 7.f;
        const float py = static_cast<float>(height_) -
                         std::fmod(uiTime_ * speed + i * 97.f,
                                   static_cast<float>(height_) + 20.f);
        const float tw = 0.5f + 0.5f * std::sin(uiTime_ * 1.7f + i);
        renderer_.circleA(fx * width_, py, 1.2f + (i % 3) * 0.5f,
                          (i % 4 == 0) ? Palette::violet() : Palette::accent(),
                          0.15f + 0.30f * tw);
    }
}

namespace {

// Modern gradyanlı düğme; hover'da parlar.
void gradientButton(Renderer& r, int x, int y, int w, int h, bool hover,
                    Color a, Color b) {
    const int radius = h / 2;
    r.glow(x + w * 0.5f, y + h * 0.9f, w * 0.62f, a, hover ? 0.50f : 0.26f);
    r.roundRectGrad(x, y, w, h, radius,
                    hover ? Renderer::mix(a, Color{255, 255, 255}, 0.18f) : a,
                    hover ? Renderer::mix(b, Color{255, 255, 255}, 0.18f) : b,
                    true, 1.f);
    r.roundRectBorder(x, y, w, h, radius, Color{255, 255, 255}, 0.22f, 1.f);
    r.lineA(static_cast<float>(x + radius), y + 1.5f,
            static_cast<float>(x + w - radius), y + 1.5f, Color{255, 255, 255},
            0.35f, 1.f);
}

// Sağa bakan ok (yazı tipine bağımlı glif yerine çizilmiş şekil).
void chevron(Renderer& r, float cx, float cy, float s, Color c, float width) {
    r.lineA(cx - s * 0.5f, cy - s, cx + s * 0.5f, cy, c, 1.f, width);
    r.lineA(cx + s * 0.5f, cy, cx - s * 0.5f, cy + s, c, 1.f, width);
}

}  // namespace

void App::drawHome() {
    const int pad = std::clamp(width_ / 16, 36, 96);
    const int right = width_ - pad;
    const int top = 32;
    const Color white{244, 246, 255};

    drawBackdrop();

    // ---- Üst gezinme ------------------------------------------------------
    renderer_.glow(pad + 21.f, top + 21.f, 46.f, Color{14, 221, 249}, 0.28f);
    renderer_.logo(pad, top, 42);
    renderer_.text(pad + 56, top + 2, "AIMHUB", white, 22, true, false, true);
    renderer_.text(pad + 57, top + 28, tr(cfg_, "AIM ANTRENMAN SİSTEMİ", "AIM TRAINING SYSTEM", "SISTEMA DE ENTRENAMIENTO AIM"), Palette::dim(),
                   10, true, false, true);

    const char* navLabels[3] = {"Oyna", "Ayarlar", "Hakkında"};
    const int navIds[3] = {kUiHomePlay, kUiHomeSettings, kUiHomeAbout};
    const int navW = 112;
    const int navH = 40;
    const int navGap = 10;
    const int navStart = right - (navW * 3 + navGap * 2);
    for (int i = 0; i < 3; ++i) {
        const int x = navStart + i * (navW + navGap);
        const Rect r{x, top + 1, x + navW, top + 1 + navH};
        const bool hov = isHovered(r);
        renderer_.glass(x, top + 1, navW, navH, 20,
                        hov ? Color{34, 40, 66} : Color{20, 24, 42},
                        hov ? 0.92f : 0.60f, hov ? 0.30f : 0.12f, false);
        if (hov) {
            renderer_.roundRectBorder(x, top + 1, navW, navH, 20,
                                      Palette::accent(), 0.55f, 1.f);
        }
        renderer_.text(x + navW / 2, top + 11, navLabels[i],
                       hov ? Palette::accent() : Color{190, 198, 220}, 14,
                       true, true, true);
        addButton(navIds[i], r.left, r.top, navW, navH);
    }

    // ---- Hero -------------------------------------------------------------
    const int heroTop = std::max(118, height_ / 2 - 205);
    const int titleSize = std::clamp(width_ / 17, 40, 76);
    renderer_.roundRectA(pad, heroTop, 214, 30, 15, Palette::accent(), 0.10f);
    renderer_.roundRectBorder(pad, heroTop, 214, 30, 15, Palette::accent(),
                              0.38f, 1.f);
    const float pulse = 0.5f + 0.5f * std::sin(uiTime_ * 2.4f);
    renderer_.glow(pad + 17.f, heroTop + 15.f, 11.f, Palette::accent(),
                   0.25f + 0.35f * pulse);
    renderer_.circleA(pad + 17.f, heroTop + 15.f, 3.f, Palette::accent(), 1.f);
    renderer_.text(pad + 30, heroTop + 7, tr(cfg_, "BAĞIMSIZ AIM ANTRENMANI", "STANDALONE AIM TRAINER", "ENTRENADOR AIM INDEPENDIENTE"),
                   Palette::accent(), 12, true, false, true);

    const int line1 = heroTop + 52;
    const int line2 = line1 + static_cast<int>(titleSize * 1.04f);
    renderer_.glow(pad + titleSize * 3.2f, line2 + titleSize * 0.55f,
                   titleSize * 4.2f, Palette::accent(), 0.16f);
    renderer_.text(pad, line1, tr(cfg_, "ANTRENMAN YAP", "TRAIN YOUR", "ENTRENA TU"), white, titleSize, true, false,
                   true);
    renderer_.text(pad, line2, tr(cfg_, "HASSASİYETİNİ GELİŞTİR.", "PRECISION.", "PRECISIÓN."), Palette::accent(), titleSize,
                   true, false, true);
    const int subY = line2 + static_cast<int>(titleSize * 1.32f);
    renderer_.text(pad + 2, subY,
                   tr(cfg_, "Tutarlılık kazan. Tepkini geliştir. Her atışı kontrol et.", "Build consistency. Improve reaction. Own every shot.", "Gana constancia. Mejora la reacción. Domina cada disparo."),
                   Color{150, 160, 186}, 18, false, false);

    // ---- Özellik kartları -------------------------------------------------
    const int modeCount = static_cast<int>(ModeID::Count);
    const std::string vals[3] = {std::to_string(modeCount), "RAW", "LOCAL"};
    const char* labels[3] = {tr(cfg_, "ANTRENMAN MODLARI", "TRAINING DRILLS", "MODOS DE ENTRENAMIENTO"), tr(cfg_, "FARE GİRDİSİ", "MOUSE INPUT", "ENTRADA DEL RATÓN"), tr(cfg_, "İSTATİSTİKLERİN BİLGİSAYARINDA", "STATS ON YOUR PC", "ESTADÍSTICAS EN TU PC")};
    const int cardW = std::clamp((width_ * 36 / 100 - 28) / 3, 118, 168);
    const int cardH = 78;
    const int cardY = subY + 46;
    for (int i = 0; i < 3; ++i) {
        const int x = pad + i * (cardW + 14);
        renderer_.glass(x, cardY, cardW, cardH, 16, Color{20, 24, 44}, 0.70f,
                        0.12f, false);
        renderer_.text(x + 16, cardY + 12, vals[i],
                       i == 0 ? Palette::accent() : white, 26, true, false,
                       true);
        renderer_.text(x + 16, cardY + 49, labels[i], Palette::dim(), 10, true,
                       false, true);
    }

    // ---- Ana eylem --------------------------------------------------------
    const int ctaY = std::min(height_ - 126, cardY + cardH + 34);
    const Rect play{pad, ctaY, pad + 250, ctaY + 58};
    const bool playHover = isHovered(play);
    gradientButton(renderer_, play.left, play.top, 250, 58, playHover,
                   Palette::accent(), Color{96, 165, 255});
    renderer_.text(play.left + 118, play.top + 17, tr(cfg_, "ANTRENMANA BAŞLA", "START TRAINING", "COMENZAR ENTRENAMIENTO"),
                   Color{6, 14, 20}, 16, true, true, true);
    chevron(renderer_, static_cast<float>(play.right - 34 + (playHover ? 3 : 0)),
            play.top + 29.f, 6.f, Color{6, 14, 20}, 2.4f);
    addButton(kUiHomePlay, play.left, play.top, 250, 58);

    renderer_.roundRectA(pad + 274, ctaY + 17, 58, 24, 8, Color{255, 255, 255},
                         0.07f);
    renderer_.roundRectBorder(pad + 274, ctaY + 17, 58, 24, 8,
                              Color{255, 255, 255}, 0.16f, 1.f);
    renderer_.text(pad + 303, ctaY + 20, "ENTER", Color{200, 208, 230}, 11,
                   true, true, true);
    renderer_.text(pad + 344, ctaY + 20, tr(cfg_, "hızlı başlangıç", "quick start", "inicio rápido"), Palette::dim(), 13,
                   false, false);

    // ---- Sağ: canlı arena önizlemesi -------------------------------------
    const int panelW = std::min(540, width_ * 41 / 100);
    const int panelH = std::min(480, height_ - 190);
    const int panelX = right - panelW;
    const int panelY = std::max(104, (height_ - panelH) / 2 + 6);
    renderer_.glow(panelX + panelW * 0.5f, panelY + panelH * 0.5f,
                   panelW * 0.78f, Palette::violet(), 0.20f);
    renderer_.glass(panelX, panelY, panelW, panelH, 26, Color{18, 21, 40},
                    0.78f, 0.16f, true);

    renderer_.glow(panelX + 30.f, panelY + 30.f, 13.f, Palette::accent(),
                   0.30f + 0.40f * pulse);
    renderer_.circleA(panelX + 30.f, panelY + 30.f, 3.4f, Palette::accent(), 1.f);
    renderer_.text(panelX + 44, panelY + 21, tr(cfg_, "CANLI ÖNİZLEME", "LIVE PREVIEW", "VISTA PREVIA EN VIVO"), Color{200, 208, 230},
                   12, true, false, true);
    renderer_.text(panelX + panelW - 24, panelY + 22, tr(cfg_, "ANTRENMAN ARENASI", "TRAINING ARENA", "ARENA DE ENTRENAMIENTO"),
                   Palette::dim(), 10, true, true, true);

    const int ax = panelX + 18;
    const int ay = panelY + 52;
    const int aw = panelW - 36;
    const int ah = panelH - 52 - 84;
    renderer_.roundRectGrad(ax, ay, aw, ah, 18, Color{8, 10, 24},
                            Color{17, 15, 40}, false, 1.f);
    const float acx = ax + aw * 0.5f;
    const float horizon = ay + ah * 0.44f;
    renderer_.glow(acx, horizon, aw * 0.55f, Palette::violet(), 0.30f);
    renderer_.glow(acx, horizon, aw * 0.28f, Palette::accent(), 0.16f);

    // Perspektif zemin.
    const float floorH = ay + ah - 6 - horizon;
    const float scroll = std::fmod(uiTime_ * 0.28f, 1.f);
    for (int k = 0; k < 9; ++k) {
        const float u = (static_cast<float>(k) + scroll) / 9.f;
        const float t = u * u;
        const float y = horizon + t * floorH;
        const float hw = (aw * 0.5f - 8.f) * (0.04f + t * 0.96f);
        renderer_.lineA(acx - hw, y, acx + hw, y, Palette::blue(),
                        0.05f + 0.34f * t, 1.f);
    }
    for (int k = -5; k <= 5; ++k) {
        const float bx = acx + k * (aw - 16.f) / 10.f;
        renderer_.lineA(acx + k * 3.f, horizon, bx, ay + ah - 6.f,
                        Palette::blue(), 0.22f, 1.f);
    }
    renderer_.lineA(ax + 10.f, horizon, ax + aw - 10.f, horizon,
                    Palette::accent(), 0.30f, 1.f);

    // Hareketli hedefler ve sabit nişangah.
    const float acy = ay + ah * 0.40f;
    const float tx = acx + std::sin(uiTime_ * 0.9f) * aw * 0.26f;
    const float ty = acy + std::sin(uiTime_ * 1.7f + 0.8f) * ah * 0.16f;
    renderer_.sphere(tx, ty, 26.f, Color{248, 105, 105}, false);
    renderer_.sphere(ax + aw * 0.20f + std::sin(uiTime_ * 0.7f) * 8.f,
                     ay + ah * 0.22f + std::cos(uiTime_ * 1.1f) * 7.f, 15.f,
                     Color{120, 200, 255}, false);
    renderer_.sphere(ax + aw * 0.82f + std::cos(uiTime_ * 0.8f) * 9.f,
                     ay + ah * 0.30f + std::sin(uiTime_ * 1.3f) * 6.f, 19.f,
                     Color{251, 191, 36}, false);
    renderer_.sphere(ax + aw * 0.66f, ay + ah * 0.70f + std::sin(uiTime_) * 5.f,
                     12.f, Palette::violet(), false);
    renderer_.crosshair(acx, acy, Color{236, 255, 250}, 5, 9, 2);
    renderer_.ringA(acx, acy, 20.f + 2.f * pulse, Palette::accent(), 0.55f, 1.4f);

    // Alt bilgi: mod rozetleri.
    const char* tags[3] = {"GRIDSHOT", "TRACKING", "FLICK"};
    const Color tagColors[3] = {Palette::red(), Palette::accent(), Palette::gold()};
    int tx0 = panelX + 20;
    for (int i = 0; i < 3; ++i) {
        const int tw = 24 + static_cast<int>(std::string(tags[i]).size()) * 8;
        renderer_.roundRectA(tx0, panelY + panelH - 72, tw, 26, 13,
                             Color{255, 255, 255}, 0.07f);
        renderer_.circleA(tx0 + 13.f, panelY + panelH - 59.f, 3.f, tagColors[i], 1.f);
        renderer_.text(tx0 + 23, panelY + panelH - 66, tags[i],
                       Color{200, 208, 230}, 11, true, false, true);
        tx0 += tw + 8;
    }
    renderer_.text(panelX + 22, panelY + panelH - 36,
                   tr(cfg_, "Oyunlara müdahale yok. Hesap yok. Sadece antrenman.", "No game injection. No account. Just practice.", "Sin inyección en juegos. Sin cuenta. Solo práctica."),
                   Palette::dim(), 13, false, false);

    // ---- Alt durum çubuğu -------------------------------------------------
    renderer_.lineA(static_cast<float>(pad), static_cast<float>(height_ - 46),
                    static_cast<float>(right), static_cast<float>(height_ - 46),
                    Color{255, 255, 255}, 0.07f, 1.f);
    renderer_.glow(pad + 5.f, height_ - 22.f, 9.f, Palette::accent(), 0.5f);
    renderer_.circleA(pad + 5.f, height_ - 22.f, 3.f, Palette::accent(), 1.f);
    renderer_.text(pad + 18, height_ - 30, tr(cfg_, "SİSTEM HAZIR", "SYSTEM READY", "SISTEMA LISTO"), Palette::sub(), 11,
                   true, false, true);

    const Rect exitBtn{right - 70, height_ - 38, right, height_ - 10};
    const bool exitHover = isHovered(exitBtn);
    renderer_.roundRectA(exitBtn.left, exitBtn.top, 70, 28, 14,
                         Palette::red(), exitHover ? 0.24f : 0.10f);
    renderer_.roundRectBorder(exitBtn.left, exitBtn.top, 70, 28, 14,
                              Palette::red(), exitHover ? 0.8f : 0.4f, 1.f);
    renderer_.text(exitBtn.left + 35, exitBtn.top + 6, tr(cfg_, "ÇIKIŞ", "EXIT", "SALIR"), Palette::red(),
                   11, true, true, true);
    addButton(kUiHomeExit, exitBtn.left, exitBtn.top, 70, 28);
    renderer_.text(right - 270, height_ - 29, tr(cfg_, "AIMHUB  /  BAĞIMSIZ ANTRENMAN", "AIMHUB  /  STANDALONE TRAINER", "AIMHUB  /  ENTRENADOR INDEPENDIENTE"),
                   Palette::dim(), 10, false, true, true);
}

void App::drawAbout() {
    const int w = std::min(720, width_ - 80);
    const int h = std::min(500, height_ - 80);
    const int x = (width_ - w) / 2;
    const int y = (height_ - h) / 2;

    renderer_.card(x, y, w, h, 18, Palette::panel(), Palette::border(), true);
    renderer_.accentLine(x + 18, y + 2, w - 36, Palette::accent(), 2);

    renderer_.text(x + w / 2, y + 30, "HAKKINDA", Palette::text(), 38,
                   true, true, true);
    renderer_.text(x + w / 2, y + 76, tr(cfg_, "AIMHUB  /  HAFİF AIM ANTRENMANI", "AIMHUB  /  LIGHTWEIGHT AIM WARMUP", "AIMHUB  /  CALENTAMIENTO AIM LIGERO"),
                   Palette::accent(), 14, true, true, true);
    renderer_.accentLine(x + w / 2 - 120, y + 104, 240,
                         Palette::borderSoft(), 1);

    char modeLine[128];
    std::snprintf(modeLine, sizeof(modeLine),
                  tr(cfg_, "Hedefi merkeze getirip sol tıkla vurursun. %d mod, 5 sekme,", "Center your crosshair on a target and left-click. %d modes, 5 tabs,", "Centra la mira en un objetivo y haz clic izquierdo. %d modos, 5 pestañas,"),
                  static_cast<int>(ModeID::Count));
    const char* lines[] = {
        tr(cfg_, "AIMHUB, oyunlardan bağımsız çalışan bir aim antrenman", "AIMHUB is a standalone aim training", "AIMHUB es un simulador de entrenamiento de puntería independiente"),
        tr(cfg_, "simülasyonudur. Harici oyun süreçlerine müdahale etmez.", "simulation. It does not interfere with external game processes.", "No interfiere con procesos de juegos externos."),
        "",
        tr(cfg_, "Raw Input ile fare hareketi kamerayı döndürür.", "Mouse movement controls the camera through Raw Input.", "El movimiento del ratón controla la cámara mediante Raw Input."),
        modeLine,
        tr(cfg_, "Flick, tracking, reaction ve hassasiyet çalışmaları içerir.", "Includes flick, tracking, reaction, and precision drills.", "Incluye ejercicios de flick, tracking, reacción y precisión."),
        tr(cfg_, "Ayarlar ve kişisel rekorlar yerel INI dosyasında saklanır.", "Settings and personal records are stored in a local INI file.", "Los ajustes y récords personales se guardan en un archivo INI local."),
        "",
        tr(cfg_, "Windows masaüstü  |  C++17  |  Win32 çizici", "Windows desktop  |  C++17  |  Win32 renderer", "Escritorio Windows  |  C++17  |  Renderizador Win32")
    };
    int lineY = y + 130;
    for (const char* line : lines) {
        renderer_.text(x + 44, lineY, line,
                       line[0] == '\0' ? Palette::dim() : Palette::sub(),
                       12, false, false, false);
        lineY += 24;
    }

    const int btnW = 180;
    const int btnX = x + (w - btnW) / 2;
    const int btnY = y + h - 70;
    const Rect button{btnX, btnY, btnX + btnW, btnY + 40};
    const bool hov = isHovered(button);
    renderer_.card(btnX, btnY, btnW, 40, 10,
                   hov ? Palette::panelHi() : Palette::panel(),
                   hov ? Palette::accent() : Palette::border(), false);
    renderer_.text(btnX + btnW / 2, btnY + 12, "GERİ  [ESC]",
                   Palette::accent(), 14, true, true, true);
    addButton(kUiAboutBack, btnX, btnY, btnW, 40);
}

void App::drawMenu() {
    const Color white{244, 246, 255};
    const int totalModes = static_cast<int>(ModeID::Count);
    const int selected = std::clamp(static_cast<int>(selectedMode_), 0,
                                    totalModes - 1);
    const Color modeColor = kModeAccent[selected];
    const int pad = std::clamp(width_ / 18, 28, 84);
    const int right = width_ - pad;
    const int headerY = 28;
    const int footerY = height_ - 44;
    const int contentY = 98;
    const int contentH = footerY - 18 - contentY;
    const bool showPreview = width_ >= 940 && height_ >= 600;
    const int listW = showPreview ? (right - pad) * 43 / 100 : right - pad;
    const int infoX = pad + listW + 20;
    const int infoW = right - infoX;
    const float pulse = 0.5f + 0.5f * std::sin(uiTime_ * 2.4f);

    // ---- Başlık -----------------------------------------------------------
    renderer_.glow(pad + 20.f, headerY + 20.f, 44.f, Color{14, 221, 249}, 0.26f);
    renderer_.logo(pad, headerY, 40);
    renderer_.text(pad + 54, headerY + 1, "TRAINING LIBRARY", white, 20, true,
                   false, true);
    renderer_.text(pad + 55, headerY + 27,
                   std::to_string(totalModes) + " DISTINCT DRILLS  /  PICK ONE AND GO",
                   Palette::dim(), 10, true, false, true);

    const Rect backRect{right - 112, headerY, right, headerY + 40};
    const Rect settingsRect{right - 112 - 10 - 132, headerY,
                            right - 112 - 10, headerY + 40};
    const Rect pillRects[2] = {settingsRect, backRect};
    const char* pillLabels[2] = {"SETTINGS", "HOME"};
    for (int i = 0; i < 2; ++i) {
        const Rect& r = pillRects[i];
        const bool hov = isHovered(r);
        const int pw = static_cast<int>(r.right - r.left);
        renderer_.glass(r.left, r.top, pw, 40, 20,
                        hov ? Color{34, 40, 66} : Color{20, 24, 42},
                        hov ? 0.92f : 0.60f, hov ? 0.30f : 0.12f, false);
        if (hov) {
            renderer_.roundRectBorder(r.left, r.top, pw, 40, 20,
                                      Palette::accent(), 0.55f, 1.f);
        }
        const Color tc = hov ? Palette::accent() : Color{190, 198, 220};
        if (i == 1) {
            renderer_.lineA(r.left + 24.f, r.top + 14.f, r.left + 18.f,
                            r.top + 20.f, tc, 1.f, 2.f);
            renderer_.lineA(r.left + 18.f, r.top + 20.f, r.left + 24.f,
                            r.top + 26.f, tc, 1.f, 2.f);
            renderer_.text(r.left + 64, r.top + 11, pillLabels[i], tc, 13, true,
                           true, true);
        } else {
            renderer_.text(r.left + pw / 2, r.top + 11, pillLabels[i], tc, 13,
                           true, true, true);
        }
    }
    addButton(kUiMenuSettings, settingsRect.left, settingsRect.top,
              static_cast<int>(settingsRect.right - settingsRect.left), 40);
    addButton(kUiHomeBack, backRect.left, backRect.top, 112, 40);

    // ---- Sol: mod listesi -------------------------------------------------
    renderer_.glass(pad, contentY, listW, contentH, 24, Color{17, 20, 38},
                    0.80f, 0.14f, true);
    const char* pageNames[2] = {"KLASİK", "YÜRÜYÜŞ"};
    const int tabW = (listW - 28 - 8) / 2;
    for (int p = 0; p < 2; ++p) {
        const int tx = pad + 14 + p * (tabW + 8);
        const bool active = p == menuPage_;
        renderer_.roundRectA(tx, contentY + 10, tabW, 30, 10,
                             active ? Palette::accent() : Color{255, 255, 255},
                             active ? 0.20f : 0.05f);
        renderer_.text(tx + tabW / 2, contentY + 17, pageNames[p],
                       active ? Palette::accent() : Palette::sub(), 13, true,
                       true, true);
        addButton(kUiMenuPageBase + p, tx, contentY + 10, tabW, 30);
    }

    const int rowsTop = contentY + 50;
    const int rowsBottom = contentY + contentH - (showPreview ? 14 : 72);
    const int rowStep = std::clamp((rowsBottom - rowsTop) / 10, 34, 54);
    const int rowH = rowStep - 6;
    int rowY = rowsTop;
    for (int index = menuPage_ * 10;
         index < std::min(totalModes, menuPage_ * 10 + 10); ++index) {
        const ModeID id = static_cast<ModeID>(index);
        const bool isSel = index == selected;
        const float hover = modeHover_[index];
        const int rx = pad + 14;
        const int rw = listW - 28;
        const Rect hit{rx, rowY, rx + rw, rowY + rowH};
        modeItemRects_[index] = hit;
        const Color mc = kModeAccent[index];

        if (isSel) {
            renderer_.glow(rx + rw * 0.5f, rowY + rowH * 0.5f, rw * 0.55f, mc,
                           0.18f);
            renderer_.roundRectGrad(rx, rowY, rw, rowH, 14,
                                    Renderer::mix(Color{22, 26, 48}, mc, 0.26f),
                                    Renderer::mix(Color{18, 21, 40}, mc, 0.12f),
                                    true, 1.f);
            renderer_.roundRectBorder(rx, rowY, rw, rowH, 14, mc, 0.80f, 1.f);
        } else {
            renderer_.roundRectA(rx, rowY, rw, rowH, 14,
                                 Color{255, 255, 255}, 0.035f + 0.07f * hover);
            if (hover > 0.05f) {
                renderer_.roundRectBorder(rx, rowY, rw, rowH, 14, mc,
                                          0.35f * hover, 1.f);
            }
        }

        // Tuş rozeti.
        const int badge = std::min(30, rowH - 10);
        const int bx = rx + 12;
        const int by = rowY + (rowH - badge) / 2;
        if (isSel) {
            renderer_.roundRectGrad(bx, by, badge, badge, 9, mc,
                                    Renderer::shade(mc, 0.72f), false, 1.f);
        } else {
            renderer_.roundRectA(bx, by, badge, badge, 9, Color{255, 255, 255},
                                 0.08f);
        }
        renderer_.text(bx + badge / 2, by + badge / 2 - 8,
                       modeKeyLabel(index), isSel ? Color{8, 10, 20} : Palette::sub(),
                       14, true, true, true);

        // Ad ve etiket.
        const int textX = bx + badge + 14;
        renderer_.text(textX, rowY + (rowH >= 40 ? 5 : 2), modeName(id, cfg_),
                       isSel ? white : Color{214, 220, 238}, 16, true, false,
                       true);
        if (rowH >= 40) {
            renderer_.text(textX, rowY + rowH - 17, tr(cfg_, kModeTags[index], kModeTagsEn[index], kModeTagsEs[index]),
                           isSel ? mc : Palette::dim(), 10, true, false, true);
        }

        // Kişisel rekor.
        const int bestScore = cfg_.getInt(modeBestKey(id), 0);
        char bestText[24];
        if (bestScore > 0) {
            std::snprintf(bestText, sizeof(bestText), "%d", bestScore);
        } else {
            std::snprintf(bestText, sizeof(bestText), "-");
        }
        renderer_.textMono(rx + rw - 18 - static_cast<int>(std::string(bestText).size()) * 4,
                           rowY + rowH / 2 - 8, bestText,
                           bestScore > 0 ? (isSel ? white : Palette::sub())
                                         : Palette::dim(),
                           13, true, true);
        addButton(kUiModeBase + index, hit.left, hit.top, rw, rowH);
        rowY += rowStep;
    }

    // ---- Sağ: seçili mod ayrıntısı ---------------------------------------
    auto startButton = [&](int x, int y, int w, int h) {
        const Rect r{x, y, x + w, y + h};
        const bool hov = isHovered(r);
        gradientButton(renderer_, x, y, w, h, hov, modeColor,
                       Renderer::mix(modeColor, Palette::violet(), 0.45f));
        renderer_.text(x + w / 2 - 8, y + h / 2 - 10, "START DRILL",
                       Color{6, 12, 18}, 16, true, true, true);
        chevron(renderer_, static_cast<float>(x + w - 34 + (hov ? 3 : 0)),
                y + h / 2.f, 6.f, Color{6, 12, 18}, 2.4f);
        addButton(kUiMenuStart, x, y, w, h);
    };

    if (showPreview) {
        renderer_.glow(infoX + infoW * 0.5f, contentY + contentH * 0.35f,
                       infoW * 0.7f, modeColor, 0.14f);
        renderer_.glass(infoX, contentY, infoW, contentH, 24, Color{17, 20, 38},
                        0.80f, 0.14f, true);

        renderer_.text(infoX + 26, contentY + 20, "SELECTED DRILL",
                       Palette::dim(), 11, true, false, true);
        const int titleY = contentY + 42;
        renderer_.text(infoX + 26, titleY, modeName(static_cast<ModeID>(selected), cfg_),
                       white, 34, true, false, true);
        const std::string tag = tr(cfg_, kModeTags[selected], kModeTagsEn[selected], kModeTagsEs[selected]);
        const int tagW = 28 + static_cast<int>(tag.size()) * 8;
        renderer_.roundRectA(infoX + infoW - 26 - tagW, titleY + 10, tagW, 28, 14,
                             modeColor, 0.14f);
        renderer_.roundRectBorder(infoX + infoW - 26 - tagW, titleY + 10, tagW,
                                  28, 14, modeColor, 0.55f, 1.f);
        renderer_.text(infoX + infoW - 26 - tagW / 2, titleY + 16, tag, modeColor,
                       11, true, true, true);

        // Canlı arena.
        const int ax = infoX + 22;
        const int ay = titleY + 62;
        const int aw = infoW - 44;
        const int ah = std::clamp(contentH * 36 / 100, 130, 210);
        renderer_.roundRectGrad(ax, ay, aw, ah, 18, Color{8, 10, 24},
                                Color{17, 15, 40}, false, 1.f);
        const float acx = ax + aw * 0.5f;
        const float acy = ay + ah * 0.5f;
        renderer_.glow(acx, acy, aw * 0.42f, modeColor, 0.22f);
        for (int gx = 1; gx < 6; ++gx) {
            const int xx = ax + aw * gx / 6;
            renderer_.lineA(static_cast<float>(xx), ay + 12.f,
                            static_cast<float>(xx), ay + ah - 12.f,
                            Color{255, 255, 255}, 0.035f, 1.f);
        }
        for (int gy = 1; gy < 4; ++gy) {
            const int yy = ay + ah * gy / 4;
            renderer_.lineA(ax + 12.f, static_cast<float>(yy), ax + aw - 12.f,
                            static_cast<float>(yy), Color{255, 255, 255},
                            0.035f, 1.f);
        }
        const float targetR = std::clamp(infoW * 0.075f, 20.f, 32.f) *
                              (1.f + 0.03f * pulse);
        renderer_.ringA(acx, acy, targetR * 2.3f, modeColor, 0.22f, 1.f);
        renderer_.ringA(acx, acy, targetR * 1.65f, modeColor, 0.40f, 1.f);
        renderer_.sphere(acx, acy, targetR, modeColor, false);
        renderer_.crosshair(acx, acy, Color{240, 250, 255}, 7, 14, 2);
        const float orbit = uiTime_ * 0.7f + selected * 0.31f;
        const float orbitR = targetR * 2.9f;
        renderer_.sphere(acx + std::cos(orbit) * orbitR,
                         acy + std::sin(orbit) * orbitR * 0.5f, targetR * 0.24f,
                         Palette::blue(), false);
        renderer_.sphere(acx + std::cos(orbit + 2.4f) * orbitR * 0.85f,
                         acy + std::sin(orbit + 2.4f) * orbitR * 0.6f,
                         targetR * 0.17f, Palette::gold(), false);

        // Açıklama.
        const int descY = ay + ah + 20;
        renderer_.text(infoX + 26, descY, "TRAINING FOCUS", Palette::dim(), 11,
                       true, false, true);
        const std::string description = tr(cfg_, kModeDescriptions[selected], kModeDescriptionsEn[selected], kModeDescriptionsEs[selected]);
        std::vector<std::string> descLines;
        std::string remaining = description;
        const int maxChars = std::clamp((infoW - 52) / 8, 24, 64);
        while (!remaining.empty() && descLines.size() < 3u) {
            if (static_cast<int>(remaining.size()) <= maxChars) {
                descLines.push_back(remaining);
                remaining.clear();
            } else {
                size_t cut = remaining.rfind(' ', static_cast<size_t>(maxChars));
                if (cut == std::string::npos || cut == 0) {
                    cut = static_cast<size_t>(maxChars);
                }
                descLines.push_back(remaining.substr(0, cut));
                remaining = remaining.substr(cut);
                while (!remaining.empty() && remaining.front() == ' ') {
                    remaining.erase(remaining.begin());
                }
            }
        }
        for (size_t i = 0; i < descLines.size(); ++i) {
            renderer_.text(infoX + 26, descY + 20 + static_cast<int>(i) * 21,
                           descLines[i], Color{176, 186, 210}, 15, false, false);
        }

        // Metrikler ve başlat düğmesi.
        const int btnH = 52;
        const int btnY = contentY + contentH - 26 - btnH;
        const int metricY = btnY - 14 - 58;
        const int metricW = (infoW - 52 - 12) / 2;
        for (int i = 0; i < 2; ++i) {
            const int mx = infoX + 26 + i * (metricW + 12);
            renderer_.glass(mx, metricY, metricW, 58, 14, Color{24, 28, 50},
                            0.70f, 0.10f, false);
            renderer_.text(mx + 16, metricY + 10, i == 0 ? "PERSONAL BEST" : "SESSION",
                           Palette::dim(), 10, true, false, true);
            char buf[32];
            if (i == 0) {
                std::snprintf(buf, sizeof(buf), "%d",
                              cfg_.getInt(modeBestKey(static_cast<ModeID>(selected)), 0));
            } else {
                std::snprintf(buf, sizeof(buf), "%d SEC", cfg_.getInt("duration", 45));
            }
            renderer_.textMono(mx + 16, metricY + 29, buf,
                               i == 0 ? modeColor : white, 16, true, false);
        }
        startButton(infoX + 26, btnY, infoW - 52, btnH);
    } else {
        const int startW = std::min(260, listW - 36);
        startButton(pad + (listW - startW) / 2,
                    contentY + contentH - 64, startW, 48);
    }

    // ---- Alt: klavye kısayolları -----------------------------------------
    const char* hints[][2] = {{"1-0", "SELECT"}, {"UP DN", "BROWSE"},
                              {"PGDN", "SAYFA"}, {"ENTER", "START"}, {"S", "SETTINGS"},
                              {"ESC", "BACK"}};
    int hintX = pad;
    for (const auto& hint : hints) {
        const int keyW = 22 + static_cast<int>(std::string(hint[0]).size()) * 8;
        renderer_.roundRectA(hintX, footerY, keyW, 26, 8, Color{255, 255, 255},
                             0.08f);
        renderer_.roundRectBorder(hintX, footerY, keyW, 26, 8,
                                  Color{255, 255, 255}, 0.16f, 1.f);
        renderer_.text(hintX + keyW / 2, footerY + 5, hint[0],
                       Color{214, 220, 238}, 12, true, true, true);
        renderer_.text(hintX + keyW + 8, footerY + 5, hint[1], Palette::dim(),
                       12, true, false, true);
        hintX += keyW + 16 + static_cast<int>(std::string(hint[1]).size()) * 8 + 14;
    }
}

void App::drawSettings() {
    const int pad = std::clamp(width_ / 14, 28, 90);
    const bool sidebarLayout = width_ >= 1080 && height_ >= 680;
    const char* tabNames[6] = {"AIM", "MODLAR", "NIŞANGAH", "RENKLER",
                               "GÖRÜNÜM", "DİL"};
    const char* tabDescriptions[6] = {
        "Kamera ve hassasiyet", "Antrenman parametreleri",
        "Nişangahını kişiselleştir", "Hedef ve dünya paleti",
        "Sahne ve arayüz efektleri", "Arayüz dilini seç"};

    renderer_.accentLine(pad, 30, 32, Palette::accent(), 3);
    renderer_.text(pad + 44, 18, tr(cfg_, "AYAR MERKEZİ", "SETTINGS CENTER", "CENTRO DE AJUSTES"), Palette::dim(), 10,
                   true, false);
    renderer_.text(pad + 42, 34, tr(cfg_, "AYARLAR", "SETTINGS", "AJUSTES"), Palette::text(), 30, true, false);
    renderer_.text(pad + 44, 68,
                   tr(cfg_, "Antrenman deneyimini kendi oyun tarzına göre düzenle.", "Customize your training experience to match your play style.", "Personaliza tu experiencia de entrenamiento a tu estilo de juego."),
                   Palette::sub(), 11, false, false);

    const Rect backBtn{width_ - pad - 140, 26, width_ - pad, 66};
    const bool backHover = isHovered(backBtn);
    renderer_.card(backBtn.left, backBtn.top, 140, 40, 10,
                   backHover ? Palette::panelHi() : Palette::panel(),
                   backHover ? Palette::accent() : Palette::border(), false);
    renderer_.text((backBtn.left + backBtn.right) / 2, backBtn.top + 13,
                   "ESC  GERİ", Palette::accent(), 13, true, true);
    addButton(kUiBack, backBtn.left, backBtn.top, 140, 40);

    int contentX = pad;
    int contentY = 148;
    int contentW = width_ - 2 * pad;
    if (sidebarLayout) {
        const int navW = 190;
        const int navGap = 18;
        contentX = pad + navW + navGap;
        contentY = 104;
        contentW = width_ - pad - contentX;

        renderer_.card(pad, contentY, navW, height_ - contentY - 54, 14,
                       Palette::panel(), Palette::borderSoft(), true);
        renderer_.text(pad + 16, contentY + 18, tr(cfg_, "KATEGORİLER", "CATEGORIES", "CATEGORÍAS"),
                       Palette::dim(), 10, true, false);

        const int navItemY = contentY + 42;
        const int navItemH = 64;
        const int navGapY = 8;
        for (int i = 0; i < 6; ++i) {
            const int y = navItemY + i * (navItemH + navGapY);
            const Rect rect{pad + 10, y, pad + navW - 10, y + navItemH};
            const bool active = settingsTab_ == i;
            const bool hov = isHovered(rect);
            renderer_.card(rect.left, rect.top, rect.right - rect.left,
                           rect.bottom - rect.top, 9,
                           active ? Renderer::shade(Palette::accentDim(), 0.72f)
                                  : (hov ? Palette::panelHi() : Palette::panel()),
                           active ? Palette::accent()
                                  : (hov ? Palette::border() : Palette::borderSoft()),
                           false);
            renderer_.line(rect.left + 7, rect.top + 13, rect.left + 7,
                           rect.bottom - 13,
                           active ? Palette::accent() : Palette::border(),
                           active ? 3 : 1);
            char indexLabel[8];
            std::snprintf(indexLabel, sizeof(indexLabel), "%02d", i + 1);
            renderer_.textMono(rect.left + 20, rect.top + 10, indexLabel,
                               active ? Palette::accent() : Palette::dim(),
                               10, true, false);
            renderer_.text(rect.left + 48, rect.top + 9, tabNames[i],
                           active ? Palette::text() : Palette::sub(),
                           12, true, false);
            renderer_.text(rect.left + 48, rect.top + 33, tabDescriptions[i],
                           Palette::dim(), 9, false, false);
            if (active) {
                renderer_.circle(rect.right - 15, rect.top + navItemH / 2,
                                 3.f, Palette::accent(), Palette::accent(), 0);
            }
            addButton(kUiSettingsTabBase + i, rect.left, rect.top,
                      rect.right - rect.left, rect.bottom - rect.top);
        }

        const int statusY = height_ - 166;
        renderer_.card(pad + 10, statusY, navW - 20, 92, 9,
                       Renderer::shade(Palette::panel(), 1.12f),
                       Palette::borderSoft(), false);
        renderer_.text(pad + 22, statusY + 12, tr(cfg_, "AKTİF AYARLAR", "ACTIVE SETTINGS", "AJUSTES ACTIVOS"),
                       Palette::dim(), 9, true, false);
        char sensText[32];
        char fovText[24];
        std::snprintf(sensText, sizeof(sensText), "SENS  %.4f", sensitivity_);
        std::snprintf(fovText, sizeof(fovText), "FOV   %.0f°", fov_);
        renderer_.textMono(pad + 22, statusY + 34, sensText,
                           Palette::accent(), 12, true, false);
        renderer_.textMono(pad + 22, statusY + 56, fovText,
                           Palette::text(), 11, true, false);
        renderer_.text(pad + 22, statusY + 76, tr(cfg_, "Değişiklikler otomatik kaydolur", "Changes are saved automatically", "Los cambios se guardan automáticamente"),
                       Palette::dim(), 8, false, false);
    } else {
        const int tabY = 92;
        const int tabH = 40;
        const int tabW = std::clamp((width_ - 2 * pad - 50) / 6, 72, 150);
        for (int i = 0; i < 6; ++i) {
            const int tx = pad + i * (tabW + 10);
            const Rect rect{tx, tabY, tx + tabW, tabY + tabH};
            const bool active = settingsTab_ == i;
            const bool hov = isHovered(rect);
            renderer_.card(tx, tabY, tabW, tabH, 10,
                           active ? Palette::accent()
                                  : (hov ? Palette::panelHi() : Palette::panel()),
                           active ? Palette::accent()
                                  : (hov ? Palette::accent() : Palette::borderSoft()),
                           false);
            renderer_.text(tx + tabW / 2, tabY + 13, tabNames[i],
                           active ? Palette::bg()
                                  : (hov ? Palette::text() : Palette::sub()),
                           12, true, true);
            addButton(kUiSettingsTabBase + i, tx, tabY, tabW, tabH);
        }
        renderer_.text(width_ - pad, tabY + 14,
                       "← → SEKME     ESC / GERİ", Palette::dim(), 10,
                       false, true);
        contentY = tabY + tabH + 16;
    }

    const int contentH = std::max(220, height_ - contentY - 54);
    renderer_.card(contentX, contentY, contentW, contentH, 14,
                   Palette::panel(), Palette::borderSoft(), true);

    const int innerX = contentX + 24;
    const int innerW = contentW - 48;
    const bool wide = innerW >= 740;
    const int leftW = wide ? (innerW - 26) / 2 : innerW;
    const int rightX = wide ? innerX + leftW + 26 : innerX;
    const int rightW = wide ? leftW : innerW;

    auto sectionTitle = [&](const char* title, int x, int y, int w) {
        renderer_.text(x, y, title, Palette::sub(), 11, true, false);
        renderer_.accentLine(x, y + 18, w, Palette::borderSoft(), 1);
    };

    auto slider = [&](int id, int x, int y, int w, const char* label,
                      const std::string& value, float fraction,
                      float min, float max, float step) {
        const float t = std::clamp(fraction, 0.f, 1.f);
        renderer_.text(x, y, label, Palette::sub(), 12, true, false);
        renderer_.textMono(x + w - static_cast<int>(value.size() * 7.3f), y, value,
                           Palette::text(), 12, true, false);
        const int ty = y + 21;
        renderer_.roundRectA(x, ty, w, 6, 3, Color{255, 255, 255}, 0.10f);
        if (t > 0.f) {
            renderer_.roundRectGrad(x, ty, std::max(6, static_cast<int>(t * w)), 6,
                                    3, Palette::accent(), Palette::blue(), true,
                                    1.f);
        }
        renderer_.glow(x + t * w, ty + 3.f, 15.f, Palette::accent(), 0.40f);
        renderer_.circle(x + t * w, ty + 3.f, 7.f, Color{240, 250, 255},
                         Palette::accent(), 2);
        addSlider(id, x - 6, ty - 8, w + 12, 22, min, max, step);
    };

    auto button = [&](int id, int x, int y, int w, int h, const char* label,
                      Color textColor, Color borderColor) {
        const Rect rect{x, y, x + w, y + h};
        const bool hov = isHovered(rect);
        renderer_.card(x, y, w, h, 8,
                       hov ? Palette::panelHi() : Palette::panel(),
                       hov ? Palette::accent() : borderColor, false);
        renderer_.text(x + w / 2, y + (h > 30 ? 10 : 7), label, textColor,
                       12, true, true);
        addButton(id, x, y, w, h);
    };

    char buffer[96];

    if (settingsTab_ == 0) {
        sectionTitle(tr(cfg_, "KAMERA VE TUR", "CAMERA & ROUND", "CÁMARA Y RONDA"), innerX, contentY + 22, leftW);
        std::snprintf(buffer, sizeof(buffer), "%.4f", sensitivity_);
        slider(kUiSens, innerX, contentY + 50, leftW, tr(cfg_, "SENSİTİVİTE", "SENSITIVITY", "SENSIBILIDAD"), buffer,
               std::clamp((sensitivity_ - 0.0005f) / (0.006f - 0.0005f), 0.f, 1.f),
               0.0005f, 0.006f, 0.0001f);
        std::snprintf(buffer, sizeof(buffer), "%.0f DEG", fov_);
        slider(kUiFov, innerX, contentY + 100, leftW, "FOV", buffer,
               (fov_ - 60.f) / 60.f, 60.f, 120.f, 1.f);
        std::snprintf(buffer, sizeof(buffer), "%d SN", cfg_.getInt("duration", 45));
        slider(kUiDuration, innerX, contentY + 150, leftW, tr(cfg_, "TUR SÜRESİ", "ROUND DURATION", "DURACIÓN DE LA RONDA"), buffer,
               (cfg_.getInt("duration", 45) - 10.f) / 110.f, 10.f, 120.f, 5.f);
        std::snprintf(buffer, sizeof(buffer), "%.1f SN",
                      cfg_.getFloat("countdown", 3.f));
        slider(kUiCountdown, innerX, contentY + 200, leftW, tr(cfg_, "GERİ SAYIM", "COUNTDOWN", "CUENTA REGRESIVA"), buffer,
               (cfg_.getFloat("countdown", 3.f) - 0.f) / 6.f, 0.f, 6.f, 0.5f);

        sectionTitle(tr(cfg_, "EKSEN AYARLARI", "AXIS SETTINGS", "AJUSTES DE EJES"), rightX, contentY + 22, rightW);
        std::snprintf(buffer, sizeof(buffer), "x%.2f",
                      cfg_.getFloat("sens_x", 1.f));
        slider(kUiSensX, rightX, contentY + 50, rightW, tr(cfg_, "YATAY SENS", "HORIZONTAL SENS", "SENS HORIZONTAL"), buffer,
               (cfg_.getFloat("sens_x", 1.f) - 0.25f) / 2.75f,
               0.25f, 3.f, 0.05f);
        std::snprintf(buffer, sizeof(buffer), "x%.2f",
                      cfg_.getFloat("sens_y", 1.f));
        slider(kUiSensY, rightX, contentY + 100, rightW, tr(cfg_, "DİKEY SENS", "VERTICAL SENS", "SENS VERTICAL"), buffer,
               (cfg_.getFloat("sens_y", 1.f) - 0.25f) / 2.75f,
               0.25f, 3.f, 0.05f);
        const bool invertY = cfg_.getBool("invert_y", false);
        button(kUiInvertY, rightX, contentY + 150, rightW, 34,
               invertY ? tr(cfg_, "DİKEY EKSEN: TERS", "VERTICAL AXIS: INVERTED", "EJE VERTICAL: INVERTIDO") : tr(cfg_, "DİKEY EKSEN: NORMAL", "VERTICAL AXIS: NORMAL", "EJE VERTICAL: NORMAL"),
               invertY ? Palette::accent() : Palette::sub(),
               invertY ? Palette::accent() : Palette::border());

        const int infoY = contentY + 204;
        const int infoH = std::min(150, std::max(96, contentY + contentH - 74 - infoY));
        renderer_.card(rightX, infoY, rightW, infoH, 10,
                       Renderer::shade(Palette::panel(), 1.08f),
                       Palette::borderSoft(), false);
        renderer_.text(rightX + 18, infoY + 16, tr(cfg_, "KAMERA KURALLARI", "CAMERA CONTROLS", "CONTROLES DE CÁMARA"),
                       Palette::text(), 14, true, false);
        const int principleCount = infoH >= 140 ? 5 : 2;
        const int lineStep = infoH >= 140 ? 20 : 18;
        for (int i = 0; i < principleCount; ++i) {
            renderer_.text(rightX + 18, infoY + 44 + i * lineStep, tr(cfg_, kPrinciples[i], kPrinciplesEn[i], kPrinciplesEs[i]),
                           Palette::sub(), 12, false, false);
        }

        button(kUiReset, innerX, contentY + contentH - 58, 190, 34,
               tr(cfg_, "VARSAYILANLARA DÖN", "RESTORE DEFAULTS", "RESTAURAR VALORES PREDETERMINADOS"), Palette::sub(), Palette::border());
        renderer_.text(innerX + 206, contentY + contentH - 49,
                       "Değişiklikler anında kaydedilir.",
                       Palette::dim(), 11, false, false);
    } else if (settingsTab_ == 1) {
        sectionTitle("MOD PARAMETRELERİ", innerX, contentY + 20, innerW);
        const int sliderCount = static_cast<int>(
            sizeof(kModeSliders) / sizeof(kModeSliders[0]));
        const int pages = (sliderCount + kModeSlidersPerPage - 1) /
                          kModeSlidersPerPage;
        for (int p = 0; p < pages; ++p) {
            const int bx = innerX + innerW - 30 - (pages - p) * 30;
            const Rect rect{bx, contentY + 14, bx + 26, contentY + 40};
            const bool active = settingsModPage_ == p;
            const bool hov = isHovered(rect);
            renderer_.card(bx, rect.top, 26, 26, 7,
                           active ? Palette::accent()
                                  : (hov ? Palette::panelHi() : Palette::panel()),
                           active ? Palette::accent() : Palette::border(), false);
            renderer_.text(bx + 13, rect.top + 5, std::to_string(p + 1),
                           active ? Palette::bg() : Palette::sub(),
                           12, true, true, true);
            addButton(kUiModPageBase + p, bx, rect.top, 26, 26);
        }

        const int first = settingsModPage_ * kModeSlidersPerPage;
        const int last = std::min(first + kModeSlidersPerPage, sliderCount);
        const int colW = (innerW - 24) / 2;
        const int rowStep = std::clamp((contentH - 100) / 5, 54, 72);
        for (int i = first; i < last; ++i) {
            const int offset = i - first;
            const int col = offset % 2;
            const int row = offset / 2;
            const int x = innerX + col * (colW + 24);
            const int y = contentY + 70 + row * rowStep;
            const auto& def = kModeSliders[i];
            const float value = cfg_.getFloat(
                def.key, (def.min + def.max) * 0.5f);
            if (def.step < 1.f) {
                std::snprintf(buffer, sizeof(buffer), "%.2f", value);
            } else {
                std::snprintf(buffer, sizeof(buffer), "%.0f", value);
            }
            slider(kUiModSliderBase + i, x, y, colW, def.label, buffer,
                   (value - def.min) / (def.max - def.min),
                   def.min, def.max, def.step);
        }

        button(kUiReset, innerX, contentY + contentH - 58, 190, 34,
               tr(cfg_, "VARSAYILANLARA DÖN", "RESTORE DEFAULTS", "RESTAURAR VALORES PREDETERMINADOS"), Palette::sub(), Palette::border());
        renderer_.text(innerX + 206, contentY + contentH - 49,
                       "PGUP / PGDN veya üstteki sayfa numaraları ile gezin.",
                       Palette::dim(), 11, false, false);
    } else if (settingsTab_ == 2) {
        sectionTitle("NİŞANGAH", innerX, contentY + 22, leftW);
        const Color currentCross = ColorUtil::parse(
            cfg_.getString("crosshair_color", "0,255,170"));
        renderer_.text(innerX, contentY + 48, "RENK", Palette::dim(), 11, true, false);
        const int swatchStep = leftW < 380 ? 30 : 36;
        for (int i = 0; i < 8; ++i) {
            const int sx = innerX + 52 + i * swatchStep;
            const Rect swatch{sx, contentY + 46, sx + 26, contentY + 72};
            const bool hov = isHovered(swatch);
            renderer_.card(sx, contentY + 46, 26, 26, 6, kChColors[i],
                           hov || (currentCross.r == kChColors[i].r &&
                                   currentCross.g == kChColors[i].g &&
                                   currentCross.b == kChColors[i].b)
                               ? Palette::text() : Palette::border(), false);
            addButton(kUiChColorBase + i, swatch.left, swatch.top, 26, 26);
        }

        std::snprintf(buffer, sizeof(buffer), "%d", cfg_.getInt("crosshair_gap", 6));
        slider(kUiChGap, innerX, contentY + 90, leftW, "BOSLUK (GAP)", buffer,
               cfg_.getInt("crosshair_gap", 6) / 20.f, 0.f, 20.f, 1.f);
        std::snprintf(buffer, sizeof(buffer), "%d", cfg_.getInt("crosshair_len", 10));
        slider(kUiChLen, innerX, contentY + 134, leftW, "UZUNLUK (LEN)", buffer,
               (cfg_.getInt("crosshair_len", 10) - 2.f) / 28.f, 2.f, 30.f, 1.f);
        std::snprintf(buffer, sizeof(buffer), "%d",
                      cfg_.getInt("crosshair_thickness", 2));
        slider(kUiChThick, innerX, contentY + 178, leftW, "KALINLIK", buffer,
               (cfg_.getInt("crosshair_thickness", 2) - 1.f) / 5.f, 1.f, 6.f, 1.f);
        const int style = std::clamp(cfg_.getInt("crosshair_style", 0), 0, 2);
        const char* styleNames[] = {"KLASİK", "NOKTA", "KÖŞELİ"};
        std::snprintf(buffer, sizeof(buffer), "%s", styleNames[style]);
        slider(kUiChStyle, innerX, contentY + 222, leftW, "STİL", buffer,
               style / 2.f, 0.f, 2.f, 1.f);

        const char* toggleLabels[] = {"DOT", "RING", "OUTLINE", "PULSE"};
        const int toggleIds[] = {kUiChDot, kUiChRing, kUiChOutline, kUiChPulse};
        const char* toggleKeys[] = {"crosshair_dot", "crosshair_ring",
                                    "crosshair_outline", "crosshair_pulse"};
        const bool toggleDefaults[] = {true, true, false, false};
        const int toggleW = (leftW - 3 * 8) / 4;
        for (int i = 0; i < 4; ++i) {
            const bool on = cfg_.getBool(toggleKeys[i], toggleDefaults[i]);
            button(toggleIds[i], innerX + i * (toggleW + 8), contentY + 266,
                   toggleW, 30, toggleLabels[i],
                   on ? Palette::accent() : Palette::dim(),
                   on ? Palette::accent() : Palette::border());
        }
        const bool hitmarker = cfg_.getBool("hitmarker", true);
        button(kUiHitmarker, innerX, contentY + 304, leftW, 30,
               hitmarker ? "HITMARKER: AÇIK" : "HITMARKER: KAPALI",
               hitmarker ? Palette::accent() : Palette::dim(),
               hitmarker ? Palette::accent() : Palette::border());
        std::snprintf(buffer, sizeof(buffer), "%d px",
                      cfg_.getInt("hitmarker_size", 12));
        slider(kUiHitmarkerSize, innerX, contentY + 344, leftW, "HITMARKER BOYUT",
               buffer, (cfg_.getInt("hitmarker_size", 12) - 6.f) / 26.f,
               6.f, 32.f, 1.f);

        const int previewY = contentY + 390;
        renderer_.card(innerX, previewY, leftW, 76, 10,
                       Renderer::shade(Palette::panel(), 1.08f),
                       Palette::borderSoft(), false);
        renderer_.text(innerX + 14, previewY + 10, "ÖNİZLEME", Palette::dim(),
                       10, true, false);
        const float px = innerX + leftW * 0.42f;
        const float py = previewY + 48.f;
        const int gap = cfg_.getInt("crosshair_gap", 6);
        const int len = cfg_.getInt("crosshair_len", 10);
        const int thick = cfg_.getInt("crosshair_thickness", 2);
        if (cfg_.getBool("crosshair_outline", false)) {
            renderer_.crosshair(px, py, Color{8, 10, 14}, gap + 2, len + 2,
                                thick + 2);
        }
        if (style != 1) {
            renderer_.crosshair(px, py, currentCross, gap, len, thick);
        }
        if (cfg_.getBool("crosshair_dot", true)) {
            renderer_.circle(px, py, 2.f, currentCross, currentCross, 0);
        }
        if (cfg_.getBool("crosshair_ring", true)) {
            renderer_.ring(px, py, 22.f, Renderer::shade(currentCross, 0.3f), 1);
        }
        renderer_.sphere(innerX + leftW * 0.80f, py, 20.f, kTargetColors[0]);

        sectionTitle(tr(cfg_, "NIŞANGAH KODU", "CROSSHAIR CODE", "CÓDIGO DE MIRA"), rightX, contentY + 22, rightW);
        renderer_.card(rightX, contentY + 48, rightW, 46, 8,
                       Palette::panelHi(), Palette::border(), false);
        renderer_.textMono(rightX + 12, contentY + 61, encodeCrosshair(cfg_),
                           Palette::accent(), 14, true, false);
        const int codeBtnW = (rightW - 16) / 3;
        button(kUiCopy, rightX, contentY + 104, codeBtnW, 32, "KOPYALA",
               Palette::accent(), Palette::accent());
        button(kUiPaste, rightX + codeBtnW + 8, contentY + 104, codeBtnW, 32,
               "YAPISTIR", Palette::text(), Palette::border());
        button(kUiRandom, rightX + 2 * (codeBtnW + 8), contentY + 104,
               codeBtnW, 32, "RASTGELE", Palette::sub(), Palette::border());

        if (copyFeedback_) {
            renderer_.text(rightX + rightW, contentY + 146, tr(cfg_, "PANOYA KOPYALANDI", "COPIED TO CLIPBOARD", "COPIADO AL PORTAPAPELES"),
                           Palette::accent(), 11, false, true);
        } else if (pasteFeedback_) {
            renderer_.text(rightX + rightW, contentY + 146, tr(cfg_, "NİŞANGAH YÜKLENDİ", "CROSSHAIR LOADED", "MIRA CARGADA"),
                           Palette::accent(), 11, false, true);
        } else if (pasteFailed_) {
            renderer_.text(rightX + rightW, contentY + 146, tr(cfg_, "GEÇERSİZ KOD", "INVALID CODE", "CÓDIGO INVÁLIDO"),
                           Palette::red(), 11, false, true);
        }
        renderer_.text(rightX, contentY + 170,
                       tr(cfg_, "Kodu kopyalayıp arkadaşına gönder; yapıştırınca", "Copy the code and send it to a friend; when pasted,", "Copia el código y envíalo a un amigo; al pegarlo,"),
                       Palette::dim(), 10, false, false);
        renderer_.text(rightX, contentY + 186,
                       tr(cfg_, "aynı nişangah otomatik yüklenir.", "the same crosshair is loaded automatically.", "la misma mira se carga automáticamente."),
                       Palette::dim(), 10, false, false);

        sectionTitle(tr(cfg_, "VURUŞ SESİ", "HIT SOUND", "SONIDO DE IMPACTO"), rightX, contentY + 224, rightW);
        const bool hitSound = cfg_.getBool("hit_sound", true);
        button(kUiHitSound, rightX, contentY + 250, rightW, 34,
               hitSound ? tr(cfg_, "VURUŞ SESİ: AÇIK", "HIT SOUND: ON", "SONIDO DE IMPACTO: ACTIVADO") : tr(cfg_, "VURUŞ SESİ: KAPALI", "HIT SOUND: OFF", "SONIDO DE IMPACTO: DESACTIVADO"),
               hitSound ? Palette::accent() : Palette::dim(),
               hitSound ? Palette::accent() : Palette::border());
        std::snprintf(buffer, sizeof(buffer), "%d Hz",
                      cfg_.getInt("hit_sound_freq", 880));
        slider(kUiHitSoundFreq, rightX, contentY + 300, rightW, tr(cfg_, "SES FREKANSI", "SOUND FREQUENCY", "FRECUENCIA DE SONIDO"),
               buffer, (cfg_.getInt("hit_sound_freq", 880) - 400.f) / 1200.f,
               400.f, 1600.f, 20.f);
        renderer_.text(rightX, contentY + 356,
                       tr(cfg_, "Hitmarker ve ses, her başarılı vuruşta tetiklenir.", "Hitmarker and sound trigger on every successful hit.", "El marcador de impacto y el sonido se activan en cada impacto exitoso."),
                       Palette::dim(), 11, false, false);

        button(kUiReset, rightX, contentY + contentH - 58, 190, 34,
               tr(cfg_, "VARSAYILANLARA DÖN", "RESTORE DEFAULTS", "RESTAURAR VALORES PREDETERMINADOS"), Palette::sub(), Palette::border());
    } else if (settingsTab_ == 3) {
        sectionTitle(tr(cfg_, "HEDEF / DÜNYA RENKLERİ", "TARGET / WORLD COLORS", "COLORES DE OBJETIVO / MUNDO"), innerX, contentY + 22, innerW);
        const int rowCount = 6;
        const int rowStep = std::clamp((contentH - 96) / rowCount, 44, 60);
        const int labelW = std::min(190, innerW / 4);
        const int swatchStart = innerX + labelW + 46;
        const int swatchStep = std::max(
            26, std::min(34, (innerX + innerW - 22 - swatchStart) / 6));
        for (int row = 0; row < rowCount; ++row) {
            const int rowY = contentY + 50 + row * rowStep;
            const int rowH = rowStep - 6;
            const Rect rowRect{innerX, rowY, innerX + innerW, rowY + rowH};
            renderer_.card(innerX, rowY, innerW, rowH, 10,
                           isHovered(rowRect) ? Palette::panelHi()
                                              : Renderer::shade(Palette::panel(), 1.08f),
                           Palette::borderSoft(), false);
            renderer_.text(innerX + 14, rowY + rowH / 2 - 6,
                           tr(cfg_, kTargetColorNames[row], kTargetColorNamesEn[row], kTargetColorNamesEs[row]), Palette::sub(), 12, true, false);
            const Color current = configColor(cfg_, kTargetColorKeys[row],
                                              kTargetColors[row]);
            renderer_.sphere(innerX + labelW + 10, rowY + rowH / 2, 15.f,
                             current);
            for (int i = 0; i < 6; ++i) {
                const int sx = swatchStart + i * swatchStep;
                const int sy = rowY + (rowH - 24) / 2;
                const Rect swatch{sx, sy, sx + 24, sy + 24};
                const bool hov = isHovered(swatch);
                renderer_.card(sx, sy, 24, 24, 6, kTargetColors[i],
                               hov || (current.r == kTargetColors[i].r &&
                                       current.g == kTargetColors[i].g &&
                                       current.b == kTargetColors[i].b)
                                   ? Palette::text() : Palette::border(), false);
                addButton(kUiTargetColorBase + row * 6 + i, swatch.left,
                          swatch.top, 24, 24);
            }
        }

        button(kUiReset, innerX, contentY + contentH - 58, 190, 34,
               tr(cfg_, "VARSAYILANLARA DÖN", "RESTORE DEFAULTS", "RESTAURAR VALORES PREDETERMINADOS"), Palette::sub(), Palette::border());
        renderer_.text(innerX + 206, contentY + contentH - 49,
                       tr(cfg_, "Renkler anında kaydedilir ve sahneye uygulanır.", "Colors are saved instantly and applied to the scene.", "Los colores se guardan al instante y se aplican a la escena."),
                       Palette::dim(), 11, false, false);
    } else if (settingsTab_ == 4) {
        sectionTitle(tr(cfg_, "GÖRÜNÜM EFEKTLERİ", "VISUAL EFFECTS", "EFECTOS VISUALES"), innerX, contentY + 22, innerW);
        const char* fxLabels[] = {"GRID", "YILDIZLAR", "VIGNETTE",
                                  "SCANLINE", "FPS", "İZ / TRAIL",
                                  "3D PROPLAR"};
        const int fxIds[] = {kUiShowGrid, kUiShowStars, kUiShowVignette,
                             kUiShowScanlines, kUiShowFps, kUiShowTrail,
                             kUiShowProps};
        const char* fxKeys[] = {"show_grid", "show_stars", "show_vignette",
                                "show_scanlines", "show_fps", "show_trail",
                                "show_props"};
        const bool fxDefaults[] = {true, true, true, false, true, true,
                                   true};
        const int fxCount = static_cast<int>(sizeof(fxIds) / sizeof(fxIds[0]));
        const int cols = innerW >= 700 ? 3 : 2;
        const int toggleW = (innerW - (cols - 1) * 12) / cols;
        const int rows = (fxCount + cols - 1) / cols;
        for (int i = 0; i < fxCount; ++i) {
            const int col = i % cols;
            const int row = i / cols;
            const bool on = cfg_.getBool(fxKeys[i], fxDefaults[i]);
            button(fxIds[i], innerX + col * (toggleW + 12),
                   contentY + 54 + row * 52, toggleW, 40, fxLabels[i],
                   on ? Palette::accent() : Palette::dim(),
                   on ? Palette::accent() : Palette::border());
        }

        const int brightnessY = contentY + 54 + rows * 52 + 16;
        std::snprintf(buffer, sizeof(buffer), "x%.2f",
                      cfg_.getFloat("world_brightness", 1.f));
        slider(kUiWorldBrightness, innerX, brightnessY, innerW,
               tr(cfg_, "DÜNYA PARLAKLIĞI", "WORLD BRIGHTNESS", "BRILLO DEL MUNDO"), buffer,
               cfg_.getFloat("world_brightness", 1.f) / 2.f, 0.f, 2.f, 0.05f);

        const int infoY = brightnessY + 76;
        const int infoH = std::max(70, contentY + contentH - 74 - infoY);
        renderer_.card(innerX, infoY, innerW, infoH, 10,
                       Renderer::shade(Palette::panel(), 1.08f),
                       Palette::borderSoft(), false);
        renderer_.text(innerX + 18, infoY + 16, "TELEMETRİ", Palette::text(),
                       14, true, false);
        char fpsText[32];
        std::snprintf(fpsText, sizeof(fpsText), "FPS  %d",
                      static_cast<int>(fps_));
        renderer_.textMono(innerX + 18, infoY + 42, fpsText, Palette::accent(),
                           16, true, false);
        renderer_.text(innerX + 160, infoY + 44,
                       tr(cfg_, "FPS sayacını oyun içi HUD'da göster/gizle.", "Show or hide the FPS counter in the in-game HUD.", "Muestra u oculta el contador de FPS en el HUD del juego."),
                       Palette::dim(), 11, false, false);

        button(kUiReset, innerX, contentY + contentH - 58, 190, 34,
               tr(cfg_, "VARSAYILANLARA DÖN", "RESTORE DEFAULTS", "RESTAURAR VALORES PREDETERMINADOS"), Palette::sub(), Palette::border());
    } else {
        const bool english = isEnglish(cfg_);
        const bool spanish = isSpanish(cfg_);
        const bool turkish = !english && !spanish;
        sectionTitle(spanish ? "IDIOMA DE LA INTERFAZ" : (english ? "INTERFACE LANGUAGE" : "ARAYÜZ DİLİ"),
                     innerX, contentY + 22, innerW);
        renderer_.text(innerX, contentY + 62,
                       spanish ? "Elige el idioma usado por la interfaz."
                               : (english ? "Choose the language used by the interface."
                                          : "Arayüz için kullanmak istediğin dili seç."),
                       Palette::sub(), 12, false, false);
        const int optionY = contentY + 112;
        const int optionW = std::min(200, (innerW - 32) / 3);
        const int optionH = 58;
        const int gap = 16;
        // Turkish
        renderer_.card(innerX, optionY, optionW, optionH, 10,
                       turkish ? Renderer::shade(Palette::accentDim(), 0.72f) : Palette::panelHi(),
                       turkish ? Palette::accent() : Palette::border(), false);
        renderer_.text(innerX + optionW / 2, optionY + 19, "TÜRKÇE",
                       turkish ? Palette::accent() : Palette::text(), 15, true, true);
        addButton(kUiLanguageTurkish, innerX, optionY, optionW, optionH);
        // English
        const int enX = innerX + optionW + gap;
        renderer_.card(enX, optionY, optionW, optionH, 10,
                       english ? Renderer::shade(Palette::accentDim(), 0.72f) : Palette::panelHi(),
                       english ? Palette::accent() : Palette::border(), false);
        renderer_.text(enX + optionW / 2, optionY + 19, "ENGLISH",
                       english ? Palette::accent() : Palette::text(), 15, true, true);
        addButton(kUiLanguageEnglish, enX, optionY, optionW, optionH);
        // Spanish
        const int esX = enX + optionW + gap;
        renderer_.card(esX, optionY, optionW, optionH, 10,
                       spanish ? Renderer::shade(Palette::accentDim(), 0.72f) : Palette::panelHi(),
                       spanish ? Palette::accent() : Palette::border(), false);
        renderer_.text(esX + optionW / 2, optionY + 19, "ESPAÑOL",
                       spanish ? Palette::accent() : Palette::text(), 15, true, true);
        addButton(kUiLanguageSpanish, esX, optionY, optionW, optionH);
        const char* selText = turkish ? "Seçili dil: Türkçe"
                            : (english ? "Selected language: English"
                                       : "Idioma seleccionado: Español");
        renderer_.text(innerX, optionY + 88, selText, Palette::accent(), 11, true, false);
        renderer_.text(innerX, optionY + 116,
                       turkish ? "Dil tercihin otomatik olarak kaydedilir."
                               : (english ? "Your choice is saved automatically."
                                          : "Tu elección se guarda automáticamente."),
                       Palette::dim(), 10, false, false);
    }

    renderer_.text(width_ / 2, height_ - 28,
                   tr(cfg_, "ESC veya sağ üstteki GERİ ile menüye dön", "Press ESC or BACK at the top right to return to the menu", "Pulsa ESC o ATRÁS arriba a la derecha para volver al menú"),
                   Palette::dim(), 11, false, true);
}

void App::drawCountdown() {
    renderer_.fillRect(0, 0, width_, height_, Color{10, 12, 16});
    const int w = std::min(460, width_ - 40);
    const int h = std::min(300, height_ - 40);
    const int x = (width_ - w) / 2;
    const int y = (height_ - h) / 2;

    renderer_.card(x, y, w, h, 18, Palette::panel(), Palette::border(), true);
    renderer_.accentLine(x + 18, y + 2, w - 36, Palette::accent(), 2);

    renderer_.text(x + w / 2, y + 24, modeName(currentMode_, cfg_), Palette::text(),
                   28, true, true, true);
    renderer_.text(x + w / 2, y + 60, tr(cfg_, "KAMERA SIFIRLANDI", "CAMERA RESET", "CÁMARA REINICIADA"),
                   Palette::dim(), 11, true, true, true);

    const float pulse = 1.f + 0.04f * std::sin(uiTime_ * 3.f);
    renderer_.sphere(x + w / 2, y + 132, 22.f * pulse, Palette::accent(), false);
    renderer_.ring(x + w / 2, y + 132, 38.f * pulse,
                   Renderer::shade(Palette::accent(), 0.28f), 1);

    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%d",
                  std::max(1, static_cast<int>(std::ceil(countdown_))));
    renderer_.textMono(x + w / 2, y + 176, buffer, Palette::accent(), 54,
                       true, true);
    renderer_.text(x + w / 2, y + h - 40,
                   tr(cfg_, "FAREYI HAREKET ETTIR, KAMERA DONER", "MOVE THE MOUSE TO TURN THE CAMERA", "MUEVE EL RATÓN PARA GIRAR LA CÁMARA"),
                   Palette::sub(), 12, false, true, true);
}

void App::spawnHitFx(int points) {
    const float cx = width_ * 0.5f;
    const float cy = height_ * 0.5f;
    const bool hot = stats_.combo >= 5;
    const Color base = hot ? Palette::gold() : Palette::accent();
    std::uniform_real_distribution<float> ang(0.f, 6.2831853f);
    std::uniform_real_distribution<float> spd(140.f, 420.f);
    std::uniform_real_distribution<float> life(0.28f, 0.55f);
    const int sparks = hot ? 22 : 14;
    for (int i = 0; i < sparks; ++i) {
        const float a = ang(rng_);
        const float s = spd(rng_);
        Fx fx;
        fx.kind = Fx::Spark;
        fx.x = cx;
        fx.y = cy;
        fx.vx = std::cos(a) * s;
        fx.vy = std::sin(a) * s;
        fx.maxLife = fx.life = life(rng_);
        fx.color = (i % 4 == 0) ? Color{255, 255, 255} : base;
        fx_.push_back(fx);
    }
    Fx ring;
    ring.kind = Fx::Ring;
    ring.x = cx;
    ring.y = cy;
    ring.maxLife = ring.life = 0.32f;
    ring.color = base;
    fx_.push_back(ring);
    if (points > 0) {
        Fx t;
        t.kind = Fx::Text;
        t.x = cx;
        t.y = cy - 40.f;
        t.vy = -70.f;
        t.maxLife = t.life = 0.7f;
        t.color = hot ? Palette::gold() : Palette::text();
        t.text = "+" + std::to_string(points);
        fx_.push_back(t);
    }
    if (fx_.size() > 400) {
        fx_.erase(fx_.begin(), fx_.begin() + static_cast<long>(fx_.size() - 400));
    }
}

void App::updateFx(float dt) {
    for (auto& fx : fx_) {
        fx.life -= dt;
        fx.x += fx.vx * dt;
        fx.y += fx.vy * dt;
        if (fx.kind == Fx::Spark) {
            const float drag = std::max(0.f, 1.f - 4.f * dt);
            fx.vx *= drag;
            fx.vy *= drag;
        }
    }
    fx_.erase(std::remove_if(fx_.begin(), fx_.end(),
                             [](const Fx& f) { return f.life <= 0.f; }),
              fx_.end());
}

void App::drawFx() {
    const Color bg{10, 13, 18};
    for (const auto& fx : fx_) {
        const float t = std::clamp(fx.life / fx.maxLife, 0.f, 1.f);  // 1 -> 0
        const Color c = Renderer::mix(bg, fx.color, t);
        const int x = static_cast<int>(fx.x);
        const int y = static_cast<int>(fx.y);
        switch (fx.kind) {
            case Fx::Spark:
                renderer_.line(x, y, x - static_cast<int>(fx.vx * 0.04f),
                               y - static_cast<int>(fx.vy * 0.04f), c, 2);
                break;
            case Fx::Ring:
                renderer_.ring(fx.x, fx.y, 8.f + (1.f - t) * 46.f, c, 2);
                break;
            case Fx::Text:
                renderer_.text(x, y, fx.text, c, 20, true, true, true);
                break;
        }
    }
}

void App::drawHud() {
    drawWorld();
    if (mode_) {
        mode_->draw(renderer_, makeContext(0.f));
    }
    if (thirdPerson()) {
        drawAvatar(renderer_, camera_, player_, camera_.yaw, width_, height_);
    } else if (walkEnabled()) {
        drawViewModel(renderer_, camera_, player_, hitmarkerTime_ * 0.6f,
                      width_, height_);
    }
    drawFx();

    // Vuruş / kaçırma kenar parlaması.
    if (hitFlash_ > 0.f) {
        const Color c = Renderer::mix(Palette::bg(), Palette::accent(),
                                      std::clamp(hitFlash_ / 0.13f, 0.f, 1.f));
        renderer_.fillRect(0, 0, width_, 3, c);
        renderer_.fillRect(0, height_ - 3, width_, 3, c);
        renderer_.fillRect(0, 0, 3, height_, c);
        renderer_.fillRect(width_ - 3, 0, 3, height_, c);
    } else if (missFlash_ > 0.f) {
        const Color c = Renderer::mix(Palette::bg(), Palette::red(),
                                      std::clamp(missFlash_ / 0.11f, 0.f, 1.f));
        renderer_.fillRect(0, 0, width_, 2, c);
        renderer_.fillRect(0, height_ - 2, width_, 2, c);
    }

    // Üst sol: mod ve süre.
    renderer_.card(20, 18, 258, 94, 12, Palette::panel(), Palette::border(), true);
    renderer_.fillRect(20, 28, 3, 74, Palette::accent());
    renderer_.text(38, 26, modeName(currentMode_, cfg_), Palette::text(), 18,
                   true, false, true);
    char timeText[16];
    std::snprintf(timeText, sizeof(timeText), "%.0f", timeLeft_);
    renderer_.textMono(38, 48, timeText, Palette::accent(), 34, true, false);
    renderer_.text(96, 66, "SN", Palette::dim(), 11, true, false, true);
    renderer_.bar(38, 94, 224, 5,
                  timeLeft_ / std::max(1.f, cfg_.getFloat("duration", 45.f)),
                  Palette::accent());

    // Üst sağ: istatistik karoları.
    const int statX = width_ - 20 - 360;
    renderer_.card(statX, 18, 360, 94, 12, Palette::panel(), Palette::border(), true);
    const int tileW = 108;
    const int tileY = 30;
    const char* labels[3] = {"SKOR", tr(cfg_, "İSABET", "HITS", "IMPACTOS"), "SERİ"};
    char values[3][32];
    std::snprintf(values[0], sizeof(values[0]), "%d", stats_.score);
    std::snprintf(values[1], sizeof(values[1]), "%.0f%%", stats_.accuracy());
    std::snprintf(values[2], sizeof(values[2]), "x%d", stats_.combo);
    const Color valueColors[3] = {Palette::text(), Palette::accent(), Palette::gold()};
    for (int i = 0; i < 3; ++i) {
        const int tx = statX + 12 + i * (tileW + 6);
        renderer_.card(tx, tileY, tileW, 70, 9,
                       Renderer::shade(Palette::panel(), 1.12f),
                       Palette::borderSoft(), false);
        renderer_.text(tx + tileW / 2, tileY + 8, labels[i], Palette::dim(),
                       10, true, true, true);
        renderer_.text(tx + tileW / 2, tileY + 30, values[i], valueColors[i],
                       22, true, true, true);
    }

    // Kombo göstergesi.
    if (stats_.combo >= 3) {
        const float scale = 1.f + 0.04f * std::sin(uiTime_ * 6.f);
        const int cw = static_cast<int>(150 * scale);
        const int ch = static_cast<int>(46 * scale);
        const int cxp = width_ / 2 - cw / 2;
        const int cyp = height_ - 130;
        renderer_.card(cxp, cyp, cw, ch, 12,
                       Renderer::mix(Palette::panel(), Palette::gold(), 0.18f),
                       Palette::gold(), false);
        char comboText[32];
        std::snprintf(comboText, sizeof(comboText), "x%d  SERİ", stats_.combo);
        renderer_.text(width_ / 2, cyp + 11, comboText, Palette::gold(),
                       20, true, true, true);
    }

    // Alt bilgi ve tuş ipuçları.
    char sensor[128];
    if (cfg_.getBool("show_fps", true)) {
        std::snprintf(sensor, sizeof(sensor),
                      "SENS %.4f   FOV %.0f   YAW %+.0f   PITCH %+.0f   FPS %d",
                      sensitivity_, fov_, camera_.yaw * 180.f / kPi,
                      camera_.pitch * 180.f / kPi, static_cast<int>(fps_));
    } else {
        std::snprintf(sensor, sizeof(sensor),
                      "SENS %.4f   FOV %.0f   YAW %+.0f   PITCH %+.0f",
                      sensitivity_, fov_, camera_.yaw * 180.f / kPi,
                      camera_.pitch * 180.f / kPi);
    }
    renderer_.card(20, height_ - 64, 430, 34, 9, Palette::panel(),
                   Palette::borderSoft(), false);
    renderer_.textMono(34, height_ - 55, sensor, Palette::dim(), 11, false, false);

    renderer_.chip(width_ - 250, height_ - 60, 68, 28, "R", Palette::accent(),
                   Palette::panelHi(), Palette::border());
    renderer_.text(width_ - 174, height_ - 54, "YENİDEN", Palette::dim(),
                   11, true, false, true);
    renderer_.chip(width_ - 86, height_ - 60, 62, 28, "ESC", Palette::sub(),
                   Palette::panelHi(), Palette::border());

    if (walkEnabled()) {
        renderer_.card(20, height_ - 104, 480, 32, 9, Palette::panel(),
                       Palette::borderSoft(), false);
        renderer_.text(34, height_ - 97,
                       "WASD YÜRÜ   SHIFT KOŞ   SPACE ZIPLA   V KAMERA   P DURAKLAT",
                       Palette::sub(), 12, true, false);
    }

    drawCrosshair();

    if (paused_) {
        renderer_.fillRect(0, 0, width_, height_, Color{10, 12, 16});
        const int pw = 380;
        const int ph = 170;
        const int px = (width_ - pw) / 2;
        const int py = (height_ - ph) / 2;
        renderer_.card(px, py, pw, ph, 16, Palette::panel(), Palette::accent(), true);
        renderer_.text(width_ / 2, py + 34, tr(cfg_, "DURAKLATILDI", "PAUSED", "PAUSADO"), Palette::text(),
                       34, true, true, true);
        renderer_.accentLine(px + 80, py + 84, pw - 160, Palette::borderSoft(), 1);
        renderer_.text(width_ / 2, py + 104, walkEnabled() ? tr(cfg_, "DEVAM İÇİN P", "PRESS P TO RESUME", "PULSA P PARA CONTINUAR") : tr(cfg_, "DEVAM İÇİN SPACE", "PRESS SPACE TO RESUME", "PULSA ESPACIO PARA CONTINUAR"), Palette::sub(),
                       14, false, true, true);
    }
}

void App::drawResults() {
    drawBackdrop();
    const Color white{244, 246, 255};
    const int w = std::min(760, width_ - 48);
    const int h = std::min(520, height_ - 48);
    const int x = (width_ - w) / 2;
    const int y = (height_ - h) / 2;
    const float pulse = 0.5f + 0.5f * std::sin(uiTime_ * 2.2f);

    const Color heroColor = newRecord_ ? Palette::gold() : Palette::accent();
    renderer_.glow(x + w * 0.5f, y + 170.f, w * 0.55f, heroColor,
                   0.16f + 0.05f * pulse);
    renderer_.glass(x, y, w, h, 28, Color{18, 21, 40}, 0.84f, 0.16f, true);

    // Başlık ve rozet.
    renderer_.text(x + w / 2, y + 26, modeName(currentMode_, cfg_), white, 26, true,
                   true, true);
    if (newRecord_) {
        renderer_.glow(x + w * 0.5f, y + 82.f, 90.f, Palette::gold(), 0.35f);
        renderer_.roundRectGrad(x + w / 2 - 70, y + 68, 140, 30, 15,
                                Palette::gold(), Color{255, 140, 66}, true, 1.f);
        renderer_.text(x + w / 2, y + 74, tr(cfg_, "YENİ REKOR", "NEW RECORD", "NUEVO RÉCORD"), Color{40, 22, 4}, 14,
                       true, true, true);
    } else {
        renderer_.text(x + w / 2, y + 72, tr(cfg_, "TUR TAMAMLANDI", "ROUND COMPLETE", "RONDA COMPLETADA"), Palette::dim(), 12,
                       true, true, true);
    }

    // Dev skor.
    char scoreText[32];
    std::snprintf(scoreText, sizeof(scoreText), "%d", stats_.score);
    renderer_.text(x + w / 2, y + 108, scoreText, heroColor, 84, true, true,
                   true);
    const int best = cfg_.getInt(modeBestKey(currentMode_), 0);
    char bestText[48];
    std::snprintf(bestText, sizeof(bestText), "TOPLAM SKOR   •   EN İYİ  %d",
                  best);
    renderer_.text(x + w / 2, y + 206, bestText, Palette::dim(), 12, true,
                   true, true);

    // Dört istatistik kutusu (tek satır).
    const int gridX = x + 32;
    const int gridW = w - 64;
    const int gap = 12;
    const int tileW = (gridW - gap * 3) / 4;
    const int tileH = 86;
    const int tileY = y + 248;
    char hits[48], acc[48], react[48], combo[48];
    std::snprintf(hits, sizeof(hits), "%d/%d", stats_.hits, stats_.shots);
    std::snprintf(acc, sizeof(acc), "%.1f%%", stats_.accuracy());
    std::snprintf(react, sizeof(react), "%dms",
                  static_cast<int>(stats_.avgReaction() * 1000.f));
    std::snprintf(combo, sizeof(combo), "x%d", stats_.bestCombo);
    const char* labels[4] = {tr(cfg_, "İSABET", "HITS", "IMPACTOS"), tr(cfg_, "DOĞRULUK", "ACCURACY", "PRECISIÓN"), tr(cfg_, "REAKSİYON", "REACTION", "REACCIÓN"), tr(cfg_, "EN İYİ SERİ", "BEST STREAK", "MEJOR RACHA")};
    const char* values[4] = {hits, acc, react, combo};
    const Color colors[4] = {white, Palette::accent(), Palette::blue(),
                             Palette::gold()};
    for (int i = 0; i < 4; ++i) {
        const int tx = gridX + i * (tileW + gap);
        renderer_.glass(tx, tileY, tileW, tileH, 16, Color{24, 28, 50}, 0.70f,
                        0.10f, false);
        renderer_.text(tx + tileW / 2, tileY + 14, labels[i], Palette::dim(),
                       10, true, true, true);
        renderer_.text(tx + tileW / 2, tileY + 38, values[i], colors[i], 24,
                       true, true, true);
    }

    // Doğruluk çubuğu veya takip yüzdesi.
    const int barY = tileY + tileH + 22;
    float ratio = std::clamp(stats_.accuracy() / 100.f, 0.f, 1.f);
    char note[64];
    if (stats_.totalActiveTime > 0.f) {
        ratio = std::clamp(stats_.onTargetTime / stats_.totalActiveTime, 0.f, 1.f);
        std::snprintf(note, sizeof(note), tr(cfg_, "HEDEF ÜZERİNDE  %.0f%%", "%.0f%% ON TARGET", "%.0f%% EN EL OBJETIVO"), ratio * 100.f);
    } else {
        std::snprintf(note, sizeof(note), tr(cfg_, "KAÇAN  %d", "MISSES  %d", "FALLADOS  %d"), stats_.misses);
    }
    renderer_.bar(gridX, barY, gridW, 8, ratio, Palette::accent());
    renderer_.text(x + w / 2, barY + 18, note, Palette::sub(), 12, true, true,
                   true);

    // Düğmeler: biri ana eylem, ikisi hayalet.
    const int btnY = y + h - 92;
    const int bw = 170;
    const int btnGap = 14;
    const int totalW = 3 * bw + 2 * btnGap;
    const int startX = x + (w - totalW) / 2;
    const char* btnLabels[3] = {"TEKRAR", "SONRAKI", "MENÜ"};
    const int btnIds[3] = {kUiRetry, kUiNextMode, kUiResultsMenu};
    for (int i = 0; i < 3; ++i) {
        const int bx = startX + i * (bw + btnGap);
        const Rect rect{bx, btnY, bx + bw, btnY + 48};
        const bool hov = isHovered(rect);
        if (i == 0) {
            gradientButton(renderer_, bx, btnY, bw, 48, hov, Palette::accent(),
                           Color{96, 165, 255});
            renderer_.text(bx + bw / 2, btnY + 13, btnLabels[i],
                           Color{6, 14, 20}, 16, true, true, true);
        } else {
            renderer_.glass(bx, btnY, bw, 48, 24,
                            hov ? Color{36, 42, 70} : Color{22, 26, 46},
                            hov ? 0.95f : 0.70f, hov ? 0.30f : 0.14f, false);
            renderer_.text(bx + bw / 2, btnY + 13, btnLabels[i],
                           hov ? Palette::accent() : Color{200, 208, 230}, 16,
                           true, true, true);
        }
        addButton(btnIds[i], bx, btnY, bw, 48);
    }
    renderer_.text(x + w / 2, y + h - 26, tr(cfg_, "R / 1-0 ile de devam edebilirsin", "You can also continue with R / 1-0", "También puedes continuar con R / 1-0"),
                   Palette::dim(), 12, false, true, true);
}

void App::draw() {
    setCursorVisible(state_ == AppState::Home || state_ == AppState::Menu ||
                     state_ == AppState::About || state_ == AppState::Settings ||
                     state_ == AppState::Results);
    elements_.clear();
    renderer_.begin();
    switch (state_) {
        case AppState::Home:
            drawHome();
            break;
        case AppState::Menu:
            drawBackdrop();
            drawMenu();
            break;
        case AppState::About:
            drawBackdrop();
            drawAbout();
            break;
        case AppState::Settings:
            drawBackdrop();
            drawSettings();
            break;
        case AppState::Countdown:
            drawCountdown();
            break;
        case AppState::Playing:
            drawHud();
            break;
        case AppState::Results:
            drawResults();
            break;
    }
    renderer_.end();
}

void App::save() {
    if (!cfg_.getBool("fullscreen", false)) {
        cfg_.setInt("window_width", width_);
        cfg_.setInt("window_height", height_);
    }
    cfg_.save(configPath_);
}
