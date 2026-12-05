#pragma once

#include <vector>

#include "Map.h"
#include "Vec3.h"

struct HandState {
    Vec3 localPosition;
    Vec3 worldPosition;
    Vec3 velocity;
    bool isTouchingSurface = false;
};

class Locomotion {
public:
    static constexpr float kHandRadius = 0.11f;
    static constexpr float kBodyRadius = 0.35f;
    static constexpr float kMaxJumpSpeed = 14.0f;
    static constexpr float kBounceMultiplier = 1.15f;
    static constexpr float kGravity = -9.81f;
    static constexpr float kMaxFallSpeed = -25.0f;
    static constexpr float kFrictionGround = 0.85f;
    // Медленное касание (дрожание трекинга, опущенная рука) не должно подбрасывать тело.
    static constexpr float kMinPushSpeed = 0.8f;

    Locomotion();

    void clearColliders();
    void addCollider(const Box& box);
    void resetBody(Vec3 position);

    void update(float deltaTime, Vec3 handOrigin, Vec3 leftHandLocal, Vec3 rightHandLocal);

    Vec3 playerPosition{0.0f, 0.0f, 0.0f};  // уровень пола под ногами
    Vec3 playerVelocity;
    bool isGrounded = false;
    float lastImpactStrength = 0.0f;  // 0, если в этом кадре не было касания
    HandState leftHand;
    HandState rightHand;

private:
    bool resolveBodyCollisions();

    std::vector<Box> colliders_;
    bool handsInitialized_ = false;
};
