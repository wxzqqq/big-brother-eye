#include "eye_behavior.h"
#include <cmath>
#include <algorithm>

EyeBehavior::EyeBehavior() = default;

float EyeBehavior::Rand01() {
    unsigned int x = rng_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_ = x;
    return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float EyeBehavior::RandRange(float lo, float hi) {
    return lo + (hi - lo) * Rand01();
}

void EyeBehavior::TriggerBlink(bool doubleBlink) {
    if (!blinking_) {
        blinking_ = true;
        blinkPhase_ = 0.0f;
        blinkSpeed_ = RandRange(0.92f, 1.15f);
        pendingDoubleBlink_ = doubleBlink;
        state_.justBlinked = true;
    }
}

void EyeBehavior::TriggerStartle() {
    targetAlert_ = 1.0f;
    targetPupil_ = 0.92f;
    state_.glitch = 0.85f;
    if (blinking_ && blinkPhase_ < 0.6f) blinkPhase_ = 0.65f;
}

void EyeBehavior::Update(float dt, float rawTargetX, float rawTargetY, float cursorSpeed,
                         float idleSec, bool cursorOverEye, bool inputPulse) {
    dt = std::clamp(dt, 0.0005f, 0.05f);
    state_.justBlinked = false;

    bool isScanning = (idleSec > 7.5f);
    if (isScanning && !wasScanning_) scanTimer_ = 0.4f;
    if (!isScanning && wasScanning_) TriggerStartle();
    wasScanning_ = isScanning;

    float desiredX = 0.0f;
    float desiredY = 0.0f;

    if (isScanning) {
        state_.mode = EyeMode::Scanning;
        scanTimer_ -= dt;
        if (scanTimer_ <= 0.0f) {
            float r = Rand01();
            if (r < 0.25f) {
                scanTargetX_ = RandRange(-0.65f, 0.65f);
                scanTargetY_ = RandRange(0.55f, 0.88f);
            } else if (r < 0.65f) {
                scanTargetX_ = RandRange(-0.85f, 0.85f);
                scanTargetY_ = RandRange(-0.35f, 0.45f);
            } else {
                scanTargetX_ = RandRange(-0.12f, 0.12f);
                scanTargetY_ = RandRange(-0.08f, 0.12f);
            }
            scanTimer_ = RandRange(1.6f, 3.8f);
            if (Rand01() < 0.40f) TriggerBlink(false);
        }
        desiredX = scanTargetX_;
        desiredY = scanTargetY_;
    } else {
        desiredX = std::tanh(rawTargetX * 1.15f);
        desiredY = std::tanh(rawTargetY * 1.15f);
    }

    microTimer_ -= dt;
    if (microTimer_ <= 0.0f) {
        float amp = cursorOverEye ? 0.028f : 0.018f;
        microX_ = RandRange(-amp, amp);
        microY_ = RandRange(-amp * 0.8f, amp * 0.8f);
        microTimer_ = RandRange(0.55f, 2.2f);
    }

    if (inputPulse && !isScanning) {
        targetPupil_ = std::min(1.0f, targetPupil_ + 0.14f);
        targetAlert_ = std::min(1.0f, targetAlert_ + 0.12f);
        microX_ += RandRange(-0.025f, 0.025f);
        microY_ += RandRange(-0.02f, 0.02f);
    }

    if (!isScanning && cursorSpeed > 3.2f) {
        float boost = std::clamp((cursorSpeed - 3.2f) * 0.25f, 0.0f, 0.9f);
        targetAlert_ = std::max(targetAlert_, boost);
        targetPupil_ = std::max(targetPupil_, 0.65f + boost * 0.30f);
        if (cursorSpeed > 6.5f) state_.glitch = std::max(state_.glitch, 0.55f);
    }

    float stiffness = isScanning ? 18.0f : (cursorOverEye ? 72.0f : 52.0f);
    float damping   = isScanning ? 7.5f  : 12.8f;

    float tx = std::clamp(desiredX + microX_, -1.0f, 1.0f);
    float ty = std::clamp(desiredY + microY_, -1.0f, 1.0f);

    velX_ += ((tx - gazeX_) * stiffness - velX_ * damping) * dt;
    velY_ += ((ty - gazeY_) * stiffness - velY_ * damping) * dt;
    gazeX_ = std::clamp(gazeX_ + velX_ * dt, -1.0f, 1.0f);
    gazeY_ = std::clamp(gazeY_ + velY_ * dt, -1.0f, 1.0f);

    state_.lookX = gazeX_;
    state_.lookY = gazeY_;

    float distCenter = std::sqrt(rawTargetX * rawTargetX + rawTargetY * rawTargetY);
    float proximity = std::clamp(1.0f - distCenter * 0.9f, 0.0f, 1.0f);

    if (!isScanning) {
        if (targetAlert_ > 0.45f) state_.mode = EyeMode::Alert;
        else if (cursorOverEye && proximity > 0.45f) state_.mode = EyeMode::Locked;
        else state_.mode = EyeMode::Watching;
    }

    if (cursorOverEye && proximity > 0.35f && targetAlert_ < 0.55f) {
        targetSquint_ = 0.14f + 0.24f * proximity;
    } else if (targetAlert_ > 0.55f) {
        targetSquint_ = -0.10f;
    } else if (isScanning) {
        targetSquint_ = 0.08f;
    } else {
        targetSquint_ = 0.0f;
    }

    float basePupil = isScanning ? 0.28f : (0.34f + proximity * 0.34f + std::min(cursorSpeed * 0.06f, 0.28f));
    targetPupil_ = std::clamp(std::max(basePupil, targetPupil_ - dt * 0.45f), 0.15f, 0.98f);
    targetAlert_ = std::max(0.0f, targetAlert_ - dt * 0.52f);
    if (cursorOverEye && proximity > 0.60f) {
        targetAlert_ = std::max(targetAlert_, 0.28f * proximity);
    }

    state_.pupilDilation += (targetPupil_ - state_.pupilDilation) * std::min(1.0f, dt * 6.5f);
    state_.squint        += (targetSquint_ - state_.squint) * std::min(1.0f, dt * 5.0f);
    state_.alert         += (targetAlert_ - state_.alert) * std::min(1.0f, dt * 7.0f);
    state_.glitch         = std::max(0.0f, state_.glitch - dt * 3.8f);

    if (blinking_) {
        blinkPhase_ += dt * 3.1f * blinkSpeed_;
        if (blinkPhase_ >= 1.0f) {
            blinking_ = false;
            state_.blink = 0.0f;
            if (pendingDoubleBlink_) {
                pendingDoubleBlink_ = false;
                nextBlinkTimer_ = 0.14f;
            } else {
                nextBlinkTimer_ = RandRange(2.8f, 7.6f);
            }
        } else if (blinkPhase_ < 0.34f) {
            float t = blinkPhase_ / 0.34f;
            state_.blink = t * t * (3.0f - 2.0f * t);
        } else if (blinkPhase_ < 0.44f) {
            state_.blink = 1.0f;
        } else {
            float t = (blinkPhase_ - 0.44f) / 0.56f;
            state_.blink = std::pow(1.0f - t, 2.2f);
        }
    } else {
        state_.blink = 0.0f;
        nextBlinkTimer_ -= dt;
        if (nextBlinkTimer_ <= 0.0f) {
            bool dbl = (Rand01() < 0.18f);
            blinking_ = true;
            blinkPhase_ = 0.0f;
            blinkSpeed_ = (Rand01() < 0.12f) ? RandRange(0.55f, 0.72f) : RandRange(0.92f, 1.18f);
            pendingDoubleBlink_ = dbl;
            state_.justBlinked = true;
        }
    }
}

const char* EyeBehavior::StatusTag() const {
    switch (state_.mode) {
        case EyeMode::Locked:   return "[ TARGET LOCKED ]";
        case EyeMode::Alert:    return "[ ALERT // WATCHING ]";
        case EyeMode::Scanning: return "[ SCANNING... ]";
        case EyeMode::Watching:
        default:                return "[ WATCHING ]";
    }
}
