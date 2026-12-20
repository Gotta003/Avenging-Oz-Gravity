//
// Created by gotta-franco on 12/19/26.
//
#include "game/rules/amounts.hpp"
#include <algorithm>
#include "game/model/card.hpp"

namespace {
    int quantity(Source source, const AmountContext& c) {
        switch (source) {
            case Source::None: return 1;
            case Source::X: return c.x;
            case Source::Block: return c.source ? c.source->block : 0;
            case Source::Strength: return c.source ? c.source->strength : 0;
            case Source::AttackInHand: {
                int n=0;
                if(c.player) {
                    for(const CardInstance& card : c.player->deck.hand()) {
                        if(get_card_def(card.id).type==CardType::Attack) {
                            ++n;
                        }
                    }
                }
                return n;
            }
            case Source::StrikeInHand: {
                int n=0;
                if(c.player) {
                    for(const CardInstance& card : c.player->deck.hand()) {
                        if(get_card_def(card.id).name.find("Strike")!=std::string::npos) {
                            ++n;
                        }
                    }
                }
                return n;
            }
            case Source::ExhaustPile: return c.player ? static_cast<int>(c.player->deck.exhaust_pile().size()) : 0;
            case Source::Exhausted: return c.exhausted;
            case Source::Player: return c.players;
            case Source::ForEachHit: return c.hits;
        }
        return 0;
    }
} //namespace

int evaluate(const Amount& amount, const AmountContext& context) {
    int sum=0;
    for(const AmountTerm& term : amount.terms) {
        sum+=term.source==Source::None ? term.factor : term.factor*quantity(term.source, context);
    }
    return std::max(sum, 0);
}

bool uses_strength(const Amount& amount) {
    for(const AmountTerm& term : amount.terms) {
        if(term.source==Source::Strength) {
            return true;
        }
    }
    return false;
}