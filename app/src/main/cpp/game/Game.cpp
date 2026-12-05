#include "Game.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kRubleIntervalSeconds = 3.0f;
constexpr int kRublesPerInterval = 25;
constexpr int kRublesPerTag = 100;
constexpr float kJumpscareAutoResetSeconds = 2.5f;
constexpr float kDangerRadius = 12.0f;
constexpr float kShopSlotRadius = 0.15f;
constexpr float kTurnStepRadians = 0.7853982f;
constexpr size_t kMaxNameLength = 12;

}  // namespace

Game::Game() { loadMap(MapType::Forest); }

void Game::loadMap(MapType type) {
    // Canyon в исходной версии загружал лесную карту, сохраняем это поведение.
    map_ = type == MapType::ScaryBaboonHorror ? MapData::scaryBaboonHorror() : MapData::forest();

    locomotion_.clearColliders();
    for (const Box& box : map_.colliders) {
        locomotion_.addCollider(box);
    }
    locomotion_.resetBody(map_.playerSpawnPoint);

    if (map_.isHorrorTheme) {
        monsters_.spawnHorrorSquad(map_.waypoints, map_.monsterSpawns);
    } else {
        monsters_.clear();
    }

    jumpscareActive_ = false;
    jumpscareMonsterName_ = "";
}

Vec3 Game::viewOrigin() const {
    const Vec3& feet = locomotion_.playerPosition;
    return {feet.x, feet.y - kFloorHeight, feet.z};
}

void Game::update(float dt, Vec3 /*headPosition*/, const HandInput& left, const HandInput& right) {
    if (dt <= 0.0f) return;

    jumpscareStartedThisFrame_ = false;
    locomotion_.update(dt, viewOrigin(), rotateTracking(left.position), rotateTracking(right.position));
    handleTriggers(left, right);

    if (jumpscareActive_) {
        jumpscareTimerSeconds_ += dt;
        if (jumpscareTimerSeconds_ >= kJumpscareAutoResetSeconds) dismissJumpscare();
    }

    if (map_.isHorrorTheme) {
        const bool playerSafe = map_.hasSafeZone && map_.safeZone.contains(locomotion_.playerPosition);
        if (auto caught = monsters_.update(dt, locomotion_.playerPosition, playerSafe, map_.colliders)) {
            jumpscareActive_ = true;
            jumpscareTimerSeconds_ = 0.0f;
            jumpscareStartedThisFrame_ = true;
            jumpscareMonsterName_ = monsterName(*caught);
            role_ = MonkeyRole::Tagged;
        }

        survivalTimerSeconds_ += dt;
        if (survivalTimerSeconds_ >= kRubleIntervalSeconds) {
            survivalTimerSeconds_ = 0.0f;
            if (!jumpscareActive_) {
                shop_.addHorrorRubles(kRublesPerInterval);
            }
        }
    }
}

MapType Game::mapType() const { return map_.type; }

bool Game::isHorrorTheme() const { return map_.isHorrorTheme; }

const std::vector<Box>& Game::colliders() const { return map_.colliders; }

void Game::switchMap() {
    loadMap(map_.isHorrorTheme ? MapType::Forest : MapType::ScaryBaboonHorror);
}

Vec3 Game::shopSlotPosition(size_t index) const {
    const Vec3& base = map_.playerSpawnPoint;
    const float offset = static_cast<float>(index) - 2.0f;
    return {base.x + offset * 0.4f, base.y + 1.0f, base.z - 1.2f};
}

const Box* Game::computerScreen() const { return map_.hasComputer ? &map_.computer : nullptr; }

Vec3 Game::handColor() const {
    for (const ShopItem& item : shop_.items()) {
        if (!item.equipped) continue;
        if (item.id == "golden_hands") return {1.0f, 0.8f, 0.2f};
        if (item.id == "skeleton_skin") return {0.9f, 0.9f, 0.8f};
    }
    return furPreset(furPreset_);
}

Vec3 Game::furPreset(int index) {
    static const Vec3 presets[kFurPresetCount] = {{0.55f, 0.36f, 0.18f}, {0.9f, 0.45f, 0.1f}, {0.5f, 0.5f, 0.52f}, {0.1f, 0.1f, 0.1f}};
    return presets[index];
}

Vec3 Game::rotateTracking(Vec3 local) const {
    const float c = std::cos(yawOffset_);
    const float s = std::sin(yawOffset_);
    return {local.x * c + local.z * s, local.y, -local.x * s + local.z * c};
}

