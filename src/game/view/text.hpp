#pragma once
#include "game/model/card.hpp"
#include <string>
#include <vector>

const char* text_of(CardType type);
const char* text_of(EffectKind kind);
const char* text_of(Target target);

std::string describe_effect(const Effect& effect);
std::string describe_effects(const std::vector<Effect>& effects);