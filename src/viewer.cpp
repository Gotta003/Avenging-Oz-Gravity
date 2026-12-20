// viewer.cpp: a minimal graphical view of a combat, to check the rules by eye.
//
//   viewer [seed] [enemy_id ...]     e.g.  viewer 42 cultist_start
//
// It only draws the state of game_core and calls play_card / end_player_turn / enemy_turn:
// it has no rules of its own. Keys: R restart with the same seed, N new seed, Esc cancel / quit.
//
// Click a card to play it (then click an enemy if it needs a target). "End turn" ends the turn.

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "raylib.h"

#include "game/loader/game_loader.hpp"
#include "game/model/card.hpp"
#include "game/model/combatant.hpp"
#include "game/model/constants.hpp"
#include "game/model/deck.hpp"
#include "game/model/game_data.hpp"
#include "game/rules/board.hpp"
#include "game/rules/env.hpp"
#include "game/rules/intent.hpp"
#include "game/rules/play.hpp"
#include "game/rules/targeting.hpp"
#include "game/rules/turn.hpp"
#include "game/view/text.hpp"

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif
#ifndef ASSET_DIR
#define ASSET_DIR "assets"
#endif

namespace {

    constexpr int SCREEN_W = 1280;
    constexpr int SCREEN_H = 720;
    constexpr int CARD_W = 136;
    constexpr int CARD_H = 192;
    constexpr int ENEMY_W = 240;
    constexpr int ENEMY_H = 150;

// Palette (used also when the textures are missing: the viewer then falls back to flat colors).
    const Color BACKGROUND = Color{54, 36, 24, 255};
    const Color PANEL = Color{40, 30, 24, 255};
    const Color TEXT = Color{240, 228, 200, 255};     // light text on dark leather
    const Color INK = Color{52, 34, 20, 255};         // dark text on parchment
    const Color DIM = Color{150, 134, 108, 255};
    const Color BRASS = Color{214, 175, 82, 255};
    const Color HP_COLOR = Color{176, 46, 42, 255};
    const Color BLOCK_COLOR = Color{96, 156, 226, 255};
    const Color ENERGY_COLOR = Color{240, 190, 60, 255};

// ------------------------------------------------------------------ assets

// Textures and fonts. Everything is optional: a missing file just means a flat color / the default font.
    struct Assets {
        Texture2D wood{}, parchment{}, leather{}, leather_dark{}, vignette{};
        Texture2D card_frame{}, panel_frame{}, button_frame{};
        Texture2D art_attack{}, art_skill{}, art_power{}, art_status{};
        Font title{}, body{};
        bool has_title = false, has_body = false;
    };

    Assets g;

    Texture2D load_texture(const std::string& name, bool repeat) {
        const std::string path = std::string(ASSET_DIR) + "/textures/" + name;
        if (!FileExists(path.c_str())) return Texture2D{};
        Texture2D texture = LoadTexture(path.c_str());
        if (texture.id != 0) {
            SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
            if (repeat) SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
        }
        return texture;
    }

    bool load_font(const std::string& name, int size, Font& out) {
        const std::string path = std::string(ASSET_DIR) + "/fonts/" + name;
        if (!FileExists(path.c_str())) return false;
        out = LoadFontEx(path.c_str(), size, nullptr, 0);
        if (out.texture.id == 0) return false;
        SetTextureFilter(out.texture, TEXTURE_FILTER_BILINEAR);
        return true;
    }

    void load_assets() {   // after InitWindow
        g.wood = load_texture("table_wood.png", true);
        g.parchment = load_texture("parchment.png", true);
        g.leather = load_texture("leather.png", true);
        g.leather_dark = load_texture("leather_dark.png", true);
        g.vignette = load_texture("vignette.png", false);
        g.card_frame = load_texture("card_frame.png", false);
        g.panel_frame = load_texture("panel_frame.png", false);
        g.button_frame = load_texture("button_frame.png", false);
        g.art_attack = load_texture("art_attack.png", false);
        g.art_skill = load_texture("art_skill.png", false);
        g.art_power = load_texture("art_power.png", false);
        g.art_status = load_texture("art_status.png", false);
        g.has_title = load_font("Cinzel.ttf", 48, g.title);
        g.has_body = load_font("EBGaramond.ttf", 40, g.body);
    }

