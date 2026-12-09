#pragma once
#include <string>
#include <vector>
#include "game/loader/effect_parser.hpp"
#include "game/model/effect.hpp"

EffectList parse_effect_list(const std::string& text, EffectOwner owner, char separator='|');
std::vector<EffectList> parse_variants(const std::string& text, EffectOwner owner);
std::vector<EffectList> parse_intents(const std::string& text, EffectOwner owner);