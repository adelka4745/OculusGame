#include "Map.h"

#include <algorithm>

namespace {

float clampf(float v, float lo, float hi) { return std::min(std::max(v, lo), hi); }

constexpr float kPenetrateEpsilon = 0.0001f;

// x, z, высота дерева
constexpr float kForestTrees[][3] = {
    {-12.0f, 6.0f, 9.0f},  {-18.0f, -6.0f, 9.0f}, {-22.0f, 10.0f, 7.0f}, {-14.0f, 20.0f, 10.0f},
    {-30.0f, -22.0f, 8.0f}, {-8.0f, 26.0f, 6.0f},  {14.0f, -16.0f, 9.0f}, {20.0f, -6.0f, 7.0f},
    {24.0f, 12.0f, 10.0f}, {12.0f, 22.0f, 8.0f},  {30.0f, -30.0f, 9.0f}, {34.0f, 4.0f, 7.0f},
    {-34.0f, 28.0f, 10.0f}, {4.0f, -30.0f, 8.0f}, {28.0f, 30.0f, 8.0f},  {-6.0f, -30.0f, 9.0f},
};

// Стены вокруг сейф-зоны с проёмом по южной стороне (сторона zone.max.z).
void addSafeZoneWalls(std::vector<Box>& colliders, const Box& zone) {
    constexpr float kWall = 0.3f;
    constexpr float kDoorHalfWidth = 1.0f;
    const float doorX = (zone.min.x + zone.max.x) * 0.5f;
    colliders.push_back({{zone.min.x - kWall, 0.0f, zone.min.z - kWall}, {zone.max.x + kWall, zone.max.y, zone.min.z}});
    colliders.push_back({{zone.min.x - kWall, 0.0f, zone.min.z}, {zone.min.x, zone.max.y, zone.max.z}});
    colliders.push_back({{zone.max.x, 0.0f, zone.min.z}, {zone.max.x + kWall, zone.max.y, zone.max.z}});
    colliders.push_back({{zone.min.x - kWall, 0.0f, zone.max.z}, {doorX - kDoorHalfWidth, zone.max.y, zone.max.z + kWall}});
    colliders.push_back({{doorX + kDoorHalfWidth, 0.0f, zone.max.z}, {zone.max.x + kWall, zone.max.y, zone.max.z + kWall}});
}

void addTree(MapData& map, float x, float z, float height) {
    map.colliders.push_back({{x - 0.25f, 0.0f, z - 0.25f}, {x + 0.25f, height * 0.6f, z + 0.25f}});
    map.colliders.push_back({{x - 1.2f, height * 0.55f, z - 1.2f}, {x + 1.2f, height, z + 1.2f}, true});
}

void liftToFloor(MapData& map) {
    for (Box& box : map.colliders) {
        box.min.y += kFloorHeight;
        box.max.y += kFloorHeight;
    }
    map.playerSpawnPoint.y += kFloorHeight;
    for (Vec3& p : map.monsterSpawns) p.y += kFloorHeight;
    for (Vec3& p : map.waypoints) p.y += kFloorHeight;
    if (map.hasSafeZone) {
        map.safeZone.min.y += kFloorHeight;
        map.safeZone.max.y += kFloorHeight;
    }
    if (map.hasComputer) {
        map.computer.min.y += kFloorHeight;
        map.computer.max.y += kFloorHeight;
    }
}

}  // namespace

Vec3 Box::closestPoint(const Vec3& p) const {
    return {clampf(p.x, min.x, max.x), clampf(p.y, min.y, max.y), clampf(p.z, min.z, max.z)};
}

bool Box::contains(const Vec3& p) const {
    return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
}

bool Box::penetrate(const Vec3& center, float radius, Vec3& normal, float& penetration) const {
    const Vec3 closest = closestPoint(center);
    const float dist = center.distanceTo(closest);
    if (dist > kPenetrateEpsilon) {
        if (dist >= radius) return false;
        penetration = radius - dist;
        normal = (center - closest).normalized();
        return true;
    }

    struct Face {
        float depth;
        Vec3 normal;
    };
    const Face faces[] = {
        {center.x - min.x, {-1.0f, 0.0f, 0.0f}}, {max.x - center.x, {1.0f, 0.0f, 0.0f}},
        {center.y - min.y, {0.0f, -1.0f, 0.0f}}, {max.y - center.y, {0.0f, 1.0f, 0.0f}},
        {center.z - min.z, {0.0f, 0.0f, -1.0f}}, {max.z - center.z, {0.0f, 0.0f, 1.0f}},
    };
    const Face* nearest = &faces[0];
    for (const Face& face : faces) {
        if (face.depth < nearest->depth) nearest = &face;
    }
    normal = nearest->normal;
    penetration = nearest->depth + radius;
    return true;
}