    void unload_assets() {
        for (Texture2D* t : {&g.wood, &g.parchment, &g.leather, &g.leather_dark, &g.vignette, &g.card_frame, &g.panel_frame,
                             &g.button_frame, &g.art_attack, &g.art_skill, &g.art_power, &g.art_status}) {
            if (t->id != 0) UnloadTexture(*t);
        }
        if (g.has_title) UnloadFont(g.title);
        if (g.has_body) UnloadFont(g.body);
    }

    bool ok(const Texture2D& t) { return t.id != 0; }

// ------------------------------------------------------------------ text

    enum class Face { Title, Body };

    Font face_font(Face face) {
        if (face == Face::Title && g.has_title) return g.title;
        if (face == Face::Body && g.has_body) return g.body;
        return GetFontDefault();
    }

    float text_width(const std::string& text, float size, Face face = Face::Body) {
        return MeasureTextEx(face_font(face), text.c_str(), size, 1.0f).x;
    }

    void draw_text(const std::string& text, float x, float y, float size, Color color, Face face = Face::Body, bool shadow = false) {
        const Font font = face_font(face);
        if (shadow) DrawTextEx(font, text.c_str(), Vector2{x + 1.5f, y + 1.5f}, size, 1.0f, Color{0, 0, 0, 170});
        DrawTextEx(font, text.c_str(), Vector2{x, y}, size, 1.0f, color);
    }

// Smaller and smaller until it fits (card names).
    void draw_text_fit(const std::string& text, float x, float y, float max_width, float size, Color color, Face face) {
        while (size > 9.0f && text_width(text, size, face) > max_width) size -= 1.0f;
        draw_text(text, x, y, size, color, face);
    }

    void draw_text_wrapped(const std::string& text, int x, int y, int width, int size, Color color, int max_lines = 99,
                           Face face = Face::Body) {
        std::istringstream words(text);
        std::string word, line;
        int lines = 0;
        const int step = size + 1;
        while (words >> word) {
            const std::string trial = line.empty() ? word : line + " " + word;
            if (text_width(trial, static_cast<float>(size), face) > static_cast<float>(width) && !line.empty()) {
                draw_text(line, static_cast<float>(x), static_cast<float>(y + lines * step), static_cast<float>(size), color, face);
                if (++lines >= max_lines) return;
                line = word;
            } else {
                line = trial;
            }
        }
        if (!line.empty() && lines < max_lines) {
            draw_text(line, static_cast<float>(x), static_cast<float>(y + lines * step), static_cast<float>(size), color, face);
        }
    }

// ------------------------------------------------------------------ textured widgets

// Fills the rectangle repeating the texture (1:1 pixels), or with a flat color if there is no texture.
    void fill_tiled(const Texture2D& texture, Rectangle r, Color flat, Color tint = WHITE) {
        if (!ok(texture)) { DrawRectangleRec(r, flat); return; }
        DrawTexturePro(texture, Rectangle{0, 0, r.width, r.height}, r, Vector2{0, 0}, 0.0f, tint);
    }

    void draw_frame(const Texture2D& frame, Rectangle r, int border, Color flat_line) {
        if (!ok(frame)) { DrawRectangleLinesEx(r, 2.0f, flat_line); return; }
        const NPatchInfo info{Rectangle{0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)}, border, border,
                              border, border, NPATCH_NINE_PATCH};
        DrawTextureNPatch(frame, info, r, Vector2{0, 0}, 0.0f, WHITE);
    }

    void draw_shadow(Rectangle r, float spread = 6.0f) {
        for (int i = 0; i < 4; ++i) {
            const float k = spread * (1.0f - static_cast<float>(i) / 4.0f);
            DrawRectangleRounded(Rectangle{r.x - k + 3, r.y - k + 6, r.width + 2 * k, r.height + 2 * k}, 0.1f, 6, Color{0, 0, 0, 26});
        }
    }

    void draw_panel(Rectangle r, bool dark = true) {
        draw_shadow(r);
        fill_tiled(dark ? g.leather_dark : g.leather, r, PANEL);
        draw_frame(g.panel_frame, r, 14, BRASS);
    }

    void draw_button(Rectangle r, const std::string& label, bool hovered, bool enabled) {
        draw_shadow(r, 4.0f);
        fill_tiled(g.leather, r, PANEL, enabled ? (hovered ? Color{255, 235, 200, 255} : Color{214, 190, 160, 255})
                                                : Color{90, 80, 76, 255});
        draw_frame(g.button_frame, r, 12, BRASS);
        const float size = 22.0f;
        const float w = text_width(label, size, Face::Title);
        draw_text(label, r.x + (r.width - w) / 2, r.y + (r.height - size) / 2 - 1, size, enabled ? TEXT : DIM, Face::Title, true);
    }

