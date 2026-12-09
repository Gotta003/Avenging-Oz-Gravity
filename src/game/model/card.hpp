#pragma once
#include <string>
#include <vector>
#include "game/model/effect.hpp"

enum class CardType {Attack, Skill, Power, Status, Curse};
enum class CardId {Strike, Defend, Bash};

struct CardVariant {
    int cost;
    std::vector<Effect> effects;
};

struct CardDef {
    CardId id;
    std::string name;
    CardType type;
    CardVariant base;
    CardVariant upgraded;
};

struct CardInstance {
    CardId id;
    bool upgraded=false;
};

const CardDef& get_card_def(CardId id);
const CardVariant& get_variant(const CardInstance& card);