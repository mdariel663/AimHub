#pragma once

#include "Config.h"
#include "Modes.h"
#include "Player.h"
#include "Renderer.h"
#include "Stats.h"

#include "Platform.h"

#include <memory>
#include <random>
#include <string>
#include <vector>

enum class AppState { Home, Menu, About, Settings, Countdown, Playing, Results };

struct Vec2 {
    float x = 0.f;
    float y = 0.f;
};

struct UiElement {
    int id = 0;
    int kind = 0;  // 0 = button, 1 = slider
    Rect rect{};
    float min = 0.f;
    float max = 1.f;
    float step = 1.f;
};

// Short-lived visual effect (hit spark, ring, flying score text).
struct Fx {
    enum Kind { Spark, Ring, Text };
    Kind kind = Spark;
    float x = 0.f, y = 0.f;
    float vx = 0.f, vy = 0.f;
    float life = 0.f, maxLife = 1.f;
    Color color;
    std::string text;
};

class App {
public:
    App(const PlatformWindow& window, int width, int height);
    ~App();

    void resize(int width, int height);
    void onMouseMove(int x, int y);
    void onMouseDelta(int dx, int dy);
    void onLeftDown(int x, int y);
    void onLeftUp();
    void onKeyDown(int virtualKey, bool control, bool alt, bool shift);
    void onFocusLost();
    void update(float dt);
    void draw();
    void save();

    bool wantsExit() const { return exit_; }

private:
    ModeContext makeContext(float dt);
    void startMode(ModeID id);
    void finishRound();
    void toggleFullscreen();
    void setDuration(int duration);
    void resetCamera();
    void updateMovement(float dt);
    bool walkEnabled() const;
    bool thirdPerson() const;
    void setCursorVisible(bool visible);

    void addButton(int id, int x, int y, int w, int h);
    void addSlider(int id, int x, int y, int w, int h,
                   float min, float max, float step);
    void handleUiClick(const UiElement& element, int clickX);
    void applySlider(int id, float value);
    void applyColor(int id);
    void resetSettings();
    bool isHovered(const Rect& rect) const;

    void drawWorld();
    void drawBackdrop();
    void drawHome();
    void drawMenu();
    void drawAbout();
    void drawSettings();
    void drawCountdown();
    void drawHud();
    void drawResults();
    void drawCrosshair();
    void spawnHitFx(int points);
    void updateFx(float dt);
    void drawFx();

    PlatformWindow window_;
    int width_ = 0;
    int height_ = 0;
    Config cfg_;
    Stats stats_;
    Renderer renderer_;
    std::mt19937 rng_;
    std::unique_ptr<Mode> mode_;
    Camera camera_;
    Player player_;
    ModeID currentMode_ = ModeID::Gridshot;
    ModeID selectedMode_ = ModeID::Gridshot;  // Preview selection on Play screen
    AppState state_ = AppState::Home;
    int settingsTab_ = 0;  // 0 Aim, 1 Modes, 2 Range, 3 Colors, 4 View
    int settingsModPage_ = 0;
    int menuPage_ = 0;
    std::vector<Fx> fx_;
    float hitmarkerTime_ = 0.f;
    float fps_ = 0.f;

    float homeHover_[3] = {0.f, 0.f, 0.f};
    Rect homeItemRects_[3]{};
    float modeHover_[20] = {};
    Rect modeItemRects_[20]{};

    Vec2 mouse_{0.f, 0.f};
    std::vector<UiElement> elements_;
    bool cursorVisible_ = true;
    bool leftDown_ = false;
    bool firePending_ = false;
    bool paused_ = false;
    bool exit_ = false;
    bool newRecord_ = false;
    bool copyFeedback_ = false;
    bool pasteFeedback_ = false;
    bool pasteFailed_ = false;
    float feedbackTime_ = 0.f;

    float sensitivity_ = 0.0022f;
    float fov_ = 90.f;
    float elapsed_ = 0.f;
    float timeLeft_ = 0.f;
    float countdown_ = 0.f;
    float hitFlash_ = 0.f;
    float missFlash_ = 0.f;
    float uiTime_ = 0.f;
    Rect savedWindowRect_{};

    const std::string configPath_ = "aimhub.ini";
};