// ------------------------------------------------------------------ game state

    struct Game {
        unsigned seed = 0;
        std::vector<std::string> enemy_ids;
        std::mt19937 rng;
        std::vector<Player> players;
        std::vector<Enemy> enemies;
        int round = 0;
        std::vector<std::string> log;
        bool won = false;
        bool lost = false;
    };

    void log_line(Game& game, const std::string& line) {
        game.log.push_back(line);
        if (game.log.size() > 40) game.log.erase(game.log.begin());
    }

    void begin_round(Game& game) {
        ++game.round;
        const int die = start_round(game.players, game.enemies, game.rng);
        log_line(game, "--- Round " + std::to_string(game.round) + (die > 0 ? "   (enemy die: " + std::to_string(die) + ")" : "") + " ---");
    }

    void new_game(Game& game, unsigned seed) {
        game.seed = seed;
        game.rng.seed(seed);
        game.players = {make_warrior()};
        game.enemies.clear();
        game.enemies = place_enemies(game.enemy_ids, static_cast<int>(game.players.size()), game.rng);
        for (Player& player : game.players) player.deck.shuffle_draw_pile(game.rng);
        game.round = 0;
        game.log.clear();
        game.won = game.lost = false;
        begin_round(game);
    }

// ------------------------------------------------------------------ scene

    std::string statuses_text(const Combatant& c) {
        std::string s;
        if (c.strength > 0) s += "Str " + std::to_string(c.strength) + "   ";
        if (c.vulnerable > 0) s += "Vuln " + std::to_string(c.vulnerable) + "   ";
        if (c.weak > 0) s += "Weak " + std::to_string(c.weak) + "   ";
        return s;
    }

    void draw_bar(float x, float y, float w, float h, int value, int max_value, Color color) {
        DrawRectangleRounded(Rectangle{x, y, w, h}, 0.5f, 6, Color{16, 10, 8, 255});
        if (max_value > 0 && value > 0) {
            const float fill = w * static_cast<float>(std::min(value, max_value)) / static_cast<float>(max_value);
            DrawRectangleRounded(Rectangle{x, y, std::max(fill, h), h}, 0.5f, 6, color);
            DrawRectangleRounded(Rectangle{x + 2, y + 2, std::max(fill, h) - 4, h / 3}, 0.5f, 6, Color{255, 255, 255, 40});
        }
        DrawRectangleRoundedLines(Rectangle{x, y, w, h}, 0.5f, 6, BRASS);
    }