std::vector<ComputerButton> Game::computerButtons() const {
    std::vector<ComputerButton> buttons;
    const char* tabNames[] = {"ROOM", "COLOR", "TURN", "NAME"};
    for (int i = 0; i < 4; ++i) {
        buttons.push_back({i * 0.15f, 0.42f, 0.15f, 0.08f, tabNames[i], ComputerAction::SelectTab, i,
                           static_cast<int>(computerTab_) == i});
    }
    if (computerTab_ == ComputerTab::Color) {
        const char* names[] = {"BROWN", "ORANGE", "GREY", "BLACK"};
        for (int i = 0; i < kFurPresetCount; ++i) {
            buttons.push_back({0.05f + (i % 2) * 0.27f, 0.22f - (i / 2) * 0.12f, 0.23f, 0.1f, names[i],
                               ComputerAction::SetFur, i, furPreset_ == i});
        }
    } else if (computerTab_ == ComputerTab::Turn) {
        buttons.push_back({0.05f, 0.2f, 0.25f, 0.1f, "LEFT 45", ComputerAction::TurnLeft, 0, false});
        buttons.push_back({0.3f, 0.2f, 0.25f, 0.1f, "RIGHT 45", ComputerAction::TurnRight, 0, false});
    } else if (computerTab_ == ComputerTab::Name) {
        const char* rows[] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ"};
        const float rowY[] = {0.2f, 0.13f, 0.06f};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; rows[r][c] != '\0'; ++c) {
                buttons.push_back({0.03f + c * 0.056f, rowY[r], 0.05f, 0.055f, std::string(1, rows[r][c]),
                                   ComputerAction::Key, rows[r][c], false});
            }
        }
        buttons.push_back({0.42f, 0.06f, 0.15f, 0.055f, "DEL", ComputerAction::Backspace, 0, false});
    }
    return buttons;
}

std::optional<ComputerButton> Game::computerButtonAt(const Box& screen, Vec3 hand) const {
    const float u = hand.x - screen.min.x;
    const float v = hand.y - screen.min.y;
    for (const ComputerButton& button : computerButtons()) {
        if (u >= button.x && u <= button.x + button.w && v >= button.y && v <= button.y + button.h) return button;
    }
    return std::nullopt;
}

void Game::applyComputerButton(const ComputerButton& button) {
    switch (button.action) {
        case ComputerAction::SelectTab:
            computerTab_ = static_cast<ComputerTab>(button.value);
            if (computerTab_ == ComputerTab::Room) switchMap();
            break;
        case ComputerAction::Key:
            if (playerName_.size() < kMaxNameLength) playerName_ += static_cast<char>(button.value);
            break;
        case ComputerAction::Backspace:
            if (!playerName_.empty()) playerName_.pop_back();
            break;
        case ComputerAction::TurnLeft:
            yawOffset_ -= kTurnStepRadians;
            break;
        case ComputerAction::TurnRight:
            yawOffset_ += kTurnStepRadians;
            break;
        case ComputerAction::SetFur:
            furPreset_ = button.value;
            break;
    }
}

void Game::handleTriggers(const HandInput& left, const HandInput& right) {
    const HandInput* hands[] = {&left, &right};
    const Vec3 handWorld[] = {locomotion_.leftHand.worldPosition, locomotion_.rightHand.worldPosition};
    for (int h = 0; h < 2; ++h) {
        const bool pressedNow = hands[h]->triggerPressed && !triggerWasDown_[h];
        triggerWasDown_[h] = hands[h]->triggerPressed;
        if (!pressedNow) continue;

        const Box* screen = computerScreen();
        if (screen && screen->closestPoint(handWorld[h]).distanceTo(handWorld[h]) < Locomotion::kHandRadius) {
            if (const std::optional<ComputerButton> button = computerButtonAt(*screen, handWorld[h])) {
                applyComputerButton(*button);
            }
            continue;
        }
        if (!shopOpen_) continue;

        const std::vector<ShopItem>& items = shop_.items();
        for (size_t i = 0; i < items.size(); ++i) {
            if (shopSlotPosition(i).distanceTo(handWorld[h]) > kShopSlotRadius) continue;
            if (items[i].purchased) {
                shop_.toggleEquipItem(items[i].id);
            } else {
                shop_.buyItem(items[i].id);
            }
            break;
        }
    }
}

std::vector<MonsterView> Game::monsters() const {
    std::vector<MonsterView> views;
    views.reserve(monsters_.all().size());
    for (const Monster& m : monsters_.all()) {
        views.push_back({m.position, m.state, monsterName(m.type), monsterDescription(m.type)});
    }
    return views;
}

float Game::dangerLevel() const {
    if (!map_.isHorrorTheme) return 0.0f;
    float nearest = kDangerRadius;
    for (const Monster& m : monsters_.all()) {
        nearest = std::min(nearest, m.position.distanceTo(locomotion_.playerPosition));
    }
    return 1.0f - nearest / kDangerRadius;
}

void Game::dismissJumpscare() {
    jumpscareActive_ = false;
    jumpscareTimerSeconds_ = 0.0f;
    jumpscareMonsterName_ = "";
    locomotion_.resetBody(map_.playerSpawnPoint);
    monsters_.resetAll(map_.monsterSpawns);
    role_ = MonkeyRole::Normal;
}

bool Game::checkTagCollision(Vec3 otherPlayerPosition, float tagRadius) {
    if (role_ != MonkeyRole::Tagged) return false;

    if (locomotion_.playerPosition.distanceTo(otherPlayerPosition) <= tagRadius) {
        shop_.addHorrorRubles(kRublesPerTag);
        return true;
    }
    return false;
}
