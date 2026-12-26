#pragma once
#include <string>
#include <vector>
#include "game/model/effect.hpp"

enum class RelicRarity{Starter, Common, Uncommon, Rare, Boss, Shop};
enum class RelicEvent{None, Always, StartCombat, EndCombat, StartOfTurn, EndOfTurn,OnObtain, OnRest, OnEnterEvent, OnPathChoice, OnPowerPlay, OnAttackPlay, OnCurseDraw, OnHPLoss, OnPileShuffle, OnAttackAdded, OnSkillAdded, Dice};
enum class RelicScope {Unlimited, Combat, Room};

struct RelicTrigger {
    RelicEvent event=RelicEvent::None;
    unsigned dice_mask=0;
    RelicScope scope=RelicScope::Unlimited;
    int uses=0;
    bool no_block=false;
    int hp_below=0;
    bool strike=false;
    bool cost_zero=false;
    std::vector<EffectList> choices;
};

struct RelicData {
    std::string id;
    std::string name;
    RelicRarity rarity=RelicRarity::Common;
    int price=-1;
    std::vector<RelicTrigger> triggers;
    std::string notes;
    int line=0;
};