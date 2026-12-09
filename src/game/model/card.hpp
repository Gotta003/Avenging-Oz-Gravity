#pragma once
#include <string>
#include <vector>
#include "game/model/card_data.hpp"
#include "game/model/card_type.hpp"
#include "game/model/effect.hpp"

enum class CardId {Strike, Defend, Bash};

struct CardVariant {
    int cost=0;
    std::vector<Effect> effects;
    CardCost::Kind cost_kind=CardCost::Kind::Fixed;
    AfterPlay after_play=AfterPlay::Discard;
    std::vector<EffectList> alternatives;
};

struct CardDef {
    CardId id;
    std::string name;
    CardType type;
    CardVariant base;
    CardVariant upgraded;
    std::string key={};
    Rarity rarity=Rarity::None;
    Keywords keywords={};
    PlayCondition play_condition=PlayCondition::None;
};

struct CardInstance {
    CardId id;
    bool upgraded=false;
};

const CardDef& get_card_def(CardId id);
const CardVariant& get_variant(const CardInstance& card);