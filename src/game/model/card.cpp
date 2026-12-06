//
// Created by gotta-franco on 11/30/26.
//
#include "game/model/card.hpp"
#include <vector>
#include <cassert>

static const std::vector<CardDef> CARD_TABLE={
    /*STRIKE*/
    CardDef{CardId::Strike, "Strike", CardType::Attack,
        CardVariant{1, {
            {EffectKind::Hits, 1, Target::SingleEnemy}
        }},
        CardVariant{1, {
            {EffectKind::Hits, 2, Target::SingleEnemy}
        }}
    },
    /*DEFEND*/
    CardDef{CardId::Defend, "Defend", CardType::Skill,
        CardVariant{1, {
            {EffectKind::GainBlock, 1, Target::Self}
        }},
        CardVariant{1, {
            {EffectKind::GainBlock, 2, Target::AnyPlayer}
        }}
    },
    /*BASH*/
    CardDef{CardId::Bash, "Bash", CardType::Attack,
        CardVariant{2, {
            {EffectKind::Hits, 2, Target::SingleEnemy},
            {EffectKind::ApplyVulnerable, 1, Target::SingleEnemy}
        }},
        CardVariant{2, {
            {EffectKind::Hits, 4, Target::SingleEnemy},
            {EffectKind::ApplyVulnerable, 1, Target::SingleEnemy}
        }}
    },
};

const CardDef& get_card_def(CardId id) {
    const auto index=static_cast<std::size_t>(id);
    assert(index<CARD_TABLE.size());
    assert(CARD_TABLE[index].id==id);
    return CARD_TABLE[index];
}

const CardVariant& get_variant(const CardInstance& card) {
    const CardDef& def=get_card_def(card.id);
    if (card.upgraded) {
        return def.upgraded;
    }
    return def.base;
}