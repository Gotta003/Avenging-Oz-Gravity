//
// Created by gotta-franco on 11/30/26.
//
#include "game/model/card.hpp"
#include <cassert>
#include <cstddef>
#include "game/model/game_data.hpp"

const CardDef& get_card_def(CardId id) {
    const std::vector<CardDef>& defs=installed_card_defs();
    const auto index=static_cast<std::size_t>(id);
    assert(index<defs.size());
    assert(defs[index].id==id);
    return defs[index];
}

const CardVariant& get_variant(const CardInstance& card) {
    const CardDef& def=get_card_def(card.id);
    if (card.upgraded) {
        return def.upgraded;
    }
    return def.base;
}

const std::vector<Effect>& card_effects(const CardInstance& card) {
    const CardVariant& variant= get_variant(card);
    return card.alt<variant.alternatives.size() ? variant.alternatives[card.alt] : variant.effects;
}