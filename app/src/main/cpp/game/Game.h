#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Locomotion.h"
#include "Map.h"
#include "Monsters.h"
#include "Shop.h"
#include "Vec3.h"

struct MonsterView {
    Vec3 position;
    MonsterState state;
    const char* name;
    const char* description;
};

struct HandInput {
    Vec3 position;
    Vec3 velocity;
    bool gripPressed = false;
    bool triggerPressed = false;
};

enum class MonkeyRole { Normal, Tagged };

enum class ComputerTab { Room, Color, Turn, Name };
enum class ComputerAction { SelectTab, Key, Backspace, TurnLeft, TurnRight, SetFur };

// Прямоугольник кнопки в координатах экрана компьютера (метры от нижнего левого угла).
struct ComputerButton {
    float x;
    float y;
    float w;
    float h;
    std::string label;
    ComputerAction action;
    int value;
    bool active = false;
};

class Game {
public:
    Game();

    void loadMap(MapType type);
    void switchMap();
    void toggleShop() { shopOpen_ = !shopOpen_; }
    bool shopOpen() const { return shopOpen_; }
    Vec3 shopSlotPosition(size_t index) const;
    const Box* computerScreen() const;
    Vec3 handColor() const;
    static constexpr int kFurPresetCount = 4;
    static Vec3 furPreset(int index);
    ComputerTab computerTab() const { return computerTab_; }
    const std::string& playerName() const { return playerName_; }
    std::vector<ComputerButton> computerButtons() const;
    Vec3 rotateTracking(Vec3 local) const;
    float trackingYaw() const { return yawOffset_; }
    void update(float dt, Vec3 headPosition, const HandInput& left, const HandInput& right);

    MapType mapType() const;
    bool isHorrorTheme() const;
    const std::vector<Box>& colliders() const;
    std::vector<MonsterView> monsters() const;

    Vec3 viewOrigin() const;

    Vec3 playerPosition() const { return locomotion_.playerPosition; }
    Vec3 playerVelocity() const { return locomotion_.playerVelocity; }
    Vec3 leftHandPosition() const { return locomotion_.leftHand.worldPosition; }
    Vec3 rightHandPosition() const { return locomotion_.rightHand.worldPosition; }
    float speed() const { return locomotion_.playerVelocity.length(); }
    bool isGrounded() const { return locomotion_.isGrounded; }
    bool leftHandTouching() const { return locomotion_.leftHand.isTouchingSurface; }
    bool rightHandTouching() const { return locomotion_.rightHand.isTouchingSurface; }

    float lastImpactStrength() const { return locomotion_.lastImpactStrength; }
    float dangerLevel() const;
    bool jumpscareJustStarted() const { return jumpscareStartedThisFrame_; }

    bool isJumpscareActive() const { return jumpscareActive_; }
    const char* jumpscareMonsterName() const { return jumpscareMonsterName_; }
    void dismissJumpscare();

    MonkeyRole role() const { return role_; }
    void setRole(MonkeyRole role) { role_ = role; }
    bool checkTagCollision(Vec3 otherPlayerPosition, float tagRadius = 1.0f);

    int horrorRubles() const { return shop_.horrorRubles(); }
    const std::vector<ShopItem>& shopItems() const { return shop_.items(); }
    bool buyItem(const std::string& itemId) { return shop_.buyItem(itemId); }
    void toggleEquipItem(const std::string& itemId) { shop_.toggleEquipItem(itemId); }

private:
    MapData map_;
    Locomotion locomotion_;
    Monsters monsters_;
    Shop shop_;
    MonkeyRole role_ = MonkeyRole::Normal;
    bool shopOpen_ = false;
    bool triggerWasDown_[2] = {false, false};

    void handleTriggers(const HandInput& left, const HandInput& right);
    std::optional<ComputerButton> computerButtonAt(const Box& screen, Vec3 hand) const;
    void applyComputerButton(const ComputerButton& button);
    float yawOffset_ = 0.0f;
    ComputerTab computerTab_ = ComputerTab::Room;
    std::string playerName_ = "MONKEY";
    int furPreset_ = 0;
    float survivalTimerSeconds_ = 0.0f;
    float jumpscareTimerSeconds_ = 0.0f;
    bool jumpscareStartedThisFrame_ = false;
    bool jumpscareActive_ = false;
    const char* jumpscareMonsterName_ = "";
};
