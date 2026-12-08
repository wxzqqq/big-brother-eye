#pragma once

enum class EyeMode {
    Watching,
    Locked,
    Alert,
    Scanning
};

struct EyeState {
    float lookX = 0.0f;
    float lookY = 0.0f;
    float blink = 0.0f;
    float squint = 0.0f;
    float pupilDilation = 0.35f;
    float alert = 0.0f;
    float glitch = 0.0f;
    bool  justBlinked = false;
    EyeMode mode = EyeMode::Watching;
};

class EyeBehavior {
public:
    EyeBehavior();

    void Update(float dt, float rawTargetX, float rawTargetY, float cursorSpeed,
                float idleSec, bool cursorOverEye, bool inputPulse);

    void TriggerBlink(bool doubleBlink = false);
    void TriggerStartle();

    const EyeState& State() const { return state_; }
    const char* StatusTag() const;

private:
    float Rand01();
    float RandRange(float lo, float hi);

    EyeState state_;
    unsigned int rng_ = 0x517CC1B7u;

    float gazeX_ = 0.0f, gazeY_ = 0.0f;
    float velX_  = 0.0f, velY_  = 0.0f;

    float microX_ = 0.0f, microY_ = 0.0f;
    float microTimer_ = 1.2f;

    bool  blinking_ = false;
    float blinkPhase_ = 0.0f;
    float blinkSpeed_ = 1.0f;
    float nextBlinkTimer_ = 3.2f;
    bool  pendingDoubleBlink_ = false;

    float scanTargetX_ = 0.0f, scanTargetY_ = 0.0f;
    float scanTimer_ = 2.0f;
    bool  wasScanning_ = false;

    float targetPupil_ = 0.35f;
    float targetSquint_ = 0.0f;
    float targetAlert_ = 0.0f;
};
