//
// Created by gotta-franco on 12/25/26.
//
#include "game/loader/relic_loader.hpp"

#include <map>
#include <stdexcept>

#include "game/loader/effect_parser.hpp"
#include "game/loader/row_reader.hpp"

namespace {

    [[noreturn]] void fail(const std::string& message) {
        throw std::invalid_argument(message);
    }

    std::vector<std::string> split(const std::string& text, const std::string& separator) {
        std::vector<std::string> parts;
        std::size_t from = 0;
        while (true) {
            const std::size_t at = text.find(separator, from);
            if (at == std::string::npos) {
                parts.push_back(text.substr(from));
                return parts;
            }
            parts.push_back(text.substr(from, at - from));
            from = at + separator.size();
        }
    }

    std::string id_of(const std::string& text) {
        if (text.empty()) fail("empty id");
        for (char c : text) {
            const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
            if (!ok) fail("bad id \"" + text + "\" (use lowercase letters, digits and '_')");
        }
        return text;
    }

    int parse_price(const std::string& text) {
        if (text.empty() || text == "-") return -1;   // not for sale
        if (text.size() > 3) fail("bad price \"" + text + "\"");
        for (char c : text) {
            if (c < '0' || c > '9') fail("bad price \"" + text + "\" (a number of coins, or empty)");
        }
        return std::stoi(text);
    }

    RelicRarity parse_rarity(const std::string& text) {
        static const std::map<std::string, RelicRarity> names = {
                {"starter", RelicRarity::Starter}, {"common", RelicRarity::Common}, {"uncommon", RelicRarity::Uncommon},
                {"rare", RelicRarity::Rare},       {"boss", RelicRarity::Boss},     {"shop", RelicRarity::Shop}};
        const auto found = names.find(text);
        if (found == names.end()) fail("unknown type \"" + text + "\" (starter, common, uncommon, rare, boss, shop)");
        return found->second;
    }

    Effect parse_relic_effect(const std::string& text) {
        return parse_effect(text, EffectOwner::Potion);   // a relic follows the rules of a card / potion
    }

// One token before the last '>' of a term: an event, a frequency or a condition.
    void apply_token(const std::string& token, RelicTrigger& trigger, bool& has_event) {
        static const std::map<std::string, RelicEvent> events = {
                {"Always", RelicEvent::Always},           {"StartCombat", RelicEvent::StartCombat},
                {"EndCombat", RelicEvent::EndCombat},     {"StartOfTurn", RelicEvent::StartOfTurn},
                {"EndOfTurn", RelicEvent::EndOfTurn},     {"OnObtain", RelicEvent::OnObtain},
                {"OnRest", RelicEvent::OnRest},           {"OnEnterEvent", RelicEvent::OnEnterEvent},
                {"OnPathChoice", RelicEvent::OnPathChoice}, {"OnPowerPlay", RelicEvent::OnPowerPlay},
                {"OnAttackPlay", RelicEvent::OnAttackPlay}, {"OnCurseDraw", RelicEvent::OnCurseDraw},
                {"OnHPLoss", RelicEvent::OnHPLoss},       {"OnPileShuffle", RelicEvent::OnPileShuffle},
                {"OnAttackAdded", RelicEvent::OnAttackAdded}, {"OnSkillAdded", RelicEvent::OnSkillAdded}};
        auto set_event = [&](RelicEvent event) {
            if (has_event) fail("two events in one trigger (\"" + token + "\")");
            trigger.event = event;
            has_event = true;
        };
        const auto event = events.find(token);
        if (event != events.end()) {
            set_event(event->second);
        } else if (token.compare(0, 4, "Dice") == 0 && token.size() > 4) {
            for (std::size_t i = 4; i < token.size(); ++i) {
                if (token[i] < '1' || token[i] > '6') fail("bad die face in \"" + token + "\" (Dice1 .. Dice6, digits together: Dice12)");
                trigger.dice_mask |= 1u << (token[i] - '0');
            }
            set_event(RelicEvent::Dice);
        } else if (token == "OncePerCombat" || token == "TwicePerCombat" || token == "OncePerRoom") {
            trigger.scope = token == "OncePerRoom" ? RelicScope::Room : RelicScope::Combat;
            trigger.uses = token == "TwicePerCombat" ? 2 : 1;
        } else if (token == "NoBlock") {
            trigger.no_block = true;
        } else if (token == "Strike") {
            trigger.strike = true;
        } else if (token == "Cost0") {
            trigger.cost_zero = true;
        } else if (token.compare(0, 3, "HP<") == 0 && token.size() > 3) {
            for (std::size_t i = 3; i < token.size(); ++i) {
                if (token[i] < '0' || token[i] > '9') fail("bad condition \"" + token + "\" (HP<4)");
            }
            trigger.hp_below = std::stoi(token.substr(3));
        } else {
            fail("unknown token \"" + token + "\" (events, OncePerCombat / TwicePerCombat / OncePerRoom, NoBlock, HP<N, Strike, Cost0, DiceN)");
        }
    }

