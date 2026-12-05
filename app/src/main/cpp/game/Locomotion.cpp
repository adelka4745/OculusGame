#include "Locomotion.h"

#include <algorithm>
#include <initializer_list>

namespace {

constexpr float kEpsilon = 0.0001f;
constexpr int kSweepSteps = 8;
constexpr float kGroundNormalY = 0.5f;

struct Contact {
    Vec3 normal;
    float penetration = 0.0f;
};

// Первое пересечение сферы руки с коробками на отрезке from→to.
// Отрезок проверяется по шагам, чтобы быстрая рука не проскакивала тонкие поверхности.
// Коробка, в которой рука уже была в начале кадра, не даёт толчка: так покоящаяся ниже пола рука не выталкивает тело.
bool sweepForContact(const std::vector<Box>& colliders, Vec3 from, Vec3 to, float radius, Contact& contact) {
    for (int step = 0; step <= kSweepSteps; ++step) {
        const Vec3 p = from + (to - from) * (static_cast<float>(step) / kSweepSteps);
        for (const Box& box : colliders) {
            Vec3 startNormal;
            float startPenetration = 0.0f;
            if (box.penetrate(from, radius, startNormal, startPenetration)) continue;
            if (box.penetrate(p, radius, contact.normal, contact.penetration)) return true;
        }
    }
    return false;
}

}  // namespace

Locomotion::Locomotion() {
    colliders_.push_back({{-100.0f, -1.0f, -100.0f}, {100.0f, 0.0f, 100.0f}});
}

void Locomotion::clearColliders() { colliders_.clear(); }

void Locomotion::addCollider(const Box& box) { colliders_.push_back(box); }

void Locomotion::resetBody(Vec3 position) {
    playerPosition = position;
    playerVelocity = {};
    handsInitialized_ = false;
    leftHand.isTouchingSurface = false;
    rightHand.isTouchingSurface = false;
}

void Locomotion::update(float deltaTime, Vec3 handOrigin, Vec3 leftHandLocal, Vec3 rightHandLocal) {
    if (deltaTime <= kEpsilon) return;

    // Рука всегда стоит там, где её видит трекинг: относительно тела смещение не меняется.
    const Vec3 bodyStart = playerPosition;
    const Vec3 handBase = handOrigin - playerPosition;
    HandState* hands[] = {&leftHand, &rightHand};
    const Vec3 locals[] = {leftHandLocal, rightHandLocal};

    Vec3 pushOut;  // на сколько тело выталкивается из поверхностей, в которые вошли руки
    bool touchedAny = false;
    bool hasImpulse = false;
    Vec3 impulse;
    lastImpactStrength = 0.0f;

    for (int i = 0; i < 2; ++i) {
        HandState& hand = *hands[i];
        hand.localPosition = locals[i];
        const Vec3 current = bodyStart + handBase + locals[i];
        const Vec3 previous = handsInitialized_ ? hand.worldPosition : current;
        hand.velocity = (current - previous) / deltaTime;
        hand.isTouchingSurface = false;

        Contact contact;
        if (!sweepForContact(colliders_, previous, current, kHandRadius, contact)) continue;

        hand.isTouchingSurface = true;
        touchedAny = true;
        pushOut += contact.normal * contact.penetration;
        lastImpactStrength = std::max(lastImpactStrength, hand.velocity.length());

        const float speed = hand.velocity.length();
        if (speed >= kMinPushSpeed && hand.velocity.dot(contact.normal) < 0.0f) {
            Vec3 candidate = -hand.velocity * kBounceMultiplier;
            if (candidate.length() > kMaxJumpSpeed) candidate = candidate.normalized() * kMaxJumpSpeed;
            impulse = candidate;
            hasImpulse = true;
        }
    }
    handsInitialized_ = true;

    playerPosition = bodyStart + pushOut;
    if (touchedAny) {
        if (hasImpulse) {
            playerVelocity = impulse;
        } else {
            playerVelocity.x *= kFrictionGround;
            playerVelocity.z *= kFrictionGround;
            playerVelocity.y = 0.0f;
        }
    } else {
        playerVelocity.y = std::max(playerVelocity.y + kGravity * deltaTime, kMaxFallSpeed);
    }
    playerPosition += playerVelocity * deltaTime;

    const bool onGround = resolveBodyCollisions();
    for (HandState* hand : hands) {
        hand->worldPosition = playerPosition + handBase + hand->localPosition;
    }
    isGrounded = touchedAny || onGround;
}

bool Locomotion::resolveBodyCollisions() {
    bool onGround = false;
    const Vec3 center = playerPosition + Vec3{0.0f, kBodyRadius, 0.0f};
    for (const Box& box : colliders_) {
        Vec3 normal;
        float penetration = 0.0f;
        if (box.penetrate(center, kBodyRadius, normal, penetration)) {
            playerPosition += normal * penetration;

            const float along = playerVelocity.dot(normal);
            if (along < 0.0f) {
                playerVelocity -= normal * along;
            }
            onGround = onGround || normal.y > kGroundNormalY;
        }
    }
    return onGround;
}
