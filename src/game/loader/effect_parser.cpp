//
// Created by gotta-franco on 12/6/26.
//
#include "game/loader/effect_parser.hpp"
#include <stdexcept>
#include <initializer_list>

namespace {
    [[noreturn]] void fail(const std::string& message) {
        throw std::invalid_argument(message);
    }

    struct SourceName {
        const char*name;
        Source source;
    };

    constexpr SourceName SOURCES[] = {
        {"X", Source::X},
        {"Block", Source::Block},
        {"Strength", Source::Strength},
        {"AttackInHand", Source::AttackInHand},
        {"StrikeInHand", Source::StrikeInHand},
        {"ExhaustPile", Source::ExhaustPile},
        {"Exhausted", Source::Exhausted},
        {"ForEachHit", Source::ForEachHit},
        {"Player", Source::Player},
    };

    struct TargetName {
        const char* name;
        Target target;
    };

    constexpr TargetName TARGETS[] = {
        {"Self", Target::Self},
        {"AnyPlayer", Target::AnyPlayer},
        {"SingleEnemy", Target::SingleEnemy},
        {"AllEnemies", Target::AllEnemies},
        {"AllPlayers", Target::AllPlayers},
        {"TargetedPlayer", Target::TargetedPlayer},
        {"AnyRow", Target::AnyRow},
        {"Attackers", Target::Attackers},
    };

    struct PrefixName {
        const char* name;
        Prefix prefix;
    };

    constexpr PrefixName PREFIXES[] = {
        {"OnExhaust", Prefix::OnExhaust},
        {"StartOfTurn", Prefix::StartOfTurn},
        {"EndOfTurn", Prefix::EndOfTurn},
        {"OnStatusDraw", Prefix::OnStatusDraw},
        {"OnCurseDraw", Prefix::OnCurseDraw},
        {"OnBlockGain", Prefix::OnBlockGain},
        {"OnFirstAttackHpLoss", Prefix::OnFirstAttackHpLoss},
        {"IfLostHP", Prefix::IfLostHP},
        {"IfKill", Prefix::IfKill},
        {"AfterAttack", Prefix::AfterAttack},
        {"OnDeath", Prefix::OnDeath},
        {"OnLeave", Prefix::OnLeave},
        {"OnSkillPlay", Prefix::OnSkillPlay},
        {"OnAttackPlay", Prefix::OnAttackPlay},
        {"OnAttackHpLoss", Prefix::OnAttackHpLoss},
        {"NoBlockAtStartTurn", Prefix::NoBlockAtStartTurn},
    };

    enum class Shape {Amount, None, ExhaustHand, CardAndAmount, Modify, Id, Name, Words, OptAmountName};

    struct KindInfo {
        const char* name;
        EffectKind kind;
        Shape shape;
        Target card_target;
        Target enemy_target;
        const char* implied_text;
        bool enemy_only=false;
    };

    constexpr Target SELF=Target::Self;
    constexpr Target FOE=Target::SingleEnemy;
    constexpr Target VICTIM=Target::TargetedPlayer;
    constexpr Target EVERYONE=Target::AllPlayers;

