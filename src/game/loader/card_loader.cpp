//
// Created by gotta-franco on 12/9/26.
//
#include "game/loader/card_loader.hpp"
#include <map>
#include <set>
#include <stdexcept>
#include "game/loader/effect_list.hpp"
#include "game/loader/row_reader.hpp"

namespace {
    [[noreturn]] void fail(const std::string& message) {
        throw std::invalid_argument(message);
    }

    const std::vector<std::string> COLUMNS={"id", "name", "type", "rarity", "cost", "play_condition", "effects", "after_play", "keywords", "upgraded_cost", "upgraded_effects", "upgraded_after_play", "notes", "owner", "locks"};

    bool is_id(const std::string& text) {
        if (text.empty()) {
            return false;
        }
        for (char c : text) {
            const bool ok=(c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';
            if (!ok) {
                return false;
            }
        }
        return true;
    }

    std::string id_of(const std::string& text) {
        if (!is_id(text)) {
            fail("bad id \""+text+"\" (use lowercase letters, digits and '_'");
        }
        return text;
    }

    CardType parse_type(const std::string& text) {
        if (text=="Attack") return CardType::Attack;
        if (text=="Skill") return CardType::Skill;
        if (text=="Power") return CardType::Power;
        if (text=="Status") return CardType::Status;
        if (text=="Curse") return CardType::Curse;
        fail("unknown card type \""+text+"\" (Attack, Skill, Power, Status, Curse)");
    }

    Rarity parse_rarity(const std::string& text) {
        if (text.empty()) return Rarity::None;
        if (text == "starter") return Rarity::Starter;
        if (text == "common") return Rarity::Common;
        if (text == "uncommon") return Rarity::Uncommon;
        if (text == "rare") return Rarity::Rare;
        if (text == "status") return Rarity::Status;
        fail("unknown rarity \"" + text + "\" (starter, common, uncommon, rare, status)");
    }

    PlayCondition parse_play_condition(const std::string& text) {
        if (text.empty()) {
            return PlayCondition::None;
        }
        if (text=="all_attack_hand") {
            return PlayCondition::AllAttackHand;
        }
        fail("unknown play condition \""+text+"\" (all_attack_hand)");
    }

    Keywords parse_keywords(const std::string& text) {
        Keywords keywords;
        if (text.empty()) {
            return keywords;
        }
        std::size_t start=0;
        while (true) {
            const std::size_t pos=text.find('|', start);
            const std::string word=text.substr(start, pos==std::string::npos ? pos : pos-start);
            bool* flag=nullptr;
            if (word=="Unplayable") {
                flag=&keywords.unplayable;
            }
            else if (word=="Ethereal") {
                flag=&keywords.ethereal;
            }
            else if (word=="Vanish") {
                flag=&keywords.vanish;
            }
            else {
                fail("unknown keyword \""+word+"\" (Unplayable, Ethereal, Vanish)");
            }
            if (*flag) {
                fail("repeated keyword \""+word+"\"");
            }
            *flag=true;
            if (pos==std::string::npos) {
                break;
            }
            start=pos+1;
        }
        return keywords;
    }

    int parse_lock(const std::string& text) {
        if (text.empty()) {
            return 0;
        }
        if (text=="1" || text=="2" || text=="3") {
            return std::stoi(text);
        }
        fail("bad lock \""+text+"\" (1, 2, 3 or empty)");
    }

    CardCost parse_cost(const std::string& text) {
        CardCost cost;
        if (text=="X") {
            cost.kind=CardCost::Kind::X;
            return cost;
        }
        if (text.empty() || text.size()>3) {
            fail("bad cost \""+text+"\" (a number from 0 or X)");
        }
        for (char c : text) {
            if (c<'0'||c>'9') {
                fail("bad cost \""+text+"\" (a number from 0 or X)");
            }
        }
        cost.amount=std::stoi(text);
        return cost;
    }

    bool uses_source_x(const Amount& amount) {
        for (const AmountTerm& term : amount.terms) {
            if (term.source==Source::X) {
                return true;
            }
        }
        return false;
    }

    AfterPlay parse_after_play(const std::string& text) {
        if (text=="discard") return AfterPlay::Discard;
        if (text=="exhaust") return AfterPlay::Exhaust;
        if (text=="draw_top") return AfterPlay::DrawTop;
        fail("unknown after_play \""+text+"\" (discard, exhaust, draw_top)");
    }

    void check_form(const CardForm& form, const RowReader& row, const std::string& effects_column) {
        for (const EffectList& list : form.alternatives) {
            for (const Effect& effect : list) {
                if (effect.kind==EffectKind::Cost && form.cost.kind!=CardCost::Kind::Fixed) {
                    row.fail(effects_column, "\"Cost\" needs a card with a fixed cost");
                }
                if ((uses_source_x(effect.amount) || uses_source_x(effect.repeat)) && form.cost.kind!=CardCost::Kind::X) {
                    row.fail(effects_column, "the amount X needs a card with cost X");
                }
            }
        }
    }
} //namespace

std::vector<CardData> load_cards(const CsvTable& table) {
    check_header(table, COLUMNS);
    std::vector<CardData> cards;
    std::map<std::string, int> first_line;
    for (const CsvRow& csv_row : table.rows) {
        const RowReader row(table, csv_row);
        CardData card;
        card.line=row.line();
        card.id=row.in_column("id", id_of);
        const auto seen=first_line.find(card.id);
        if (seen!=first_line.end()) {
            row.fail("id", "duplicate id \""+card.id+"\" (first on line "+std::to_string(seen->second)+")");
        }
        first_line[card.id]=row.line();

        card.name=row.required("name");
        card.type=row.in_column("type", parse_type);
        card.rarity=row.in_column("rarity", parse_rarity);
        card.play_condition=row.in_column("play_condition", parse_play_condition);
        card.keywords=row.in_column("keywords", parse_keywords);
        card.owner=row.in_column("owner", id_of);
        card.lock=row.in_column("locks", parse_lock);

        const std::string& cost_text=row.cell("cost");
        if (card.keywords.unplayable) {
            if (!cost_text.empty()) {
                row.fail("cost", "an Unplayable card has no cost");
            }
            card.base.cost.kind=CardCost::Kind::None;
        }
        else {
            if (cost_text.empty()) {
                row.fail("cost", "must not be empty (only Unplayable cards have no cost)");
            }
            card.base.cost=row.in_column("cost", parse_cost);
        }

        card.base.alternatives=row.in_column("effects", [](const std::string& t) {
            return parse_variants(t, EffectOwner::Card);
        });

        const std::string& after_text=row.cell("after_play");
        card.base.after_play=after_text.empty() ? AfterPlay::Discard : row.in_column("after_play", parse_after_play);
        if (card.type==CardType::Power && !after_text.empty()) {
            row.fail("after_play", "a Power has no after_play");
        }
        card.upgraded=card.base;
        const std::string& up_cost=row.cell("upgraded_cost");
        if (!up_cost.empty()) {
            if (card.keywords.unplayable) {
                row.fail("upgraded_cost", "an Unplayable card has no cost");
            }
            card.upgraded.cost=row.in_column("upgraded_cost", parse_cost);
        }
        const std::string& up_effects=row.cell("upgraded_effects");
        if (!up_effects.empty()) {
            card.upgraded.alternatives=row.in_column("upgraded_effects", [](const std::string& t) {
                return parse_variants(t, EffectOwner::Card);
            });
        }
        const std::string& up_after=row.cell("upgraded_after_play");
        if (!up_after.empty()) {
            if (card.type==CardType::Power) {
                row.fail("upgraded_after_play", "a Power has no after_play");
            }
            card.upgraded.after_play=row.in_column("upgraded_after_play", parse_after_play);
        }
        check_form(card.base, row, "effects");
        check_form(card.upgraded, row, up_effects.empty() ? "effects" : "upgraded_effects");
        cards.push_back(std::move(card));
    }
    for (const CardData& card : cards) {
        for (int side=0; side<2; ++side) {
            const CardForm& form=(side==0) ? card.base : card.upgraded;
            for (const EffectList& list : form.alternatives) {
                for (const Effect& effect : list) {
                    if ((effect.kind==EffectKind::AddToDrawTop || effect.kind==EffectKind::AddToDiscardTop) && first_line.count(effect.text)==0) {
                        throw DataError(table.source, card.line, side==0 ? "effects" : "upgraded_effects", "unknown card \""+effect.text+"\" in \""+(effect.kind==EffectKind::AddToDrawTop ? "AddToDrawTop" : "AddToDiscardTop")+"\"");
                    }
                }
            }
        }
    }
    return cards;
}

std::vector<CardData> read_cards(const std::string& path) {
    return load_cards(read_csv(path));
}