// What an enemy is going to do. Later (behaviors) this will show the intent chosen for the turn.
    std::string intent_text(const Enemy& enemy) { return enemy.action.empty() ? "-" : describe_effects(enemy.action); }

    Rectangle enemy_rect(std::size_t i) {
        return Rectangle{40.0f + static_cast<float>(i) * (ENEMY_W + 20), 56.0f, ENEMY_W, ENEMY_H};
    }

    Rectangle card_rect(std::size_t i, std::size_t count) {
        const float gap = 12.0f;
        const float total = static_cast<float>(count) * CARD_W + static_cast<float>(count > 0 ? count - 1 : 0) * gap;
        const float max_width = 780.0f;
        const float step = total > max_width && count > 1 ? (max_width - CARD_W) / static_cast<float>(count - 1) : CARD_W + gap;
        const float used = step * static_cast<float>(count > 0 ? count - 1 : 0) + CARD_W;
        const float x0 = 280.0f + (max_width - used) / 2.0f;
        return Rectangle{x0 + step * static_cast<float>(i), 522.0f, CARD_W, CARD_H};
    }

    const Rectangle END_TURN{1096.0f, 610.0f, 160.0f, 52.0f};

    void draw_enemies(const Game& game, int hovered_enemy, bool targeting) {
        for (std::size_t i = 0; i < game.enemies.size(); ++i) {
            const Enemy& e = game.enemies[i];
            const Rectangle r = enemy_rect(i);
            const bool dead = e.combatant.hp <= 0;
            draw_panel(r);
            const float x = r.x + 18, y = r.y + 14;
            draw_text_fit(e.name + (dead ? " (dead)" : ""), x, y, ENEMY_W - 36, 22, dead ? DIM : BRASS, Face::Title);
            draw_bar(x, y + 34, ENEMY_W - 36, 18, e.combatant.hp, e.combatant.max_hp, HP_COLOR);
            const std::string hp = std::to_string(e.combatant.hp) + " / " + std::to_string(e.combatant.max_hp);
            draw_text(hp, x + (ENEMY_W - 36 - text_width(hp, 15)) / 2, y + 35, 15, TEXT, Face::Body, true);
            if (e.combatant.block > 0) draw_text("Block " + std::to_string(e.combatant.block), x, y + 58, 18, BLOCK_COLOR, Face::Body, true);
            draw_text(statuses_text(e.combatant), x + 84, y + 58, 17, TEXT, Face::Body, true);
            if (!dead) {
                const Rectangle tag{x - 2, y + 80, ENEMY_W - 32, 38};
                fill_tiled(g.parchment, tag, Color{214, 196, 160, 255});
                DrawRectangleLinesEx(tag, 1.0f, Color{90, 62, 30, 255});
                draw_text_wrapped("Intent: " + intent_text(e), static_cast<int>(tag.x) + 6, static_cast<int>(tag.y) + 3,
                                  static_cast<int>(tag.width) - 12, 15, INK, 2);
            }
            if (dead) DrawRectangleRec(r, Color{0, 0, 0, 130});
            if (targeting && !dead && static_cast<int>(i) == hovered_enemy) {
                DrawRectangleLinesEx(Rectangle{r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 4.0f, ENERGY_COLOR);
            }
        }
    }

    void draw_player_panel(const Game& game) {
        const Player& p = game.players[0];
        const Rectangle r{20.0f, 512.0f, 244.0f, 192.0f};
        draw_panel(r);
        const float x = r.x + 18, y = r.y + 14;
        draw_text("The Ironclad", x, y, 22, BRASS, Face::Title, true);
        draw_bar(x, y + 32, r.width - 36, 18, p.combatant.hp, p.combatant.max_hp, HP_COLOR);
        const std::string hp = std::to_string(p.combatant.hp) + " / " + std::to_string(p.combatant.max_hp);
        draw_text(hp, x + (r.width - 36 - text_width(hp, 15)) / 2, y + 33, 15, TEXT, Face::Body, true);
        draw_text("Block " + std::to_string(p.combatant.block), x, y + 58, 19, BLOCK_COLOR, Face::Body, true);
        // energy gem
        const Vector2 gem{r.x + r.width - 44, y + 76};
        DrawCircle(static_cast<int>(gem.x), static_cast<int>(gem.y), 24, Color{30, 18, 8, 255});
        DrawCircle(static_cast<int>(gem.x), static_cast<int>(gem.y), 21, BRASS);
        DrawCircle(static_cast<int>(gem.x), static_cast<int>(gem.y), 17, Color{232, 140, 40, 255});
        const std::string energy = std::to_string(p.energy);
        draw_text(energy, gem.x - text_width(energy, 26, Face::Title) / 2, gem.y - 14, 26, WHITE, Face::Title, true);
        draw_text(statuses_text(p.combatant), x, y + 84, 17, TEXT, Face::Body, true);
        draw_text("Draw " + std::to_string(p.deck.draw_pile().size()), x, y + 112, 17, TEXT, Face::Body, true);
        draw_text("Discard " + std::to_string(p.deck.discard_pile().size()), x, y + 132, 17, TEXT, Face::Body, true);
        draw_text("Exhaust " + std::to_string(p.deck.exhaust_pile().size()), x + 104, y + 112, 17, TEXT, Face::Body, true);
        draw_text("Round " + std::to_string(game.round), x + 104, y + 132, 17, DIM, Face::Body, true);
    }

    void draw_card_face(const CardInstance& card, Rectangle r, bool selected, bool hovered, bool playable, int cost_now = -1) {
        const CardDef& def = get_card_def(card.id);
        const CardVariant& variant = get_variant(card);
        if (selected || hovered) r.y -= 16;

        Color tint = Color{226, 214, 198, 255};   // type tint over the parchment
        const Texture2D* art = &g.art_status;
        if (def.type == CardType::Attack) { tint = Color{255, 214, 200, 255}; art = &g.art_attack; }
        else if (def.type == CardType::Skill) { tint = Color{210, 226, 248, 255}; art = &g.art_skill; }
        else if (def.type == CardType::Power) { tint = Color{232, 214, 250, 255}; art = &g.art_power; }

        draw_shadow(r, selected || hovered ? 9.0f : 5.0f);
        fill_tiled(g.parchment, r, Color{226, 210, 176, 255}, tint);
        // picture
        const Rectangle pic{r.x + 12, r.y + 40, r.width - 24, 46};
        if (ok(*art)) DrawTexturePro(*art, Rectangle{0, 0, static_cast<float>(art->width), static_cast<float>(art->height)}, pic,
                                     Vector2{0, 0}, 0.0f, WHITE);
        else DrawRectangleRec(pic, DIM);
        DrawRectangleLinesEx(pic, 1.0f, Color{60, 38, 18, 255});
        // name
        draw_text_fit(def.name + (card.upgraded ? "+" : ""), r.x + 40, r.y + 14, r.width - 52, 15, INK, Face::Title);
        // description
        draw_text_wrapped(describe_effects(card_effects(card)), static_cast<int>(r.x) + 10, static_cast<int>(r.y) + 92,
                          static_cast<int>(r.width) - 20, 16, INK, 5);
        std::string tags;
        if (def.keywords.ethereal) tags += "Ethereal. ";
        if (variant.after_play == AfterPlay::Exhaust) tags += "Exhaust. ";
        if (variant.after_play == AfterPlay::DrawTop) tags += "Top. ";
        if (def.keywords.vanish) tags += "Vanish. ";
        if (!tags.empty()) draw_text_wrapped(tags, static_cast<int>(r.x) + 10, static_cast<int>(r.y + r.height) - 38,
                                             static_cast<int>(r.width) - 20, 14, Color{110, 70, 34, 255}, 2);
        draw_frame(g.card_frame, r, 14, Color{120, 90, 40, 255});
        // cost gem
        const Vector2 c{r.x + 20, r.y + 20};
        DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), 15, Color{30, 18, 8, 255});
        DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), 13, def.keywords.unplayable ? Color{110, 104, 96, 255} : Color{232, 140, 40, 255});
        const std::string cost = def.keywords.unplayable ? "-" : variant.cost_kind == CardCost::Kind::X ? "X" : std::to_string(cost_now >= 0 ? cost_now : variant.cost);
        draw_text(cost, c.x - text_width(cost, 18, Face::Title) / 2, c.y - 10, 18, WHITE, Face::Title, true);

        if (!playable) DrawRectangleRec(Rectangle{r.x + 3, r.y + 3, r.width - 6, r.height - 6}, Color{20, 12, 6, 120});
        if (selected) DrawRectangleLinesEx(Rectangle{r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 3.0f, ENERGY_COLOR);
    }

    void draw_card(const Player& player, std::size_t index, Rectangle r, bool selected, bool hovered, bool selectable_only) {
        draw_card_face(player.deck.hand()[index], r, selected, hovered, can_play(player, static_cast<int>(index)) == PlayResult::Ok || selectable_only,
                       effective_cost(player, player.deck.hand()[index]));
    }

    void draw_hand(const Game& game, int hovered, int selected) {
        const Player& p = game.players[0];
        const std::size_t n = p.deck.hand().size();
        for (std::size_t i = 0; i < n; ++i) {
            draw_card(p, i, card_rect(i, n), static_cast<int>(i) == selected, static_cast<int>(i) == hovered, false);
        }
    }

    void draw_log(const Game& game) {
        const Rectangle r{40.0f, 226.0f, 600.0f, 272.0f};
        draw_panel(r);
        const int lines = 11;
        const int first = std::max(0, static_cast<int>(game.log.size()) - lines);
        for (int i = first; i < static_cast<int>(game.log.size()); ++i) {
            const bool latest = i == static_cast<int>(game.log.size()) - 1;
            draw_text(game.log[static_cast<std::size_t>(i)], r.x + 22, r.y + 18 + static_cast<float>(i - first) * 22, 18,
                      latest ? TEXT : DIM, Face::Body, true);
        }
    }

    void draw_header(const Game& game) {
        draw_text("Seed " + std::to_string(game.seed), 40, 14, 22, BRASS, Face::Title, true);
        draw_text("R restart   N new seed   Esc cancel / quit", 200, 18, 17, Color{214, 196, 160, 255}, Face::Body, true);
    }

    void draw_background() {
        ClearBackground(BACKGROUND);
        fill_tiled(g.wood, Rectangle{0, 0, SCREEN_W, SCREEN_H}, BACKGROUND);
        if (ok(g.vignette)) {
            DrawTexturePro(g.vignette, Rectangle{0, 0, static_cast<float>(g.vignette.width), static_cast<float>(g.vignette.height)},
                           Rectangle{0, 0, SCREEN_W, SCREEN_H}, Vector2{0, 0}, 0.0f, WHITE);
        }
    }

    void draw_scene(const Game& game, int hovered_card, int selected_card, int hovered_enemy, bool targeting, bool hover_end) {
        draw_background();
        draw_header(game);
        draw_enemies(game, hovered_enemy, targeting);
        draw_log(game);
        draw_player_panel(game);
        draw_hand(game, hovered_card, selected_card);
        draw_button(END_TURN, "End turn", hover_end, !game.won && !game.lost);
        if (targeting) draw_text("Pick a target", 660, 246, 26, ENERGY_COLOR, Face::Title, true);
        if (game.won || game.lost) {
            DrawRectangle(0, 250, SCREEN_W, 130, Color{0, 0, 0, 190});
            const std::string msg = game.won ? "Victory!   (R: again, N: new seed)" : "Defeat.   (R: again, N: new seed)";
            const float w = text_width(msg, 36, Face::Title);
            draw_text(msg, (SCREEN_W - w) / 2, 296, 36, game.won ? Color{140, 220, 130, 255} : Color{230, 90, 80, 255}, Face::Title, true);
        }
    }


