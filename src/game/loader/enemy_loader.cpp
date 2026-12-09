//
// Created by gotta-franco on 12/9/26.
//
#include "game/loader/enemy_loader.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>
#include "game/loader/effect_list.hpp"
#include "game/loader/row_reader.hpp"

namespace {
    [[noreturn]] void fail(const std::string& message) {
        throw std::invalid_argument(message);
    }

    const std::vector<std::string> COLUMNS={
        "id", "name", "type", "act", "base", "ascension", "mode", "hp", "behavior", "intents", "passive_name", "passives", "recruits", "rewards", "dice", "notes"
    };

    std::string trim(const std::string& text) {
        const std::size_t begin=text.find_first_not_of(" \t");
        if (begin==std::string::npos) {
            return "";
        }
        return text.substr(begin, text.find_last_not_of(" \t")-begin+1);
    }

    bool all_digits(const std::string& text) {
        return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    }

    bool is_word(const std::string& text, bool allow_underscore, bool lower_only) {
        if (text.empty()) return false;
        for (char c : text) {
            const bool lower = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (allow_underscore && c == '_');
            const bool upper = (c >= 'A' && c <= 'Z');
            if (!(lower || (!lower_only && upper))) return false;
        }
        return true;
    }

    std::vector<std::string> split(const std::string& text, char delimiter) {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (true) {
            const std::size_t pos = text.find(delimiter, start);
            if (pos == std::string::npos) {
                parts.push_back(text.substr(start));
                return parts;
            }
            parts.push_back(text.substr(start, pos - start));
            start = pos + 1;
        }
    }

    int to_int(const std::string& text) {
        if (!all_digits(text) || text.size() > 6) {
            fail("\"" + text + "\" is not a whole number");
        }
        return std::stoi(text);
    }

    std::string id_of(const std::string& text) {
        if (!is_word(text, true, true)) {
            fail("bad id \"" + text + "\" (use lowercase letters, digits and '_')");
        }
        return text;
    }

    struct References {
        std::vector<std::pair<std::string, std::string>> summons;
        std::vector<std::pair<std::string, std::string>> enemy_ids;
        std::vector<std::pair<std::string, std::string>> set_modes;
        std::vector<std::string> abilities;
        bool has_recruit=false;
    };

    EnemyType parse_type(const std::string& text) {
        if (text=="enemy") return EnemyType::Enemy;
        if (text=="elite") return EnemyType::Elite;
        if (text=="boss") return EnemyType::Boss;
        if (text=="recruiter") return EnemyType::Recruiter;
        fail("unknown enemy type \""+text+"\" (enemy, elite, boss, recruiter)");
    }

    int parse_act(const std::string& text) {
        if (text.empty()) {
            return -1;
        }
        if (text=="start") {
            return 0;
        }
        const int act=to_int(text);
        if (act<1) {
            fail("bad act \""+text+"\" (start, 1, 2, ... or empty");
        }
        return act;
    }

    std::vector<int> parse_hp(const std::string& text) {
        std::vector<int> hp;
        for (const std::string& part : split(text, '|')) {
            const int value=to_int(trim(part));
            if (value<1) {
                fail("HP must be at least 1");
            }
            hp.push_back(value);
        }
        if (hp.size()!=1 && hp.size()!=4) {
            fail("HP must be one number or four (1-4 players), got " + std::to_string(hp.size()));
        }
        return hp;
    }

    Behavior parse_behavior(const std::string& text) {
        if (text=="single") return Behavior::Single;
        if (text=="roll") return Behavior::Roll;
        if (text=="roll_shuffle") return Behavior::RollShuffle;
        if (text=="roll_pick") return Behavior::RollPick;
        if (text=="cycle") return Behavior::Cycle;
        fail("unknown behavior \""+text+"\" (single, roll, roll_shuffle, roll_pick, cycle)");
    }

