#include "Monsters.h"

#include "Map.h"

namespace {

constexpr Vec3 kDefaultSpawn{0.0f, kFloorHeight, 15.0f};
constexpr Vec3 kLookDirection{0.0f, 0.0f, -1.0f};
constexpr float kPicoFreezeDot = 0.6f;
constexpr float kWaypointReachedDistance = 1.2f;

Monster makeMonster(MonsterType type, Vec3 spawn) {
    switch (type) {
        case MonsterType::Daisy:  return {type, spawn, {}, MonsterState::Patrol, 3.8f, 7.8f, 12.0f, 1.6f};
        case MonsterType::Kikker: return {type, spawn, {}, MonsterState::Patrol, 4.2f, 8.5f, 10.0f, 1.4f};
        case MonsterType::Pico:   return {type, spawn, {}, MonsterState::Patrol, 4.5f, 9.0f, 15.0f, 1.5f};
        case MonsterType::Bob:    return {type, spawn, {}, MonsterState::Patrol, 2.0f, 5.0f, 18.0f, 2.2f};
    }
    return {};
}

bool isStalker(MonsterType type) { return type == MonsterType::Pico; }

constexpr float kMonsterRadius = 0.5f;
constexpr float kMonsterCenterHeight = 1.0f;

// Монстр не должен проходить сквозь стены: выталкиваем его центр из коробок карты.
void pushOutOfWalls(Vec3& position, const std::vector<Box>& colliders) {
    const Vec3 center = position + Vec3{0.0f, kMonsterCenterHeight, 0.0f};
    for (const Box& box : colliders) {
        Vec3 normal;
        float penetration = 0.0f;
        if (box.penetrate(center, kMonsterRadius, normal, penetration)) {
            position += normal * penetration;
        }
    }
}

}  // namespace

void Monsters::spawnHorrorSquad(const std::vector<Vec3>& waypoints, const std::vector<Vec3>& monsterSpawns) {
    monsters_.clear();
    waypoints_ = waypoints;

    const auto spawnAt = [&](size_t i, Vec3 fallback) {
        return i < monsterSpawns.size() ? monsterSpawns[i] : fallback;
    };
    monsters_.push_back(makeMonster(MonsterType::Daisy, spawnAt(0, {12.0f, kFloorHeight, 12.0f})));
    monsters_.push_back(makeMonster(MonsterType::Kikker, spawnAt(1, {-12.0f, kFloorHeight, 12.0f})));
    monsters_.push_back(makeMonster(MonsterType::Pico, spawnAt(2, {12.0f, kFloorHeight, -12.0f})));
    monsters_.push_back(makeMonster(MonsterType::Bob, spawnAt(3, {0.0f, kFloorHeight, 15.0f})));
}

void Monsters::clear() { monsters_.clear(); }

std::optional<MonsterType> Monsters::update(float deltaTime, Vec3 playerPosition, bool playerSafe,
                                            const std::vector<Box>& colliders) {
    std::optional<MonsterType> jumpscareCaught;
    if (deltaTime <= 0.0f) return jumpscareCaught;

    for (Monster& monster : monsters_) {
        updateMonster(monster, deltaTime, playerPosition, playerSafe, colliders, jumpscareCaught);
    }
    return jumpscareCaught;
}

void Monsters::updateMonster(Monster& monster, float deltaTime, Vec3 playerPosition, bool playerSafe,
                             const std::vector<Box>& colliders, std::optional<MonsterType>& jumpscareCaught) {
    const float distToPlayer = monster.position.distanceTo(playerPosition);

    const Vec3 dirToMonster = (monster.position - playerPosition).normalized();
    const bool playerLooksAtStalker =
            isStalker(monster.type) && dirToMonster.dot(kLookDirection.normalized()) > kPicoFreezeDot;
    if (playerLooksAtStalker) {
        monster.velocity = {};
        return;
    }

    switch (monster.state) {
        case MonsterState::Patrol:
            if (!playerSafe && distToPlayer <= monster.detectionRadius) {
                monster.state = MonsterState::Chase;
            } else {
                patrol(monster);
            }
            break;

        case MonsterState::Chase:
            if (playerSafe || distToPlayer > monster.detectionRadius * 1.5f) {
                monster.state = MonsterState::Patrol;
            } else if (distToPlayer <= monster.attackRadius) {
                monster.state = MonsterState::Jumpscare;
                jumpscareCaught = monster.type;
            } else {
                chase(monster, playerPosition);
            }
            break;

        case MonsterState::Jumpscare:
            monster.velocity = {};
            break;
    }

    monster.position += monster.velocity * deltaTime;
    pushOutOfWalls(monster.position, colliders);
}

void Monsters::patrol(Monster& monster) {
    if (waypoints_.empty()) return;

    const Vec3 target = waypoints_[monster.currentWaypointIndex];
    if (monster.position.distanceTo(target) < kWaypointReachedDistance) {
        monster.currentWaypointIndex = (monster.currentWaypointIndex + 1) % static_cast<int>(waypoints_.size());
    } else {
        monster.velocity = (target - monster.position).normalized() * monster.patrolSpeed;
    }
}

void Monsters::chase(Monster& monster, Vec3 playerPosition) {
    const Vec3 target{playerPosition.x, monster.position.y, playerPosition.z};
    monster.velocity = (target - monster.position).normalized() * monster.chaseSpeed;
}

void Monsters::resetAll(const std::vector<Vec3>& spawns) {
    for (size_t i = 0; i < monsters_.size(); ++i) {
        Monster& monster = monsters_[i];
        monster.position = i < spawns.size() ? spawns[i] : kDefaultSpawn;
        monster.velocity = {};
        monster.state = MonsterState::Patrol;
    }
}

const char* monsterName(MonsterType type) {
    switch (type) {
        case MonsterType::Daisy:  return "🔴 Дейзи (Daisy)";
        case MonsterType::Kikker: return "🟢 Киккер (Kikker)";
        case MonsterType::Pico:   return "🖤 Пико (Pico / Shadow)";
        case MonsterType::Bob:    return "🔥 Боб (Bob Lava Monster)";
    }
    return "";
}

const char* monsterDescription(MonsterType type) {
    switch (type) {
        case MonsterType::Daisy:  return "Главный красный бабуин с жуткой улыбкой из оригинала";
        case MonsterType::Kikker: return "Лягушка-бабун, выпрыгивающая из темных углов";
        case MonsterType::Pico:   return "Теневой монстр со светящимися глазами. Замирает под взглядом";
        case MonsterType::Bob:    return "Огромный огненный монстр-гигант из глубокого лабиринта";
    }
    return "";
}

uint32_t monsterColorArgb(MonsterType type) {
    switch (type) {
        case MonsterType::Daisy:  return 0xFFFF1744u;
        case MonsterType::Kikker: return 0xFF4CAF50u;
        case MonsterType::Pico:   return 0xFF212121u;
        case MonsterType::Bob:    return 0xFFFF5722u;
    }
    return 0xFFFFFFFFu;
}
