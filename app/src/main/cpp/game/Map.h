#pragma once

#include <vector>

#include "Vec3.h"

struct Box {
    Vec3 min;
    Vec3 max;
    bool foliage = false;

    Vec3 closestPoint(const Vec3& p) const;
    bool contains(const Vec3& p) const;
    // Выталкивает сферу из коробки; внутри коробки выталкивает через ближайшую грань.
    bool penetrate(const Vec3& center, float radius, Vec3& normal, float& penetration) const;
};

enum class MapType { Forest, ScaryBaboonHorror, Canyon };

// Мировая высота виртуального пола (уровень груди). Руки в покое тела висят над полом.
// Высота виртуального пола относительно реального пола комнаты.
constexpr float kFloorHeight = 0.9f;

struct MapData {
    MapType type = MapType::Forest;
    std::vector<Box> colliders;
    // Зона, где монстры не замечают игрока; пустая на картах без безопасного места.
    Box safeZone{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    bool hasSafeZone = false;
    bool hasComputer = false;
    Box computer{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    Vec3 playerSpawnPoint;
    std::vector<Vec3> monsterSpawns;
    std::vector<Vec3> waypoints;
    float ambientFogDensity = 0.05f;
    bool isHorrorTheme = false;

    static MapData forest();
    static MapData scaryBaboonHorror();
};
