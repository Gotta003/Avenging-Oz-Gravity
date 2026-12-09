//
// Created by gotta-franco on 12/8/26.
//
#include "game/loader/effect_list.hpp"
#include <stdexcept>

namespace {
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

    std::string trim(const std::string& text) {
        const std::size_t begin=text.find_first_not_of(" \t");
        if (begin==std::string::npos) {
            return "";
        }
        const std::size_t end=text.find_last_not_of(" \t");
        return text.substr(begin, end-begin+1);
    }
}

EffectList parse_effect_list(const std::string& text, EffectOwner owner, char separator) {
    EffectList list;
    if (trim(text).empty()) {
        return list;
    }
    for (const std::string& entry : split(text, separator)) {
        const std::string trimmed=trim(entry);
        if (trimmed.empty()) {
            throw std::invalid_argument(std::string("empty effect in \"")+text+"\" (stray '"+separator+"')");
        }
        list.push_back(parse_effect(trimmed, owner));
    }
    return list;
}

std::vector<EffectList> parse_variants(const std::string& text, EffectOwner owner) {
    std::vector<EffectList> variants;
    if (trim(text).empty()) {
        return variants;
    }
    for (const std::string& part : split(text, '#')) {
        if (trim(part).empty()) {
            throw std::invalid_argument("empty alternative in \""+text+"\" (stray '#')");
        }
        variants.push_back(parse_effect_list(part, owner, '|'));
    }
    return variants;
}

std::vector<EffectList> parse_intents(const std::string& text, EffectOwner owner) {
    std::vector<EffectList> intents;
    if (trim(text).empty()) {
        return intents;
    }
    for (const std::string& part : split(text, '|')) {
        if (trim(part).empty()) {
            throw std::invalid_argument("empty intent in \""+text+"\" (stray '|')");
        }
        EffectList list=parse_effect_list(part, owner, '/');
        int areas=0;
        int act_lasts=0;
        for (std::size_t i=0; i<list.size(); ++i) {
            if (list[i].kind==EffectKind::Area) {
                ++areas;
                if (i!=0) {
                    throw std::invalid_argument("\"Area\" must be the first effect of an intent (in \""+trim(part)+"\"");
                }
            }
            if (list[i].kind==EffectKind::ActLast) {
                ++act_lasts;
            }
        }
        if (areas>1 || act_lasts>1) {
            throw std::invalid_argument("\"Area\" and \"ActLast\" may appear once per intent (in \""+trim(part)+"\")");
        }
        intents.push_back(std::move(list));
    }
    return intents;
}