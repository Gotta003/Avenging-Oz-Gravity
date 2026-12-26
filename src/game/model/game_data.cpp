//
// Created by gotta-franco on 12/9/26.
//
#include "game/model/game_data.hpp"
#include <cassert>
#include <stdexcept>

namespace {
    GameData installed_data;
    std::vector<CardDef> installed_defs;
    bool is_installed=false;

    CardVariant make_variant(const CardForm& form) {
        CardVariant variant;
        variant.cost=form.cost.kind==CardCost::Kind::Fixed ? form.cost.amount : 0;
        variant.cost_kind=form.cost.kind;
        variant.after_play=form.after_play;
        variant.alternatives=form.alternatives;
        if (!form.alternatives.empty()) {
            variant.effects=form.alternatives.front();
        }
        return variant;
    }
}//namespace

void check_starter_cards(const std::vector<CardData>& cards) {
    static const char* const STARTERS[3]={"strike", "defend", "bash"};
    for (std::size_t i=0; i<3; ++i) {
        if (i>=cards.size()||cards[i].id!=STARTERS[i]) {
            throw std::invalid_argument("card "+std::to_string(i+1)+" of the cards file must be \""+STARTERS[i]+"\" (the first three cards are the starting cards)");
        }
    }
}

void install_game_data(GameData data) {
    check_starter_cards(data.cards);
    std::vector<CardDef> defs;
    for (std::size_t i=0; i<data.cards.size(); ++i) {
        const CardData& card=data.cards[i];
        CardDef def{static_cast<CardId>(i), card.name, card.type, make_variant(card.base), make_variant(card.upgraded)};
        def.key=card.id;
        def.rarity=card.rarity;
        def.keywords=card.keywords;
        def.play_condition=card.play_condition;
        def.owner=card.owner;
        def.lock=card.lock;
        defs.push_back(std::move(def));
    }
    installed_data=std::move(data);
    installed_defs=std::move(defs);
    is_installed=true;
}
const GameData& game_data() {
    assert(is_installed && "install_game_data() must run before the data is used");
    return installed_data;
}

const std::vector<CardDef>& installed_card_defs() {
    assert(is_installed && "install_game_data() must run before the data is used");
    return installed_defs;
}

CardId card_id(const std::string& key) {
    for (const CardDef& def : installed_card_defs()) {
        if (def.key==key) {
            return def.id;
        }
    }
    throw std::out_of_range("unknown card \""+key+"\"");
}

const EnemyData& enemy_data(const std::string& id) {
    for (const EnemyData& enemy : game_data().enemies) {
        if (enemy.id==id) {
            return enemy;
        }
    }
    throw std::out_of_range("unknown enemy \""+id+"\"");
}

const std::vector<EnemyData>& installed_enemy_defs() {
    return installed_data.enemies;
}

std::size_t potion_index(const std::string &id) {
    for (std::size_t i=0; i<installed_data.potions.size();  ++i) {
        if (installed_data.potions[i].id==id) {
            return i;
        }
    }
    throw std::out_of_range("unknown potion \""+id+"\"");
}

const std::vector<PotionData> &installed_potions() {
    return installed_data.potions;
}

const std::vector<RelicData>& installed_relics() {
    return installed_data.relics;
}

std::size_t relic_index(const std::string& id) {
    for(std::size_t i=0; i<installed_data.relics.size(); ++i) {
        if(installed_data.relics[i].id==id) {
            return i;
        }
    }
    throw std::out_of_range("unknown relic \""+id+"\"");
}