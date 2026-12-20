#pragma once
#include <string>
#include "game/model/effect.hpp"

enum class EffectOwner {Card, Enemy, Potion};

Amount parse_amount(const std::string& text);
Effect parse_effect(const std::string& text, EffectOwner owner);