// ------------------------------------------------------------------ input helpers

    int card_at(const Game& game, Vector2 mouse) {
        const std::size_t n = game.players[0].deck.hand().size();
        for (std::size_t k = n; k-- > 0;) {   // the card on top (the last one drawn) wins
            if (CheckCollisionPointRec(mouse, card_rect(k, n))) return static_cast<int>(k);
        }
        return -1;
    }

    int enemy_at(const Game& game, Vector2 mouse) {
        for (std::size_t i = 0; i < game.enemies.size(); ++i) {
            if (CheckCollisionPointRec(mouse, enemy_rect(i))) return static_cast<int>(i);
        }
        return -1;
    }

    enum class Need { Nothing, Enemy, Player, Row };

    Need target_need(const Player& player, int hand_index) {
        for (const Effect& effect : card_effects(player.deck.hand()[static_cast<std::size_t>(hand_index)])) {
            if (effect.prefix != Prefix::None && effect.prefix != Prefix::IfKill && effect.prefix != Prefix::IfLostHP) continue;   // a trigger: its target comes later
            if (effect.target == Target::SingleEnemy) return Need::Enemy;
            if (effect.target == Target::AnyPlayer) return Need::Player;
            if (effect.target == Target::AnyRow) return Need::Row;   // one player = one row: the viewer has a single row
        }
        return Need::Nothing;
    }

    int only_living_enemy(const Game& game) {
        int found = -1, living = 0;
        for (std::size_t i = 0; i < game.enemies.size(); ++i) {
            if (game.enemies[i].combatant.hp > 0) { found = static_cast<int>(i); ++living; }
        }
        return living == 1 ? found : -1;
    }