MapData MapData::forest() {
    MapData map;
    map.type = MapType::Forest;
    map.colliders = {
        {{-50.0f, -1.0f, -50.0f}, {50.0f, 0.0f, 50.0f}},   // земля
        {{-1.5f, 0.0f, -1.5f}, {1.5f, 12.0f, 1.5f}},       // ствол
        {{-5.0f, 3.0f, -1.5f}, {-1.5f, 3.5f, 1.5f}},       // ветка
        {{1.5f, 6.0f, -2.0f}, {5.0f, 6.5f, 2.0f}},         // ветка
        {{-2.0f, 9.0f, 1.5f}, {2.0f, 9.5f, 5.0f}},         // ветка
        {{8.0f, 0.0f, 10.0f}, {14.0f, 1.0f, 16.0f}},       // холм
        {{-26.0f, 0.0f, -12.0f}, {-20.0f, 1.6f, -6.0f}},   // холм
        {{20.0f, 0.0f, -22.0f}, {28.0f, 0.8f, -14.0f}},    // холм
    };
    for (const auto& tree : kForestTrees) {
        addTree(map, tree[0], tree[1], tree[2]);
    }
    map.hasComputer = true;
    // Экран перед стартом: в вытянутой руке (0.6 м вперёд), без коллайдера, чтобы рука не захватывала его.
    map.computer = {{-0.3f, 0.5f, -5.75f}, {0.3f, 1.0f, -5.55f}};
    map.playerSpawnPoint = {0.0f, 0.0f, -5.0f};
    map.monsterSpawns = {{0.0f, 0.0f, 15.0f}};
    map.ambientFogDensity = 0.05f;
    map.isHorrorTheme = false;
    liftToFloor(map);
    return map;
}

MapData MapData::scaryBaboonHorror() {
    MapData map;
    map.type = MapType::ScaryBaboonHorror;
    map.colliders = {
        {{-40.0f, -1.0f, -40.0f}, {40.0f, 0.0f, 40.0f}},   // пол
        {{-20.0f, 0.0f, -20.0f}, {20.0f, 6.0f, -19.0f}},   // северная стена
        {{-20.0f, 0.0f, 19.0f}, {20.0f, 6.0f, 20.0f}},     // южная стена
        {{-20.0f, 0.0f, -20.0f}, {-19.0f, 6.0f, 20.0f}},   // западная стена
        {{19.0f, 0.0f, -20.0f}, {20.0f, 6.0f, 20.0f}},     // восточная стена
        {{-10.0f, 0.0f, -10.0f}, {5.0f, 6.0f, -9.0f}},     // перегородка
        {{-5.0f, 0.0f, 0.0f}, {10.0f, 6.0f, 1.0f}},        // перегородка
        {{-15.0f, 0.0f, 5.0f}, {-5.0f, 6.0f, 6.0f}},       // перегородка
        {{6.0f, 0.0f, -6.0f}, {8.0f, 1.8f, -4.0f}},        // ящик
        {{7.0f, 0.0f, -4.0f}, {8.5f, 1.2f, -2.5f}},        // ящик
        {{-12.0f, 0.0f, -15.0f}, {-10.5f, 4.0f, -13.5f}},  // колонна
        {{12.0f, 0.0f, 14.0f}, {13.5f, 4.0f, 15.5f}},      // колонна
        {{-16.0f, 0.0f, 12.0f}, {-13.0f, 1.0f, 14.0f}},    // завал
        {{14.0f, 0.0f, -14.0f}, {17.0f, 0.6f, -11.0f}},    // завал
        {{-2.0f, 0.0f, 12.0f}, {2.0f, 0.5f, 13.0f}},       // обломки
        {{-6.0f, 0.0f, -2.0f}, {-4.5f, 2.2f, -0.5f}},      // шкаф
        {{16.0f, 0.0f, 4.0f}, {18.0f, 2.8f, 6.0f}},        // шкаф
    };
    map.safeZone = {{-3.0f, 0.0f, -19.0f}, {3.0f, 3.0f, -12.0f}};
    addSafeZoneWalls(map.colliders, map.safeZone);
    map.hasSafeZone = true;
    map.playerSpawnPoint = {0.0f, 0.0f, -15.0f};
    map.monsterSpawns = {
        {12.0f, 0.0f, 12.0f},   // Дейзи
        {-12.0f, 0.0f, 12.0f},  // Киккер
        {12.0f, 0.0f, -12.0f},  // Пико
        {0.0f, 0.0f, 15.0f},    // Боб
    };
    map.waypoints = {
        {-12.0f, 0.0f, -12.0f},
        {12.0f, 0.0f, -12.0f},
        {12.0f, 0.0f, 12.0f},
        {-12.0f, 0.0f, 12.0f},
    };
    map.ambientFogDensity = 0.85f;
    map.isHorrorTheme = true;
    liftToFloor(map);
    return map;
}
