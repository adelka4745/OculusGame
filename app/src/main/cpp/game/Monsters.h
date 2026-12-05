#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "Map.h"
#include "Vec3.h"

enum class MonsterState { Patrol, Chase, Jumpscare };

enum class MonsterType { Daisy, Kikker, Pico, Bob };

struct Monster {
    MonsterType type;
    Vec3 position;
    Vec3 velocity;
    MonsterState state = MonsterState::Patrol;
    float patrolSpeed;
    float chaseSpeed;
    float detectionRadius;
    float attackRadius;
    int currentWaypointIndex = 0;
};

class Monsters {
public:
    void spawnHorrorSquad(const std::vector<Vec3>& waypoints, const std::vector<Vec3>& monsterSpawns);
    void clear();

    // Возвращает монстра, поймавшего игрока в этом кадре (последнего по порядку).
    std::optional<MonsterType> update(float deltaTime, Vec3 playerPosition, bool playerSafe,
                                      const std::vector<Box>& colliders);
    void resetAll(const std::vector<Vec3>& spawns);

    const std::vector<Monster>& all() const { return monsters_; }

private:
    void updateMonster(Monster& monster, float deltaTime, Vec3 playerPosition, bool playerSafe,
                       const std::vector<Box>& colliders, std::optional<MonsterType>& jumpscareCaught);
    void patrol(Monster& monster);
    void chase(Monster& monster, Vec3 playerPosition);

    std::vector<Monster> monsters_;
    std::vector<Vec3> waypoints_;
};

const char* monsterName(MonsterType type);
const char* monsterDescription(MonsterType type);
uint32_t monsterColorArgb(MonsterType type);
