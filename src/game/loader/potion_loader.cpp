//
// Created by Matteo Gottardelli on 20/12/26.
//
#include "game/loader/potion_loader.hpp"
#include <map>
#include <stdexcept>
#include "game/loader/effect_list.hpp"
#include "game/loader/row_reader.hpp"

namespace {
    [[noreturn]] void fail(const std::string& message) {
        throw std::invalid_argument(message);
    }

    const std::vector<std::string> COLUMNS = {"id", "name", "price", "play_condition", "effects"};

    std::string id_of(const std::string& text) {
        if (text.empty()) fail("empty id");
        for (char c : text) {
            const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
            if (!ok) fail("bad id \"" + text + "\" (use lowercase letters, digits and '_')");
        }
        return text;
    }

    int parse_price(const std::string& text) {
        if (text.empty() || text.size() > 3) fail("bad price \"" + text + "\" (a number of coins)");
        for (char c : text) {
            if (c < '0' || c > '9') fail("bad price \"" + text + "\" (a number of coins)");
        }
        return std::stoi(text);
    }

    PotionCondition parse_condition(const std::string& text) {
        if (text.empty()) return PotionCondition::None;
        if (text == "NoMove" || text == "no_move") return PotionCondition::NoMove;
        fail("unknown play condition \"" + text + "\" (NoMove)");
    }

    EffectList parse_potion_effects(const std::string& text) {
        const std::vector<EffectList> variants = parse_variants(text, EffectOwner::Potion);
        if (variants.empty()) fail("a potion needs at least one effect");
        if (variants.size() > 1) fail("a potion has no alternatives ('#')");
        return variants.front();
    }
} //namespace

std::vector<PotionData> load_potions(const CsvTable &table) {
    check_header(table, COLUMNS);
    std::vector<PotionData> potions;
    std::map<std::string, int> first_line;
    for (const CsvRow& csv_row : table.rows) {
        const RowReader row(table, csv_row);
        PotionData potion;
        potion.line=row.line();
        potion.id=row.in_column("id", id_of);
        const auto seen=first_line.find(potion.id);
        if (seen!=first_line.end()) {
            row.fail("id", "duplicate id \"" + potion.id + "\" (first on line " + std::to_string(seen->second) + ")");
        }
        first_line[potion.id]=row.line();
        potion.name=row.required("name");
        potion.price=row.in_column("price", parse_price);
        potion.condition=row.in_column("play_condition", parse_condition);
        potion.effects=row.in_column("effects", parse_potion_effects);
        potions.push_back(std::move(potion));
    }
    return potions;
}

std::vector<PotionData> read_potions(const std::string &path) {
    return load_potions(read_csv(path));
}