#pragma once
#include <random>
#include <vector>

enum class Room {
    Monster,
    Event,
    Elite,
    Rest,
    Merchant,
    Treasure,
    Boss
};

constexpr int MAP_COLUMNS=5;
constexpr int MAP_FLOORS=15;
constexpr int MAP_PATHS=4;

struct MapNode {
    int floor=0;
    int col=0;
    Room room=Room::Monster;
    std::vector<int> next;
};

struct GameMap {
    std::vector<MapNode> nodes;
    const MapNode* at(int floor, int col) const;
    std::vector<const MapNode*> floor_nodes(int floor) const;
    std::vector<const MapNode*> choices(const MapNode* from) const;
    const MapNode& boss() const;
};

GameMap generate_map(int ascension, std::mt19937& rng);
const char* room_name(Room room);