    constexpr KindInfo KINDS[] = {
            {"Hits",                 EffectKind::Hits,                 Shape::Amount,        FOE,  VICTIM, ""},
            {"Damage",               EffectKind::Damage,               Shape::Amount,        FOE,  VICTIM, ""},
            {"LoseHP",               EffectKind::LoseHP,               Shape::Amount,        SELF, SELF,   ""},
            {"GainBlock",            EffectKind::GainBlock,            Shape::Amount,        SELF, SELF,   ""},
            {"GainStrength",         EffectKind::GainStrength,         Shape::Amount,        SELF, SELF,   ""},
            {"LoseStrength",         EffectKind::LoseStrength,         Shape::Amount,        SELF, SELF,   ""},
            {"GainEnergy",           EffectKind::GainEnergy,           Shape::Amount,        SELF, SELF,   ""},
            {"DoubleBlock",          EffectKind::DoubleBlock,          Shape::None,          SELF, SELF,   ""},
            {"DoubleStrength",       EffectKind::DoubleStrength,       Shape::None,          SELF, SELF,   ""},
            {"ApplyVulnerable",      EffectKind::ApplyVulnerable,      Shape::Amount,        FOE,  VICTIM, ""},
            {"ApplyWeak",            EffectKind::ApplyWeak,            Shape::Amount,        FOE,  VICTIM, ""},
            {"Draw",                 EffectKind::Draw,                 Shape::Amount,        SELF, SELF,   ""},
            {"BlockDraw",            EffectKind::BlockDraw,            Shape::None,          SELF, SELF,   ""},
            {"RetainBlock",          EffectKind::RetainBlock,          Shape::None,          SELF, SELF,   ""},
            {"MaxBlock",             EffectKind::MaxBlock,             Shape::Amount,        SELF, SELF,   ""},
            {"Daze",                 EffectKind::AddToDrawTop,         Shape::Amount,        SELF, VICTIM, "daze"},
            {"AddToDrawTop",         EffectKind::AddToDrawTop,         Shape::CardAndAmount, SELF, VICTIM, ""},
            {"Exhaust",              EffectKind::Exhaust,              Shape::Amount,        SELF, SELF,   ""},
            {"ExhaustHand",          EffectKind::ExhaustHand,          Shape::ExhaustHand,   SELF, SELF,   ""},
            {"PickFromExhaust",      EffectKind::PickFromExhaust,      Shape::None,          SELF, SELF,   ""},
            {"PickFromDiscardToTop", EffectKind::PickFromDiscardToTop, Shape::None,          SELF, SELF,   ""},
            {"FromHandToTop",        EffectKind::FromHandToTop,        Shape::Amount,        SELF, SELF,   ""},
            {"DrawPlayNoCost",       EffectKind::DrawPlayNoCost,       Shape::None,          SELF, SELF,   ""},
            {"AttackReplay",         EffectKind::AttackReplay,         Shape::None,          SELF, SELF,   ""},
            {"Modify",               EffectKind::Modify,               Shape::Modify,        SELF, SELF,   ""},
            {"Cost",                 EffectKind::Cost,                 Shape::Amount,        SELF, SELF,   ""},
            // potions
            {"RemoveWeak",           EffectKind::RemoveWeak,           Shape::None,          SELF, SELF,   ""},
            {"RemoveVulnerable",     EffectKind::RemoveVulnerable,     Shape::None,          SELF, SELF,   ""},
            {"GainHP",               EffectKind::GainHP,               Shape::Amount,        SELF, SELF,   ""},
            {"SkillReplay",          EffectKind::SkillReplay,          Shape::None,          SELF, SELF,   ""},
            {"Potion",               EffectKind::GainPotion,           Shape::Amount,        SELF, SELF,   ""},
            {"SetHP",                EffectKind::SetHP,                Shape::Amount,        SELF, SELF,   ""},
            {"ChangeDie",            EffectKind::ChangeDie,            Shape::None,          SELF, SELF,   ""},
            {"MaxHPLoss",            EffectKind::MaxHPLoss,            Shape::Amount,        SELF, SELF,   ""},
            {"PickDiscardtoHand",    EffectKind::PickDiscardToHand,    Shape::Name,          SELF, SELF,   ""},
            // relics
            {"Scry", EffectKind::Scry, Shape::Amount, SELF, SELF, ""},
            {"RetainEnergy", EffectKind::RetainEnergy, Shape::None, SELF, SELF, ""},
            {"RetainAnyCard", EffectKind::RetainAnyCard, Shape::None, SELF, SELF, ""},
            {"CapHP", EffectKind::CapHP, Shape::Amount, SELF, SELF, ""},
            {"AddAttackDamage", EffectKind::AddAttackDamage, Shape::Amount, SELF, SELF, ""},
            {"GainCoin", EffectKind::GainCoin, Shape::Amount, SELF, SELF, ""},
            {"RerollDie", EffectKind::RerollDie, Shape::None, SELF, SELF, ""},
            {"AddValueToDie", EffectKind::AddValueToDie, Shape::Amount, SELF, SELF, ""},
            {"SubValueToDie", EffectKind::SubValueToDie, Shape::Amount, SELF, SELF, ""},
            {"TriggerDieRelic", EffectKind::TriggerDieRelic, Shape::OptAmountName, SELF, SELF, ""},
            {"NoCurses", EffectKind::NoCurses, Shape::None, SELF, SELF, ""},
            {"NoGoldObtain", EffectKind::NoGoldObtain, Shape::None, SELF, SELF, ""},
            {"NoPotions", EffectKind::NoPotions, Shape::None, SELF, SELF, ""},
            {"NoRest", EffectKind::NoRest, Shape::None, SELF, SELF, ""},
            {"NoSmith", EffectKind::NoSmith, Shape::None, SELF, SELF, ""},
            {"NoPathRestriction", EffectKind::NoPathRestriction, Shape::None, SELF, SELF, ""},
            {"Upgrade", EffectKind::Upgrade, Shape::OptAmountName, SELF, SELF, ""},
            {"RemoveCard", EffectKind::RemoveCard, Shape::Amount, SELF, SELF, ""},
            {"Transform", EffectKind::Transform, Shape::Amount, SELF, SELF, ""},
            {"CardReward", EffectKind::CardReward, Shape::None, SELF, SELF, ""},
            {"RareCardReward", EffectKind::RareCardReward, Shape::Amount, SELF, SELF, ""},
            {"ObtainRelic", EffectKind::ObtainRelic, Shape::Amount, SELF, SELF, ""},
            {"GainCurse", EffectKind::GainCurse, Shape::Amount, SELF, SELF, ""},
            {"DiscardRelic", EffectKind::DiscardRelic, Shape::None, SELF, SELF, ""},
            {"AddUse", EffectKind::AddUse, Shape::Amount, SELF, SELF, ""},
            {"BuyRandomPotion", EffectKind::BuyRandomPotion, Shape::None, SELF, SELF, ""},
            {"BuyRandomRelic", EffectKind::BuyRandomRelic, Shape::None, SELF, SELF, ""},
            {"ExhaustUpTo",          EffectKind::ExhaustUpTo,          Shape::Amount,        SELF, SELF,   ""},   // written "Exhaust<3"
            // enemy-only
            {"AddToDiscardTop",      EffectKind::AddToDiscardTop,      Shape::CardAndAmount, SELF, VICTIM, "", true},
            {"Summon",               EffectKind::Summon,               Shape::Id,            SELF, SELF,   "", true},
            {"Recruit",              EffectKind::Recruit,              Shape::None,          SELF, SELF,   "", true},
            {"GainAbility",          EffectKind::GainAbility,          Shape::Name,          SELF, SELF,   "", true},
            {"LoseCoin",             EffectKind::LoseCoin,             Shape::Amount,        SELF, EVERYONE, "", true},
            {"Leave",                EffectKind::Leave,                Shape::None,          SELF, SELF,   "", true},
            {"EndCombat",            EffectKind::EndCombat,            Shape::None,          SELF, SELF,   "", true},
            {"EndTurn",              EffectKind::EndTurn,              Shape::None,          SELF, SELF,   "", true},
            {"SetMode",              EffectKind::SetMode,              Shape::Name,          SELF, SELF,   "", true},
            {"Text",                 EffectKind::Text,                 Shape::Words,         SELF, SELF,   "", true},
            {"Area",                 EffectKind::Area,                 Shape::None,          SELF, SELF,   "", true},
            {"ActLast",              EffectKind::ActLast,              Shape::None,          SELF, SELF,   "", true},
    };