    std::vector<Reward> parse_rewards(const std::string& text) {
        std::vector<Reward> rewards;
        if (text.empty()) {
            return rewards;
        }
        static const std::pair<const char*, RewardKind> KINDS[]={
            {"Coin", RewardKind::Coin},
            {"Potion", RewardKind::Potion},
            {"Relic", RewardKind::Relic},
            {"BossRelic", RewardKind::BossRelic},
            {"CardChoice", RewardKind::CardChoice},
            {"RareCardChoice", RewardKind::RareCardChoice},
        };
        for (const std::string& part : split(text, '|')) {
            const std::size_t colon=part.find(':');
            const std::string name=trim(part.substr(0, colon));
            bool found=false;
            Reward reward;
            for (const auto& [kind_name, kind] : KINDS) {
                if (name==kind_name) {
                    reward.kind=kind;
                    found=true;
                }
            }
            if (!found) {
                fail("unknown reward \""+name+"\"");
            }
            if (colon==std::string::npos) {
                fail("reward \""+name+"\" needs an amount ("+name+":1)");
            }
            reward.amount=to_int(trim(part.substr(colon+1)));
            if (reward.amount<1) {
                fail("reward amounts start at 1");
            }
            rewards.push_back(reward);
        }
        return rewards;
    }

    std::vector<int> parse_dice(const std::string& text) {
        std::vector<int> dice;
        if (text.empty()) {
            return dice;
        }
        for (const std::string& part : split(text, '|')) {
            const int face=to_int(trim(part));
            if (face<1 || face>6) {
                fail("a die face is 1-6, got "+std::to_string(face));
            }
            if (std::find(dice.begin(), dice.end(), face)!=dice.end()) {
                fail("repeated die face "+std::to_string(face));
            }
            dice.push_back(face);
        }
        return dice;
    }

    Intent to_intent(const EffectList& list) {
        Intent intent;
        for (const Effect& effect : list) {
            if (effect.kind==EffectKind::Area) {
                intent.area=true;
            }
            else if (effect.kind==EffectKind::ActLast) {
                intent.act_last=true;
            }
            else {
                intent.effects.push_back(effect);
            }
        }
        return intent;
    }

    std::vector<Intent> to_intents(const std::vector<EffectList>& lists) {
        std::vector<Intent> intents;
        for (const EffectList& list : lists) {
            intents.push_back(to_intent(list));
        }
        return intents;
    }

    std::vector<CycleStep> parse_cycle(const std::string& text, const std::set<std::string>& modes) {
        std::vector<CycleStep> steps;
        for (const std::string& raw : split(text, '|')) {
            std::string body=trim(raw);
            CycleStep step;
            const std::size_t arrow=body.rfind('>');
            if (arrow!=std::string::npos) {
                const std::string tail=trim(body.substr(arrow+1));
                if (all_digits(tail)) {
                    step.jump_step=to_int(tail);
                    body=trim(body.substr(0, arrow));
                }
                else if (modes.count(tail)!=0) {
                    step.jump_mode=tail;
                    body=trim(body.substr(0, arrow));
                }
            }
            if (body.empty()) {
                fail("empty step in \""+text+"\"");
            }
            step.intent=to_intent(parse_effect_list(body, EffectOwner::Enemy, '/'));
            const std::vector<EffectList> check=parse_intents(body, EffectOwner::Enemy);
            (void)check;
            steps.push_back(std::move(step));
        }
        for (std::size_t i=0; i<steps.size(); ++i) {
            if (steps[i].jump_step>static_cast<int>(steps.size())) {
                fail("step "+std::to_string(i+1)+" jumps to step "+std::to_string(steps[i].jump_step)+" but there are only "+std::to_string(steps.size()));
            }
            if (steps[i].jump_step==0 && steps[i].jump_mode.empty()) {
                continue;
            }
            if (steps[i].jump_step<0) {
                fail("bad jump");
            }
        }
        return steps;
    }

    std::vector<EffectList> parse_passives(const std::string& text) {
        std::vector<EffectList> passives;
        if (text.empty()) {
            return passives;
        }
        for (const std::string& raw : split(text, '|')) {
            const std::string part=trim(raw);
            const std::size_t arrow=part.find('>');
            if (arrow==std::string::npos) {
                fail("a passive is Event>Effect, got \""+part+"\"");
            }
            const std::string event=trim(part.substr(0, arrow));
            EffectList list;
            for (const std::string& effect : split(part.substr(arrow+1), '/')) {
                if (trim(effect).empty()) {
                    fail("empty effect in passive \""+part+"\"");
                }
                list.push_back(parse_effect(event+">"+trim(effect), EffectOwner::Enemy));
            }
            passives.push_back(std::move(list));
        }
        return passives;
    }

