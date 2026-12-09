#pragma once
#include <string>
#include <vector>
#include "game/model/card_type.hpp"
#include "game/model/effect.hpp"

enum class Rarity {None, Starter, Common, Uncommon, Rare, Status};

enum class PlayCondition {None, AllAttackHand};

enum class AfterPlay {Discard, Exhaust, DrawTop};

struct Keywords {
    bool unplayable=false;
    bool ethereal=false;
    bool vanish=false;
    bool operator==(const Keywords&) const=default;
};

struct CardCost {
    enum class Kind {Fixed, X, None};
    Kind kind=Kind::Fixed;
    int amount=0;
    bool operator==(const CardCost&) const=default;
};

struct CardForm {
    CardCost cost;
    std::vector<EffectList> alternatives;
    AfterPlay after_play=AfterPlay::Discard;
};

struct CardData {
    std::string id;
    std::string name;
    CardType type=CardType::Attack;
    Rarity rarity=Rarity::None;
    PlayCondition play_condition=PlayCondition::None;
    Keywords keywords;
    CardForm base;
    CardForm upgraded;
    std::string owner;
    int lock=0;
    int line=0;
};