    std::vector<std::string> split(const std::string& text, char delimiter) {
        std::vector<std::string> parts;
        std::size_t start=0;
        while (true) {
            const std::size_t pos=text.find(delimiter, start);
            if (pos==std::string::npos) {
                parts.push_back(text.substr(start));
                return parts;
            }
            parts.push_back(text.substr(start, pos-start));
            start=pos+1;
        }
    }

    bool find_source(const std::string& name, Source& out) {
        for (const SourceName& s : SOURCES) {
            if (name==s.name) {
                out=s.source;
                return true;
            }
        }
        return false;
    }

    bool find_target(const std::string& name, Target& out) {
        for (const TargetName& t : TARGETS) {
            if (name==t.name) {
                out=t.target;
                return true;
            }
        }
        return false;
    }

    bool all_digits(const std::string& text) {
        if (text.empty()) {
            return false;
        }
        for (char c : text) {
            if (c<'0' || c>'9') {
                return false;
            }
        }
        return true;
    }

    int to_int(const std::string& digits, const std::string& whole) {
        if (digits.size()>6) {
            fail("number too large in \""+whole+"\"");
        }
        return std::stoi(digits);
    }

    AmountTerm parse_term(const std::string& term, const std::string& whole) {
        if (term.empty()) {
            fail("bad amount \""+whole+"\": empty term");
        }
        Source source=Source::None;
        if (find_source(term, source)) {
            return AmountTerm{1, source};
        }
        if (all_digits(term)) {
            return AmountTerm{to_int(term, whole), Source::None};
        }
        const std::size_t x=term.find('x');
        if (x!=std::string::npos && all_digits(term.substr(0, x))) {
            const std::string name=term.substr(x+1);
            if (find_source(name, source)) {
                return AmountTerm{to_int(term.substr(0, x), whole), source};
            }
            fail("unknown source \""+name+"\" in amount \""+whole+"\"");
        }
        fail("bad amount \""+whole+"\": cannot read \""+term+"\"");
    }