    void collect(const EffectList& list, const std::string& column, References& refs) {
        for (const Effect& effect : list) {
            switch (effect.kind) {
                case EffectKind::Summon: refs.summons.push_back({effect.text, column}); break;
                case EffectKind::SetMode: refs.set_modes.push_back({effect.text, column}); break;
                case EffectKind::GainAbility: refs.abilities.push_back(effect.text); break;
                case EffectKind::Recruit: refs.has_recruit=true; break;
                default: break;
            }
            if (effect.target==Target::EnemyId) {
                refs.enemy_ids.push_back({effect.target_id, column});
            }
        }
    }

} //namespace

std::vector<EnemyData> load_enemies(const CsvTable& table) {
    check_header(table, COLUMNS);
    std::map<std::string, std::set<std::string>> modes_of;
    for (const CsvRow& csv_row : table.rows) {
        const RowReader row(table, csv_row);
        if (!row.cell("mode").empty() && !row.cell("id").empty()) {
            modes_of[row.cell("id")].insert(row.cell("mode"));
        }
    }
    std::vector<EnemyData> enemies;
    std::map<std::string, std::size_t> index_of;
    std::map<std::string, References> refs_of;
    std::map<std::string, std::vector<std::string>> mode_rows_seen;
    for (const CsvRow& csv_row : table.rows) {
        const RowReader row(table, csv_row);
        const std::string id=row.in_column("id", id_of);
        const bool continuation=!enemies.empty() && enemies.back().id==id;
        if (!continuation && index_of.count(id)!=0) {
            row.fail("id", "rows of the same enemy must be next to each other (\""+id+"\" first appears on line "+std::to_string(enemies[index_of[id]].line)+")");
        }
        const std::string mode_name=row.cell("mode");
        if (!mode_name.empty() && !is_word(mode_name, false, false)) {
            row.fail("mode", "bad mode name \""+mode_name+"\"");
        }
        EnemyData* enemy=nullptr;
        if (continuation) {
            enemy=&enemies.back();
            if (mode_name.empty()) {
                row.fail("mode", "a second row of \""+id+"\" needs a mode");
            }
            for (const EnemyMode& m : enemy->modes) {
                if (m.name==mode_name) {
                    row.fail("mode", "duplicate mode \""+mode_name+"\" for \""+id+"\"");
                }
            }
            for (const char* column : {"name", "type", "act", "base", "ascension", "hp", "behavior", "rewards", "dice", "recruits", "notes"}) {
                if (!row.cell(column).empty()) {
                    row.fail(column, "only the first row of an enemy has this (leave it empty in mode rows)");
                }
            }
        }
        else {
            EnemyData data;
            data.id=id;
            data.line=row.line();
            data.name=row.required("name");
            data.type=row.in_column("type", parse_type);
            data.act=row.in_column("act", parse_act);
            if (data.type==EnemyType::Recruiter && data.act!=-1) {
                row.fail("act", "a recruiter has no act");
            }
            if (data.type!=EnemyType::Recruiter && data.act==-1) {
                row.fail("act", "must not be empty (start, 1, 2, ...");
            }
            data.ascension=row.in_column("ascension", to_int);
            data.base=row.cell("base");
            if (data.ascension==0 && !data.base.empty()) {
                row.fail("base", "a base row (ascension 0) has no base");
            }
            if (data.ascension>0) {
                if (data.base.empty()) {
                    row.fail("base", "an ascension row needs the id of its base enemy");
                }
                const std::string suffix="_asc"+std::to_string(data.ascension);
                if (id.size()<=suffix.size() || id.compare(id.size()-suffix.size(), suffix.size(), suffix)!=0 || id.substr(0, id.size()-suffix.size())!=data.base) {
                    row.fail("id", "the id of an ascension row is <base>"+suffix+" (expected \""+data.base+suffix+"\"");
                }
            }
            data.hp=row.in_column("hp", parse_hp);
            data.behavior=row.in_column("behavior", parse_behavior);
            data.recruits_area=false;
            const std::string& recruits=row.cell("recruits");
            if (!recruits.empty()) {
                std::string list=recruits;
                if (list.compare(0, 5, "Area/")==0) {
                    data.recruits_area=true;
                    list=list.substr(5);
                }
                for (const std::string& r : split(list, '|')) {
                    data.recruits.push_back(row.in_column("recruits", [&](const std::string&) {return id_of(trim(r));}));
                }
            }
            data.rewards=row.in_column("rewards", parse_rewards);
            data.dice=row.in_column("dice", parse_dice);
            data.notes=row.cell("notes");
            if (data.type==EnemyType::Boss && data.ascension==0 && data.dice.empty()) {
                row.fail("dice", "a boss needs its die faces");
            }
            if (data.type!=EnemyType::Boss && !data.dice.empty()) {
                row.fail("dice", "only bosses have dice");
            }
            enemies.push_back(std::move(data));
            enemy=&enemies.back();
            index_of[id]=enemies.size()-1;
        }
        EnemyMode mode;
        mode.name=mode_name;
        mode.line=row.line();
        const Behavior behavior=enemy->behavior;
        const std::string& intents=row.cell("intents");
        if (intents.empty()) {
            row.fail("intents", "must not be empty");
        }
        if (!mode_name.empty() && behavior!=Behavior::Cycle) {
            row.fail("mode", "only a cycle enemy can have modes");
        }
        const std::set<std::string>& known_modes=modes_of[id];
        if (behavior==Behavior::Cycle) {
            mode.steps=row.in_column("intents", [&](const std::string& t) {
                return parse_cycle(t, known_modes);
            });
        }
        else if (behavior==Behavior::RollPick){
            for (const std::string& layout : split(intents, '#')) {
                const auto parsed=row.in_column("intents", [&](const std::string&) {
                    return parse_intents(layout, EffectOwner::Enemy);
                });
                if (parsed.size()!=3) {
                    row.fail("intents", "every roll_pick layout needs 3 intents, got "+std::to_string(parsed.size()));
                }
                mode.layouts.push_back(to_intents(parsed));
            }
            if (mode.layouts.size()<2) {
                row.fail("intents", "roll_pick needs at least two layouts separated by '#'");
            }
        }
        else {
            const auto parsed=row.in_column("intents", [&](const std::string& t){ return parse_intents(t, EffectOwner::Enemy); });
            if (behavior==Behavior::Single && parsed.size()!=1) {
                row.fail("intents", "single needs exactly 1 intent, got "+std::to_string(parsed.size()));
            }
            if (behavior==Behavior::Roll && (parsed.size()<2 || parsed.size()>3)) {
                row.fail("intents", "roll needs 2 or 3 intents, got "+std::to_string(parsed.size()));
            }
            if (behavior==Behavior::RollShuffle && parsed.size()!=3) {
                row.fail("intents", "roll_shuffle needs 3 intents, got "+std::to_string(parsed.size()));
            }
            mode.layouts.push_back(to_intents(parsed));
        }
        mode.passive_name=row.cell("passive_name");
        mode.passives=row.in_column("passives", parse_passives);
        if (!mode.passive_name.empty() && !is_word(mode.passive_name.substr(0, 1), false, false) && mode.passive_name.empty()) {
            row.fail("passive_name", "bad_name");
        }
        if (mode.passives.empty()!=mode.passive_name.empty()) {
            row.fail(mode.passives.empty() ? "passives" : "passive_name", "passive_name and passives go together");
        }

        References& refs=refs_of[id];
        for (const CycleStep& step : mode.steps) {
            collect(step.intent.effects, "intents", refs);
            if (!step.jump_mode.empty() && known_modes.count(step.jump_mode)==0) {
                row.fail("intents", "unknown mode \""+step.jump_mode+"\"");
            }
        }
        for (const auto& layout : mode.layouts) {
            for (const Intent& intent : layout) {
                collect(intent.effects, "intents", refs);
            }
        }
        for (const EffectList& passive : mode.passives) {
            collect(passive, "passives", refs);
        }
        enemy->modes.push_back(std::move(mode));
    }
    for (const EnemyData& enemy : enemies) {
        if (enemy.modes.size()>1 && enemy.modes[0].name.empty()) {
            throw DataError(table.source, enemy.line, "mode", "\""+enemy.id+"\" has several rows: its first row needs a mode too");
        }
    }

    std::set<std::string> used;
    auto line_of=[&](const std::string& id) {return enemies[index_of.at(id)].line;};
    auto in_file=[&](const std::string& id) {return index_of.count(id)!=0;};
    auto error=[&](const std::string& id, const std::string& column, const std::string& message) {
        throw DataError(table.source, line_of(id), column, message);
    };
    for (const EnemyData& enemy : enemies) {
        const References& refs=refs_of[enemy.id];
        for (const std::string& r : enemy.recruits) {
            if (!in_file(r)) {
                error(enemy.id, "recruits", "unknown enemy \""+r+"\"");
            }
            used.insert(r);
        }
        for (const auto& [target, column] : refs.summons) {
            if (!in_file(target)) {
                error(enemy.id, column, "Summon of unknown enemy \""+target+"\"");
            }
            used.insert(target);
        }
        for (const auto& [target, column] : refs.enemy_ids) {
            if (!in_file(target)) {
                error(enemy.id, column, "Enemy= refers to unknown enemy \""+target+"\"");
            }
        }
        for (const auto& [mode, column] : refs.set_modes) {
            if (modes_of[enemy.id].count(mode)==0) {
                error(enemy.id, column, "SetMode of unknown mode \""+mode+"\"");
            }
        }
        for (const std::string& ability : refs.abilities) {
            bool named=false;
            for (const EnemyMode& m : enemy.modes) {
                named=named || m.passive_name==ability;
            }
            if (!named) {
                error(enemy.id, "intents", "GainAbility: "+ability+ " but no passive is called \""+ability+"\"");
            }
        }
        if (refs.has_recruit && enemy.recruits.empty()) {
            error(enemy.id, "recruits", "\"Recruit\" is used but the recruits column is empty");
        }
        if (enemy.ascension>0) {
            if (!in_file(enemy.base) || enemies[index_of.at(enemy.base)].ascension!=0) {
                error(enemy.id, "base", "unknown base enemy \""+enemy.base+"\"");
            }
            const EnemyData& base=enemies[index_of.at(enemy.base)];
            if (base.type!=enemy.type||base.act!=enemy.act) {
                error(enemy.id, "type", "an ascension row has the type and act of its base");
            }
            if (!enemy.dice.empty() && enemy.dice!=base.dice) {
                error(enemy.id, "dice", "an ascension row has the dice of its base (or none)");
            }
        }
    }
    for (const EnemyData& enemy : enemies) {
        if (enemy.type==EnemyType::Recruiter && used.count(enemy.id)==0) {
            error(enemy.id, "type", "recruiter \""+enemy.id+"\" is never recruited or summoned");
        }
    }

    std::map<int, std::vector<int>> faces;
    std::map<int, int> any_line;
    for (const EnemyData& enemy : enemies) {
        if (enemy.type!=EnemyType::Boss || enemy.ascension!=0) {
            continue;
        }
        for (int face : enemy.dice) {
            std::vector<int>& taken=faces[enemy.act];
            if (std::find(taken.begin(), taken.end(), face)!=taken.end()) {
                error(enemy.id, "dice", "die face "+std::to_string(face)+" is already used by another boss of the act");
            }
            taken.push_back(face);
        }
        any_line[enemy.act]=enemy.line;
    }
    for (const auto& [act, taken] : faces) {
        if (taken.size()!=6) {
            throw DataError(table.source, any_line[act], "dice", "the bosses of act "+std::to_string(act)+" cover "+ std::to_string(taken.size())+" of the 6 die faces");
        }
    }
    return enemies;
}

std::vector<EnemyData> read_enemies(const std::string& path) {
    return load_enemies(read_csv(path));
}

void check_enemy_cards(const std::vector<EnemyData>& enemies, const std::vector<CardData>& cards, const std::string& enemies_source) {
    std::set<std::string> ids;
    for (const CardData& card : cards) {
        ids.insert(card.id);
    }
    auto check=[&](const EnemyData& enemy, const EffectList& list, const char* column) {
        for (const Effect& effect : list) {
            if ((effect.kind==EffectKind::AddToDrawTop || effect.kind==EffectKind::AddToDiscardTop) && ids.count(effect.text)==0) {
                throw DataError(enemies_source, enemy.line, column, "unknown card \""+effect.text+"\" (not in cards.csv)");
            }
        }
    };
    for (const EnemyData& enemy : enemies) {
        for (const EnemyMode& mode : enemy.modes) {
            for (const auto& layout : mode.layouts) {
                for (const Intent& intent : layout) {
                    check(enemy, intent.effects, "intents");
                }
            }
            for (const CycleStep& step : mode.steps) {
                check(enemy, step.intent.effects, "intents");
            }
            for (const EffectList& passive : mode.passives) {
                check(enemy, passive, "passives");
            }
        }
    }
}