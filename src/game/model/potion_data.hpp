#pragma once
#include <string>
#include "game/model/effect.hpp"

enum class PotionCondition {None, NoMove};
struct PotionData {
    std::string id;
    std::string name;
    int price=0;
    PotionCondition condition=PotionCondition::None;
    EffectList effects;
    int line=0;
};