    void parse_prefix(const std::string& name, Effect& effect) {
        for (const PrefixName& p : PREFIXES) {
            if (name==p.name) {
                effect.prefix=p.prefix;
                return;
            }
        }
        if (name.size()>4 && name.compare(0, 4, "Dice")==0) {
            for (std::size_t i=4; i<name.size(); ++i) {
                const int face=name[i]-'0';
                if (face<1 || face>6) {
                    fail("bad dice face in \""+name+"\" (faces are 1-6)");
                }
                for (int seen : effect.dice) {
                    if (seen==face) {
                        fail("repeated dice face in \""+name+"\"");
                    }
                }
                effect.dice.push_back(face);
            }
            effect.prefix=Prefix::Dice;
            return;
        }
        fail("unknown prefix \""+name+"\"");
    }

    std::size_t max_args(Shape shape) {
        switch (shape) {
            case Shape::Amount: return 1;
            case Shape::None: return 0;
            case Shape::ExhaustHand: return 1;
            case Shape::CardAndAmount: return 2;
            case Shape::Modify: return 3;
            case Shape::Id: return 1;
            case Shape::Name: return 1;
            case Shape::Words: return 1000;
            case Shape::OptAmountName: return 2;
        }
        return 0;
    }

    bool is_one_of(const std::string& text, std::initializer_list<const char*> options) {
        for (const char* option : options) {
            if (text==option) {
                return true;
            }
        }
        return false;
    }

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

