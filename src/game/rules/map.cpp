//
// Created by gotta-franco on 12/20/26.
//
#include "game/rules/map.hpp"
#include <algorithm>
#include <array>
#include <set>

namespace {
    struct Edge {
        int floor;
        int from;
        int to;
    };

    bool crosses(const std::vector<Edge>& edges, int floor, int from, int to) {
        for(const Edge& e : edges) {
            if(e.floor!=floor) {
                continue;
            }
            if((e.from<from && e.to>to) || (e.from>from && e.to<to)) {
                return true;
            }
        }
        return false;
    }

    Room random_room(int ascension, std::mt19937& rng) {
        const int monster=ascension>=1 ? 45 : 53;
        const int elite=ascension>=1 ? 16 : 8;
        const int roll=std::uniform_int_distribution<int>(0, 99)(rng);
        if(roll<monster) {
            return Room::Monster;
        }
        if (roll<monster+22) {
            return Room::Event;
        }
        if(roll<monster+22+elite) {
            return Room::Elite;
        }
        if(roll<monster+22+elite+12) {
            return Room::Rest;
        }
        return Room::Merchant;
    }

    bool restricted(Room room) {
        return room==Room::Elite || room==Room::Merchant || room==Room::Rest;
    }
} //namespace

const MapNode* GameMap::at(int floor, int col) const {
    for(const MapNode& node : nodes) {
        if(node.floor==floor && node.col==col) {
            return &node;
        }
    }
    return nullptr;
}

std::vector<const MapNode*> GameMap::floor_nodes(int floor) const {
    std::vector<const MapNode*> result;
    for(const MapNode& node : nodes) {
        if(node.floor==floor) {
            result.push_back(&node);
        }
    }
    return result;
}

const MapNode& GameMap::boss() const {
    return *at(MAP_FLOORS, MAP_COLUMNS/2);
}

std::vector<const MapNode*> GameMap::choices(const MapNode *from) const {
    if(!from) {
        return floor_nodes(0);
    }
    if(from->floor==MAP_FLOORS) {
        return {};
    }
    std::vector<const MapNode*> result;
    if(from->floor==MAP_FLOORS-1) {
        result.push_back(&boss());
        return result;
    }
    for(int col : from->next) {
        result.push_back(at(from->floor+1, col));
    }
    return result;
}

GameMap generate_map(int ascension, std::mt19937& rng) {
    std::vector<Edge> edges;
    std::set<std::pair<int, int>> present;
    int first_start=-1;
    for(int path=0; path<MAP_PATHS; ++path) {
        int col = std::uniform_int_distribution<int>(0, MAP_COLUMNS - 1)(rng);
        if (path == 1) {
            while (col == first_start) {
                col = std::uniform_int_distribution<int>(0, MAP_COLUMNS - 1)(rng);
            }
        }
        if(path==0) {
            first_start=col;
        }
        present.insert({0, col});
        for(int floor=0; floor<MAP_FLOORS-1; ++floor) {
            std::vector<int> options;
            for(int to=std::max(0, col-1); to<=std::min(MAP_COLUMNS-1, col+1); ++to) {
                if(!crosses(edges, floor, col, to)) {
                    options.push_back(to);
                }
            }
            if(options.empty()) {
                options.push_back(col);
            }
            const int to=options[std::uniform_int_distribution<std::size_t>(0, options.size()-1)(rng)];
            const bool known=std::any_of(edges.begin(), edges.end(), [&](const Edge& e){
                return e.floor==floor && e.from==col && e.to==to;
            });
            if(!known) {
                edges.push_back({floor, col, to});
            }
            present.insert({floor+1, to});
            col=to;
        }
    }
    GameMap map;
    for(const auto& [floor, col] : present) {
        MapNode node;
        node.floor=floor;
        node.col=col;
        for(const Edge& e : edges) {
            if(e.floor==floor && e.from==col) {
                node.next.push_back(e.to);
            }
        }
        std::sort(node.next.begin(), node.next.end());
        map.nodes.push_back(node);
    }
    MapNode boss;
    boss.floor=MAP_FLOORS;
    boss.col=MAP_COLUMNS/2;
    boss.room=Room::Boss;
    map.nodes.push_back(boss);
    std::array<std::array<bool, MAP_COLUMNS>, MAP_FLOORS+1> assigned{};
    auto parents_of=[&](const MapNode& node) {
        std::vector<const MapNode*> parents;
        if(node.floor==0) {
            return parents;
        }
        for (const MapNode& other : map.nodes) {
            if(other.floor==node.floor-1 && std::find(other.next.begin(), other.next.end(), node.col)!=other.next.end()) {
                parents.push_back(&other);
            }
        }
        return parents;
    };
    for(MapNode& node : map.nodes) {
        if(node.floor==MAP_FLOORS) {
            break;
        }
        if(node.floor==0) {
            node.room=Room::Monster;
        }
        else if(node.floor==8) {
            node.room=Room::Treasure;
        }
        else if (node.floor==MAP_FLOORS-1) {
            node.room=Room::Rest;
        }
        else {
            const std::vector<const MapNode*> parents=parents_of(node);
            for (int tries=0;; ++tries) {
                const Room room=random_room(ascension, rng);
                bool ok=tries>=2000;
                if(!ok) {
                    ok=true;
                    if((room==Room::Elite || room==Room::Rest) && node.floor<5) {
                        ok=false;
                    }
                    if(room==Room::Rest && node.floor==MAP_FLOORS-2) {
                        ok=false;
                    }
                    for(const MapNode* parent : parents) {
                        if(restricted(room) && parent->room==room) {
                            ok=false;
                        }
                        for(int sibling_col : parent->next) {
                            const MapNode* sibling=map.at(node.floor, sibling_col);
                            if(tries<300 && sibling!=&node && assigned[node.floor][sibling_col] && sibling->room==room) {
                                ok=false;
                            }
                        }
                    }
                }
                if(ok) {
                    node.room=room;
                    break;
                }
            }
        }
        assigned[node.floor][node.col]=true;
    }
    return map;
}

const char* room_name(Room room) {
    switch(room) {
        case Room::Monster: return "Monster";
        case Room::Event: return "Event";
        case Room::Elite: return "Elite";
        case Room::Rest: return "Rest";
        case Room::Merchant: return "Merchant";
        case Room::Treasure: return "Treasure";
        case Room::Boss: return "Boss";
    }
    return "?";
}