// ------------------------------------------------------------------ the player's choices (Env)

// The rules ask "give up N cards of your hand": a modal screen where the player clicks the cards.
    std::vector<std::size_t> pick_cards_modal(const Game& game, std::size_t count) {
        std::vector<std::size_t> chosen;
        const Player& p = game.players[0];
        const Rectangle ok_button{540.0f, 300.0f, 200.0f, 52.0f};
        while (!WindowShouldClose()) {
            const Vector2 mouse = GetMousePosition();
            const int hovered = card_at(game, mouse);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (hovered >= 0) {
                    const std::size_t k = static_cast<std::size_t>(hovered);
                    auto it = std::find(chosen.begin(), chosen.end(), k);
                    if (it != chosen.end()) chosen.erase(it);
                    else if (chosen.size() < count) chosen.push_back(k);
                } else if (chosen.size() == count && CheckCollisionPointRec(mouse, ok_button)) {
                    return chosen;
                }
            }
            BeginDrawing();
            draw_scene(game, hovered, -1, -1, false, false);
            for (std::size_t k : chosen) {
                const Rectangle r = card_rect(k, p.deck.hand().size());
                DrawRectangleLinesEx(Rectangle{r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 5.0f, ENERGY_COLOR);
            }
            DrawRectangle(0, 170, SCREEN_W, 90, Color{0, 0, 0, 200});
            const std::string prompt = "Choose " + std::to_string(count) + " card" + (count == 1 ? "" : "s") + " to give up (" +
                                       std::to_string(chosen.size()) + " chosen)";
            draw_text(prompt, (SCREEN_W - text_width(prompt, 28, Face::Title)) / 2, 198, 28, ENERGY_COLOR, Face::Title, true);
            draw_button(ok_button, "Confirm", CheckCollisionPointRec(mouse, ok_button), chosen.size() == count);
            EndDrawing();
        }
        // Window closed during the choice: any valid answer, the rules will finish the turn and the window goes away.
        return choose_first_cards(p, count);
    }