    std::vector<RelicTrigger> parse_relic_effects(const std::string& text) {
        if (text.empty()) fail("a relic needs an effect");
        std::vector<RelicTrigger> triggers;
        const std::vector<std::string> segments = split(text, "||");   // "A||B": the owner chooses one
        for (const std::string& term : split(segments[0], "|")) {
            if (term.empty()) fail("empty effect between '|'");
            std::vector<std::string> tokens = split(term, ">");
            const std::string effect_text = tokens.back();
            tokens.pop_back();
            if (tokens.empty()) {   // same group as the term before (without one: an activated relic)
                if (triggers.empty()) triggers.push_back(RelicTrigger{.choices = {EffectList{}}});
                triggers.back().choices[0].push_back(parse_relic_effect(effect_text));
                continue;
            }
            const bool deferred_name = tokens[0] == "EndOfTurn" || tokens[0] == "AfterAttack";
            if (tokens.size() == 1 && deferred_name && !triggers.empty() && triggers.back().event != RelicEvent::EndOfTurn) {
                triggers.back().choices[0].push_back(parse_relic_effect(tokens[0] + ">" + effect_text));   // a one-shot for later
                continue;
            }
            if (tokens[0] == "AfterAttack") fail("AfterAttack> only after another trigger (Akabeko, Vajra)");
            RelicTrigger trigger;
            bool has_event = false;
            for (const std::string& token : tokens) apply_token(token, trigger, has_event);
            trigger.choices.push_back(EffectList{parse_relic_effect(effect_text)});
            triggers.push_back(std::move(trigger));
        }
        for (std::size_t i = 1; i < segments.size(); ++i) {
            RelicTrigger& last = triggers.back();
            EffectList alternative;
            for (const std::string& effect_text : split(segments[i], "|")) alternative.push_back(parse_relic_effect(effect_text));
            last.choices.push_back(std::move(alternative));
        }
        return triggers;
    }

    const std::vector<std::string> COLUMNS = {"id", "name", "type", "price", "effects", "notes"};

}  // namespace

std::vector<RelicData> load_relics(const CsvTable& table) {
    check_header(table, COLUMNS);
    std::vector<RelicData> relics;
    std::map<std::string, int> first_line;
    for (const CsvRow& csv_row : table.rows) {
        const RowReader row(table, csv_row);
        RelicData relic;
        relic.line = row.line();
        relic.id = row.in_column("id", id_of);
        const auto seen = first_line.find(relic.id);
        if (seen != first_line.end()) {
            row.fail("id", "duplicate id \"" + relic.id + "\" (first on line " + std::to_string(seen->second) + ")");
        }
        first_line[relic.id] = row.line();
        relic.name = row.required("name");
        relic.rarity = row.in_column("type", parse_rarity);
        relic.price = row.in_column("price", parse_price);
        relic.triggers = row.in_column("effects", parse_relic_effects);
        relic.notes = row.cell("notes");
        relics.push_back(std::move(relic));
    }
    return relics;
}

std::vector<RelicData> read_relics(const std::string& path) {
    return load_relics(read_csv(path));
}