    bool is_name(const std::string& text) {
        if (text.empty()) {
            return false;
        }
        for (char c : text) {
            const bool ok=(c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9');
            if (!ok) {
                return false;
            }
        }
        return true;
    }

    bool in(Target target, std::initializer_list<Target> allowed) {
        for (Target t : allowed) {
            if (t==target) {
                return true;
            }
        }
        return false;
    }

    const char* target_name(Target target) {
        for (const TargetName& t : TARGETS) {
            if (t.target==target) {
                return t.name;
            }
        }
        return "?";
    }

    bool target_allowed(EffectKind kind, Target target, EffectOwner owner) {
        const bool card=(owner!=EffectOwner::Enemy);
        switch (kind) {
            case EffectKind::Damage:
                return card ? in(target, {Target::SingleEnemy, Target::AnyRow, Target::AllEnemies, Target::Attackers, Target::Self}) : in(target, {Target::TargetedPlayer, Target::AllPlayers});
            case EffectKind::Hits:
            case EffectKind::ApplyVulnerable:
            case EffectKind::ApplyWeak:
                return card ? in(target, {Target::SingleEnemy, Target::AnyRow, Target::AllEnemies, Target::Attackers})
                            : in(target, {Target::TargetedPlayer, Target::AllPlayers});
            case EffectKind::GainBlock:
            case EffectKind::GainStrength:
            case EffectKind::GainHP:
                return card ? in(target, {Target::Self, Target::AnyPlayer, Target::AllPlayers})
                            : in(target, {Target::Self, Target::EnemyId});
            case EffectKind::AddToDrawTop:
            case EffectKind::AddToDiscardTop:
                return card ? in(target, {Target::Self})
                            : in(target, {Target::TargetedPlayer, Target::AllPlayers});
            case EffectKind::LoseCoin:
                return in(target, {Target::AllPlayers});
            default:
                return target == Target::Self;
        }
    }

} //namespace

Amount parse_amount(const std::string& text) {
    if (text.empty()) {
        fail("empty amount");
    }
    Amount amount;
    amount.terms.clear();
    for (const std::string& term : split(text, '+')) {
        amount.terms.push_back(parse_term(term, text));
    }
    return amount;
}

Effect parse_effect(const std::string& text, EffectOwner owner) {
    if (text.empty()) {
        fail("empty effect");
    }
    Effect effect{};
    std::string rest=text;
    //1) Optional prefix "...>"
    const std::size_t arrow=rest.find('>');
    if (arrow!=std::string::npos) {
        parse_prefix(rest.substr(0, arrow), effect);
        if (owner!=EffectOwner::Enemy) {
            if (owner==EffectOwner::Potion && effect.prefix==Prefix::OnDeath) {
                //Potion may react to death of owner
            }
            else {
                switch (effect.prefix) {
                    case Prefix::OnDeath:
                    case Prefix::OnLeave:
                    case Prefix::OnSkillPlay:
                    case Prefix::OnAttackPlay:
                    case Prefix::OnAttackHpLoss:
                    case Prefix::NoBlockAtStartTurn:
                        fail("\""+rest.substr(0, arrow)+"\" is only valid for enemies");
                    default:
                        break;
                }
            }
        }
        rest=rest.substr(arrow+1);
        if (rest.empty()) {
            fail("nothing after '>' in \""+text+"\"");
        }
    }
    //2) Kind name, with an optional repeat in front
    std::vector<std::string> parts=split(rest, ':');
    if (parts[0].compare(0, 8, "Exhaust<")==0 && parts[0].size()>8) {
        parts.insert(parts.begin()+1, parts[0].substr(parts[0][8]=='=' ? 9 : 8));
        parts[0]="ExhaustUpTo";
    }
    const std::string head=parts[0];
    const KindInfo* info=nullptr;
    std::string repeat_text;
    for (const KindInfo& kind : KINDS) {
        const std::string name=kind.name;
        if (head==name) {
            info=&kind;
            break;
        }
        if (head.size()>name.size()+1 && head.compare(head.size()-name.size(), name.size(), name)==0 && head[head.size()-name.size()-1]=='x') {
            info=&kind;
            repeat_text=head.substr(0, head.size()-name.size()-1);
            break;
        }
    }
    if (info==nullptr) {
        fail("unknown effect kind \""+ head + "\"");
    }
    if (info->enemy_only && owner!=EffectOwner::Enemy) {
        fail("\""+std::string(info->name)+"\" is only valid for enemies");
    }
    effect.kind=info->kind;
    effect.text=info->implied_text;
    if (!repeat_text.empty()) {
        effect.repeat=parse_amount(repeat_text);
    }
    //3) Arguments
    std::vector<std::string> args(parts.begin()+1, parts.end());
    bool target_given=false;
    Target target=(owner!=EffectOwner::Enemy) ? info->card_target : info->enemy_target;
    if (info->shape==Shape::Words) {
        std::string words;
        for (std::size_t i=0; i<args.size(); ++i) {
            words+=(i ? ":" : "")+args[i];
        }
        if (words.empty()) {
            fail("\"Text\" needs some words");
        }
        effect.text=words;
        args.clear();
    }
    else if (!args.empty() && args.back().compare(0, 6, "Enemy=")==0) {
        const std::string id=args.back().substr(6);
        if (!is_id(id)) {
            fail("bad enemy id \""+id+"\" in \""+text+"\"");
        }
        if (owner!=EffectOwner::Enemy) {
            fail("\"Enemy=id\" is only valid for enemies (in \""+text+"\"");
        }
        target=Target::EnemyId;
        effect.target_id=id;
        target_given=true;
        args.pop_back();
    }
    else if (!args.empty() && find_target(args.back(), target)) {
        target_given=true;
        args.pop_back();
    }
    const std::size_t limit=max_args(info->shape);
    if (args.size()>limit) {
        if (info->shape==Shape::None) {
            fail("\""+std::string(info->name)+"\" takes no argument");
        }
        if (!target_given && args.size()==limit+1) {
            fail("unknown target \""+args.back()+"\" in \""+text+"\"");
        }
        fail("too many arguments in \""+text+"\"");
    }
    switch (info->shape) {
        case Shape::Amount:
            if (args.empty()) {
                fail("\""+std::string(info->name)+"\" needs an amount");
            }
            effect.amount=parse_amount(args[0]);
            break;
        case Shape::None:
            break;
        case Shape::ExhaustHand:
            if (args.size()==1) {
                if (args[0]!="NonAttack") {
                    fail("bad ExhaustHand filter \""+args[0]+"\" (only NonAttack is known)");
                }
                effect.text=args[0];
            }
            break;
        case Shape::CardAndAmount: {
            if (args.size()!=2) {
                fail("\""+std::string(info->name)+"\" needs card:amount");
            }
            for (char c : args[0]) {
                const bool ok=(c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';
                if (!ok) {
                    fail("bad card id \""+args[0]+"\"");
                }
            }
            if (args[0].empty()) {
                fail("empty card id in \""+text+"\"");
            }
            effect.text=args[0];
            effect.amount=parse_amount(args[1]);
            break;
        }
        case Shape::Id: {
            if (args.empty()) {
                fail("\""+std::string(info->name)+"\" needs an id");
            }
            if (!is_id(args[0])) {
                fail("bad id \""+args[0]+"\" in \""+text+"\"");
            }
            effect.text=args[0];
            break;
        }
        case Shape::Name: {
            if (args.empty()) {
                fail("\""+std::string(info->name)+"\" needs a name");
            }
            if (!is_name(args[0])) {
                fail("bad name \""+args[0]+"\" in \""+text+"\"");
            }
            effect.text=args[0];
            break;
        }
        case Shape::Words:
            break;
        case Shape::OptAmountName:
            if(!args.empty()) {
                effect.amount= parse_amount(args[0]);
            }
            else {
                effect.amount=0;
            }
            if(args.size()==2) {
                if(!is_name(args[1])) {
                    fail("bad name \""+args[1]+"\" in \""+text+"\"");
                }
                effect.text=args[1];
            }
            break;
        case Shape::Modify: {
            if (args.size()!=3) {
                fail("\"Modify\" needs Type:field:value");
            }
            if (!is_one_of(args[0], {"Attack", "Skill", "Power", "Status", "Curse"})) {
                fail("bad card type \""+args[0]+"\" in \""+text+"\"");
            }
            if (args[1]=="cost") {
                if (!all_digits(args[2])) {
                    fail("bad cost value \""+args[2]+"\" in \""+text+"\"");
                }
            }
            else if (args[1]=="after_play") {
                if (!is_one_of(args[2], {"discard", "exhaust", "draw_top"})) {
                    fail("bad after_play value \""+args[2]+"\" in \""+text+"\"");
                }
            }
            else {
                fail("bad Modify field \""+args[1]+"\" (cost or after_play");
            }
            effect.text=args[0]+":"+args[1]+":"+args[2];
            break;
        }
    }
    //4) Rules that need the whole effect
    if (target==Target::TargetedPlayer && owner!=EffectOwner::Enemy) {
        fail("TargetedPlayer is only valid for enemies (in \""+text+"\"");
    }
    if (effect.kind==EffectKind::Cost && effect.prefix!=Prefix::IfLostHP) {
        fail("\"Cost\" is only valid after IfLostHP> (in \""+text+"\"");
    }
    if (!target_allowed(effect.kind, target, owner)) {
        fail(std::string("target \"")+(target==Target::EnemyId ? "Enemy="+effect.target_id : std::string(target_name(target)))+"\" is not allowed for \""+info->name+"\" in \""+text+"\"");
    }
    effect.target=target;
    return effect;
}