// The rules ask "take one card of a pile" (Headbutt: discard pile, Exhume: exhaust pile): the cards are laid out and the
// player clicks one. The last card of a pile is its top.
    std::size_t pick_pile_modal(const Game& game, const Player& player, Pile pile) {
        const std::vector<CardInstance>& cards = pile == Pile::Discard ? player.deck.discard_pile() : player.deck.exhaust_pile();
        const int per_row = 8;
        const float gap = 10.0f, row_step = 206.0f, top = 96.0f;
        const int rows = static_cast<int>((cards.size() + per_row - 1) / per_row);
        float scroll = 0.0f;
        const float max_scroll = std::max(0.0f, top + static_cast<float>(rows) * row_step - SCREEN_H + 20.0f);
        auto rect_of = [&](std::size_t k) {
            const std::size_t in_row = std::min<std::size_t>(per_row, cards.size() - (k / per_row) * per_row);
            const float row_w = static_cast<float>(in_row) * CARD_W + static_cast<float>(in_row - 1) * gap;
            const float x = (SCREEN_W - row_w) / 2 + static_cast<float>(k % per_row) * (CARD_W + gap);
            return Rectangle{x, top + static_cast<float>(k / per_row) * row_step - scroll, CARD_W, CARD_H};
        };
        while (!WindowShouldClose()) {
            scroll = std::clamp(scroll - GetMouseWheelMove() * 40.0f, 0.0f, max_scroll);
            const Vector2 mouse = GetMousePosition();
            int hovered = -1;
            for (std::size_t k = 0; k < cards.size(); ++k) {
                if (CheckCollisionPointRec(mouse, rect_of(k))) hovered = static_cast<int>(k);
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered >= 0) return static_cast<std::size_t>(hovered);
            BeginDrawing();
            draw_scene(game, -1, -1, -1, false, false);
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Color{0, 0, 0, 215});
            const std::string prompt = pile == Pile::Discard ? "Pick a card of the discard pile: it goes on top of your draw pile"
                                                             : "Pick an exhausted card: it returns to your hand";
            draw_text(prompt, (SCREEN_W - text_width(prompt, 28, Face::Title)) / 2, 30, 28, ENERGY_COLOR, Face::Title, true);
            for (std::size_t k = 0; k < cards.size(); ++k) draw_card_face(cards[k], rect_of(k), false, static_cast<int>(k) == hovered, true);
            EndDrawing();
        }
        return cards.size() - 1;   // window closed: any valid answer
    }

}  // namespace

int main(int argc, char** argv) {
    Game game;
    unsigned seed = std::random_device{}();
    int next_arg = 1;
    if (argc > 1) {
        try {
            std::size_t used = 0;
            const unsigned long value = std::stoul(argv[1], &used);
            if (used == std::string(argv[1]).size()) {
                seed = static_cast<unsigned>(value);
                next_arg = 2;
            }
        } catch (...) {
        }
    }
    for (int i = next_arg; i < argc; ++i) game.enemy_ids.push_back(argv[i]);
    if (game.enemy_ids.empty()) game.enemy_ids.push_back("cultist_start");

    try {
        install_game_data(read_game_data(DATA_DIR));
        new_game(game, seed);
    } catch (const std::exception& error) {
        std::cout << "Cannot start: " << error.what() << "\n";
        return 1;
    }

    InitWindow(SCREEN_W, SCREEN_H, "Avenging Oz Gravity - viewer");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);   // Esc is "cancel": quitting is done below
    load_assets();

    const Env env{game.rng, [&game](const Player&, std::size_t count) { return pick_cards_modal(game, count); },
                  [&game](const Player& player, Pile pile) { return pick_pile_modal(game, player, pile); }};

    int selected = -1;   // a card waiting for its target
    bool running = true;
    while (running && !WindowShouldClose()) {
        const Vector2 mouse = GetMousePosition();
        const bool over = game.won || game.lost;
        const int hovered_card = over ? -1 : card_at(game, mouse);
        const int hovered_enemy = enemy_at(game, mouse);
        const bool hover_end = !over && CheckCollisionPointRec(mouse, END_TURN);

        if (IsKeyPressed(KEY_R)) { new_game(game, game.seed); selected = -1; }
        if (IsKeyPressed(KEY_N)) { new_game(game, std::random_device{}()); selected = -1; }
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (selected >= 0) selected = -1;
            else running = false;
        }

        if (!over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Player& me = game.players[0];
            if (selected >= 0) {   // waiting for an enemy
                if (hovered_enemy >= 0) {
                    const std::string name = get_card_def(me.deck.hand()[static_cast<std::size_t>(selected)].id).name;
                    const PlayResult result = play_card(me, game.players, game.enemies, selected, hovered_enemy, env);
                    if (result == PlayResult::Ok) log_line(game, "You play " + name + " on " + game.enemies[static_cast<std::size_t>(hovered_enemy)].name + ".");
                    else log_line(game, "Cannot play " + name + ".");
                    selected = -1;
                } else if (hovered_card >= 0) {
                    selected = hovered_card;
                } else {
                    selected = -1;
                }
            } else if (hovered_card >= 0) {
                const PlayResult can = can_play(me, hovered_card);
                if (can != PlayResult::Ok) {
                    log_line(game, can == PlayResult::NotEnoughEnergy ? "Not enough Energy." : can == PlayResult::ConditionNotMet ? "Condition not met (Clash: only Attacks in hand)." : "That card cannot be played.");
                } else {
                    const Need need = target_need(me, hovered_card);
                    const int auto_enemy = only_living_enemy(game);
                    const std::string name = get_card_def(me.deck.hand()[static_cast<std::size_t>(hovered_card)].id).name;
                    if (need == Need::Enemy && auto_enemy < 0) {
                        selected = hovered_card;
                    } else {
                        const int target = need == Need::Enemy ? auto_enemy : (need == Need::Player || need == Need::Row) ? 0 : -1;
                        if (play_card(me, game.players, game.enemies, hovered_card, target, env) == PlayResult::Ok) {
                            log_line(game, "You play " + name + ".");
                        }
                    }
                }
            } else if (hover_end) {
                selected = -1;
                Player& player = game.players[0];
                end_player_turn(player, game.players, game.enemies, env);
                const int hp = player.combatant.hp, block = player.combatant.block;
                enemy_turn(game.players, game.enemies, env);
                log_line(game, "Enemy turn: HP " + std::to_string(hp) + " -> " + std::to_string(player.combatant.hp) +
                               ", Block " + std::to_string(block) + " -> " + std::to_string(player.combatant.block));
                if (is_lost(game.players)) game.lost = true;
                else begin_round(game);
            }
            if (!game.lost && is_won(game.enemies)) game.won = true;
        }

        BeginDrawing();
        draw_scene(game, hovered_card, selected, hovered_enemy, selected >= 0, hover_end);
        EndDrawing();
    }
    unload_assets();
    CloseWindow();
    return 0;
}