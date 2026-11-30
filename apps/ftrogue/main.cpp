// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftrogue/main.cpp
/// A small roguelike: five generated levels, lit by torchlight.
///
/// The game starts with a self-playing demo; press Enter to play. Arrow keys
/// or hjkl move and attack, yubn move diagonally, . waits, p drinks a
/// potion, Enter or > takes the stairs, q quits. Fetch the Sunstone from the
/// fifth level.
///
/// Every tile is two terminal cells wide, so the map is square. What the
/// player sees is found by shadow casting, and each visible tile is coloured
/// by the light that reaches it: the player's torch, the braziers, the glow
/// of the stairs. The lights flicker, so the whole view is redrawn on every
/// animation frame; the game itself only moves when the player does.
///
/// Everything runs on the main loop: there is no thread and no lock.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "ftxui/component/animation.hpp"
#include "ftxui/component/app.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/component_base.hpp"
#include "ftxui/component/event.hpp"
#include "ftxui/dom/canvas.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

constexpr int kWidth = 56;
constexpr int kHeight = 32;
constexpr int kTiles = kWidth * kHeight;
constexpr int kLastDepth = 5;
constexpr int kSightRadius = 9;

enum class Tile : uint8_t { Wall, Floor, Water, Stairs, Brazier };

struct Point {
  int x = 0;
  int y = 0;
  bool operator==(const Point& other) const {
    return x == other.x && y == other.y;
  }
};

bool InMap(int x, int y) {
  return x >= 0 && x < kWidth && y >= 0 && y < kHeight;
}
size_t TileIndex(int x, int y) {
  return size_t(y * kWidth + x);
}

// Light, as red, green and blue from 0 (dark) upwards.
struct Light {
  float r = 0.F;
  float g = 0.F;
  float b = 0.F;
  Light operator*(float k) const { return {r * k, g * k, b * k}; }
  Light& operator+=(const Light& other) {
    r += other.r;
    g += other.g;
    b += other.b;
    return *this;
  }
};

Color Lit(const Light& albedo, const Light& light, float scale = 1.F) {
  auto channel = [&](float a, float l) {
    return uint8_t(std::clamp(a * l * scale, 0.F, 255.F));
  };
  return Color::RGB(channel(albedo.r, light.r), channel(albedo.g, light.g),
                    channel(albedo.b, light.b));
}

// A lamp that does not move: the tiles it reaches and how brightly.
struct Lamp {
  Point at;
  Light colour;
  float phase = 0.F;
  std::vector<std::pair<size_t, float>> reach;
};

struct MonsterKind {
  char glyph;
  const char* name;
  int hp;
  int attack;
  int defence;
  int xp;
  int first_depth;
  int speed;     // 0: every other turn, 1: every turn, 2: twice a turn.
  bool erratic;  // Flutters about instead of closing in.
  uint8_t r, g, b;
};

constexpr MonsterKind kMonsters[] = {
    {'r', "rat", 5, 3, 0, 2, 1, 1, false, 190, 150, 110},
    {'b', "bat", 4, 3, 0, 2, 1, 1, true, 170, 130, 200},
    {'g', "goblin", 9, 4, 0, 4, 1, 1, false, 120, 210, 90},
    {'s', "skeleton", 14, 5, 1, 6, 2, 1, false, 230, 230, 215},
    {'w', "wolf", 9, 4, 0, 6, 3, 2, false, 200, 200, 210},
    {'O', "ogre", 26, 8, 1, 12, 4, 0, false, 230, 140, 70},
    {'W', "wraith", 20, 8, 2, 12, 5, 1, false, 130, 240, 240},
};
constexpr int kMonsterKinds = int(sizeof(kMonsters) / sizeof(kMonsters[0]));

struct Monster {
  int kind = 0;
  Point at;
  int hp = 0;
  bool awake = false;
  float flash = 0.F;  // Seconds left of the red flash after a hit.
};

enum class ItemKind { Potion, Gold, Blade, Mail, Sunstone };

struct Item {
  ItemKind kind = ItemKind::Gold;
  Point at;
};

// A number that rises from a blow and fades.
struct Floater {
  Point at;
  std::string text;
  Color colour;
  float age = 0.F;
};

enum class Mode { Demo, Playing, Dead, Won };

const Point kSteps[8] = {{1, 0},  {0, 1},  {-1, 0}, {0, -1},
                         {1, 1},  {-1, 1}, {-1, -1}, {1, -1}};

class Rogue : public ComponentBase {
 public:
  Rogue() { NewGame(Mode::Demo); }

  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    const Color accent = Color::RGB(255, 190, 110);
    const float health = float(hp_) / float(max_hp_);
    const Color health_colour = health > 0.5F    ? Color::RGB(110, 220, 120)
                                : health > 0.25F ? Color::RGB(240, 200, 80)
                                                 : Color::RGB(240, 90, 80);
    Elements log;
    for (size_t i = 0; i < 3; ++i) {
      const std::string line = i < messages_.size() ? messages_[i] : "";
      Element e = text(" " + line);
      log.push_back(i + 1 == messages_.size() ? e | bold : e | dim);
    }

    return vbox({
        hbox({
            text(" ftrogue ") | bold | color(accent),
            text(mode_ == Mode::Demo ? " DEMO  press Enter to play " : "") |
                bold | color(Color::RGB(0, 0, 0)) | bgcolor(accent),
            filler(),
            text("depth " + std::to_string(depth_) + " of " +
                 std::to_string(kLastDepth)) |
                bold,
            text("   level " + std::to_string(level_) + "   gold " +
                 std::to_string(gold_) + " ") |
                dim,
        }),
        canvas([this](Canvas& c) { Draw(c); }) | flex,
        hbox({
            text(" HP "),
            gauge(health) | size(WIDTH, EQUAL, 16) | color(health_colour),
            text(" " + std::to_string(hp_) + "/" + std::to_string(max_hp_)) |
                bold | color(health_colour),
            text("   potions " + std::to_string(potions_) + "   attack " +
                 std::to_string(attack_) + "   armour " +
                 std::to_string(defence_)),
            filler(),
            text(Banner() + " ") | bold | color(accent),
        }),
        vbox(std::move(log)),
        text(" arrows / hjkl move   yubn diagonal   . wait   p potion   "
             "Enter stairs   q quit ") |
            dim,
    });
  }

  bool OnEvent(Event event) override {
    if (event.is_mouse()) {
      return false;
    }
    if (event == Event::Character('q') || event == Event::Escape) {
      if (App* app = App::Active()) {
        app->Exit();
      }
      return true;
    }
    const bool enter = event == Event::Return || event == Event::Character('>');
    if (mode_ != Mode::Playing) {
      // Any game key takes over from the demo; Enter starts again after the
      // end of a game.
      if (enter || (mode_ == Mode::Demo && event.is_character())) {
        NewGame(Mode::Playing);
        return true;
      }
      if (mode_ == Mode::Demo &&
          (event == Event::ArrowLeft || event == Event::ArrowRight ||
           event == Event::ArrowUp || event == Event::ArrowDown)) {
        NewGame(Mode::Playing);
        return true;
      }
      return false;
    }

    if (enter) {
      Descend();
      return true;
    }
    if (event == Event::Character('p')) {
      Drink();
      return true;
    }
    if (event == Event::Character('.') || event == Event::Character('5')) {
      EndTurn();
      return true;
    }
    Point step;
    if (event == Event::ArrowLeft || event == Event::Character('h')) {
      step = {-1, 0};
    } else if (event == Event::ArrowRight || event == Event::Character('l')) {
      step = {1, 0};
    } else if (event == Event::ArrowUp || event == Event::Character('k')) {
      step = {0, -1};
    } else if (event == Event::ArrowDown || event == Event::Character('j')) {
      step = {0, 1};
    } else if (event == Event::Character('y')) {
      step = {-1, -1};
    } else if (event == Event::Character('u')) {
      step = {1, -1};
    } else if (event == Event::Character('b')) {
      step = {-1, 1};
    } else if (event == Event::Character('n')) {
      step = {1, 1};
    } else {
      return false;
    }
    Step(step);
    return true;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.1F);
    clock_ += dt;
    hurt_ = std::max(0.F, hurt_ - dt);
    for (Monster& m : monsters_) {
      m.flash = std::max(0.F, m.flash - dt);
    }
    for (Floater& f : floaters_) {
      f.age += dt;
    }
    floaters_.erase(std::remove_if(floaters_.begin(), floaters_.end(),
                                   [](const Floater& f) { return f.age > 0.5F; }),
                    floaters_.end());

    if (mode_ == Mode::Demo) {
      since_step_ += dt;
      if (since_step_ >= 0.085F) {
        since_step_ = 0.F;
        DemoStep();
      }
    } else if (demo_game_ && mode_ != Mode::Playing) {
      // The demo's game is over: after a moment, another.
      since_step_ += dt;
      if (since_step_ > 3.5F) {
        NewGame(Mode::Demo);
      }
    }
  }

 private:
  // -- Setting up ----------------------------------------------------------

  int Random(int low, int high) {
    return std::uniform_int_distribution<int>(low, high)(random_);
  }

  void NewGame(Mode mode) {
    mode_ = mode;
    demo_game_ = mode == Mode::Demo;
    depth_ = 1;
    level_ = 1;
    xp_ = 0;
    gold_ = 0;
    max_hp_ = hp_ = 30;
    attack_ = 4;
    defence_ = 0;
    potions_ = 1;
    turn_ = 0;
    since_step_ = 0.F;
    hurt_ = 0.F;
    messages_.clear();
    Say("You light a torch and climb down into the dark.");
    NewLevel();
  }

  void Say(const std::string& message) {
    messages_.push_back(message);
    while (messages_.size() > 3) {
      messages_.pop_front();
    }
  }

  struct Room {
    int x, y, w, h;
    Point Centre() const { return {x + w / 2, y + h / 2}; }
  };

  void NewLevel() {
    tiles_.fill(Tile::Wall);
    explored_.fill(false);
    monsters_.clear();
    items_.clear();
    lamps_.clear();
    floaters_.clear();

    // Rooms that do not touch, joined in a chain from left to right.
    std::vector<Room> rooms;
    for (int attempt = 0; attempt < 200 && rooms.size() < 9; ++attempt) {
      Room room;
      room.w = Random(5, 11);
      room.h = Random(4, 7);
      room.x = Random(1, kWidth - room.w - 2);
      room.y = Random(1, kHeight - room.h - 2);
      const bool clear = std::none_of(rooms.begin(), rooms.end(), [&](const Room& o) {
        return room.x <= o.x + o.w + 1 && o.x <= room.x + room.w + 1 &&
               room.y <= o.y + o.h + 1 && o.y <= room.y + room.h + 1;
      });
      if (clear) {
        rooms.push_back(room);
      }
    }
    std::sort(rooms.begin(), rooms.end(), [](const Room& a, const Room& b) {
      return a.Centre().x < b.Centre().x;
    });
    for (const Room& room : rooms) {
      for (int y = room.y; y < room.y + room.h; ++y) {
        for (int x = room.x; x < room.x + room.w; ++x) {
          tiles_[TileIndex(x, y)] = Tile::Floor;
        }
      }
    }
    for (size_t i = 1; i < rooms.size(); ++i) {
      Corridor(rooms[i - 1].Centre(), rooms[i].Centre());
    }
    // Two more corridors, so that there is more than one way round.
    for (int extra = 0; extra < 2 && rooms.size() > 2; ++extra) {
      const size_t a = size_t(Random(0, int(rooms.size()) - 1));
      const size_t b = size_t(Random(0, int(rooms.size()) - 1));
      if (a != b) {
        Corridor(rooms[a].Centre(), rooms[b].Centre());
      }
    }

    // Pools of shallow water.
    for (const Room& room : rooms) {
      if (Random(0, 99) < 35) {
        Point at = room.Centre();
        for (int i = 0; i < 14; ++i) {
          if (tiles_[TileIndex(at.x, at.y)] == Tile::Floor) {
            tiles_[TileIndex(at.x, at.y)] = Tile::Water;
          }
          const Point step = kSteps[Random(0, 3)];
          at.x = std::clamp(at.x + step.x, room.x, room.x + room.w - 1);
          at.y = std::clamp(at.y + step.y, room.y, room.y + room.h - 1);
        }
      }
    }

    player_ = rooms.front().Centre();
    tiles_[TileIndex(player_.x, player_.y)] = Tile::Floor;
    const Point far = rooms.back().Centre();
    tiles_[TileIndex(far.x, far.y)] = Tile::Floor;
    if (depth_ < kLastDepth) {
      tiles_[TileIndex(far.x, far.y)] = Tile::Stairs;
      AddLamp(far, {0.25F, 0.75F, 1.0F}, 4);
    } else {
      items_.push_back({ItemKind::Sunstone, far});
      AddLamp(far, {1.0F, 0.85F, 0.35F}, 7);
    }

    // Braziers in the corners of some rooms.
    for (const Room& room : rooms) {
      if (Random(0, 99) >= 60) {
        continue;
      }
      const int count = Random(1, 2);
      for (int i = 0; i < count; ++i) {
        const Point at = {Random(0, 1) == 0 ? room.x : room.x + room.w - 1,
                          Random(0, 1) == 0 ? room.y : room.y + room.h - 1};
        if (tiles_[TileIndex(at.x, at.y)] == Tile::Floor && !(at == player_)) {
          tiles_[TileIndex(at.x, at.y)] = Tile::Brazier;
        }
      }
    }
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        if (tiles_[TileIndex(x, y)] == Tile::Brazier) {
          AddLamp({x, y}, {1.0F, 0.5F, 0.16F}, 7);
        }
      }
    }

    // The inhabitants and the loot, away from where the player arrives.
    const int monsters = 5 + depth_ * 3 + (depth_ == kLastDepth ? 4 : 0);
    for (int i = 0; i < monsters; ++i) {
      int kind = 0;
      do {
        // Two throws, keeping the higher: later kinds are more likely.
        kind = std::max(Random(0, kMonsterKinds - 1), Random(0, kMonsterKinds - 1));
      } while (kMonsters[kind].first_depth > depth_);
      const Point at = EmptyTile(rooms.front());
      monsters_.push_back({kind, at, kMonsters[kind].hp, false, 0.F});
    }
    const int potions = Random(1, 2) + (depth_ >= 3 ? 1 : 0);
    for (int i = 0; i < potions; ++i) {
      items_.push_back({ItemKind::Potion, EmptyTile(rooms.front())});
    }
    for (int i = Random(3, 5); i > 0; --i) {
      items_.push_back({ItemKind::Gold, EmptyTile(rooms.front())});
    }
    if (Random(0, 99) < 70) {
      items_.push_back({ItemKind::Blade, EmptyTile(rooms.front())});
    }
    if (Random(0, 99) < 60) {
      items_.push_back({ItemKind::Mail, EmptyTile(rooms.front())});
    }

    Look();
  }

  void Corridor(Point from, Point to) {
    auto dig = [&](int x, int y) {
      if (tiles_[TileIndex(x, y)] == Tile::Wall) {
        tiles_[TileIndex(x, y)] = Tile::Floor;
      }
    };
    const bool across_first = Random(0, 1) == 0;
    const int corner_x = across_first ? to.x : from.x;
    const int corner_y = across_first ? from.y : to.y;
    for (int x = std::min(from.x, to.x); x <= std::max(from.x, to.x); ++x) {
      dig(x, across_first ? from.y : to.y);
    }
    for (int y = std::min(from.y, to.y); y <= std::max(from.y, to.y); ++y) {
      dig(corner_x, y);
    }
    dig(corner_x, corner_y);
  }

  // A floor tile with nothing on it, outside the room the player starts in.
  Point EmptyTile(const Room& avoid) {
    for (int attempt = 0; attempt < 2000; ++attempt) {
      const Point at = {Random(1, kWidth - 2), Random(1, kHeight - 2)};
      const Tile tile = tiles_[TileIndex(at.x, at.y)];
      if (tile != Tile::Floor && tile != Tile::Water) {
        continue;
      }
      if (at.x >= avoid.x - 1 && at.x <= avoid.x + avoid.w &&
          at.y >= avoid.y - 1 && at.y <= avoid.y + avoid.h) {
        continue;
      }
      if (MonsterAt(at) != nullptr || ItemAt(at) != items_.end()) {
        continue;
      }
      return at;
    }
    return player_;
  }

  void AddLamp(Point at, Light colour, int radius) {
    Lamp lamp;
    lamp.at = at;
    lamp.colour = colour;
    lamp.phase = float(Random(0, 628)) / 100.F;
    Cast(at, radius, [&](int x, int y) {
      const float dx = float(x - at.x);
      const float dy = float(y - at.y);
      const float falloff = 1.F - std::sqrt(dx * dx + dy * dy) / float(radius + 1);
      if (falloff > 0.F) {
        lamp.reach.emplace_back(TileIndex(x, y), 1.3F * falloff * std::sqrt(falloff));
      }
    });
    lamps_.push_back(std::move(lamp));
  }

  // -- Sight ---------------------------------------------------------------

  bool Opaque(int x, int y) const {
    return tiles_[TileIndex(x, y)] == Tile::Wall;
  }

  bool Walkable(Point p) const {
    if (!InMap(p.x, p.y)) {
      return false;
    }
    const Tile tile = tiles_[TileIndex(p.x, p.y)];
    return tile != Tile::Wall && tile != Tile::Brazier;
  }

  /// Calls visit(x, y) for every tile in a straight line of sight from the
  /// origin, by recursive shadow casting over the eight octants.
  template <class Visit>
  void Cast(Point origin, int radius, Visit&& visit) const {
    static const int kOctants[4][8] = {
        {1, 0, 0, -1, -1, 0, 0, 1},
        {0, 1, -1, 0, 0, -1, 1, 0},
        {0, 1, 1, 0, 0, -1, -1, 0},
        {1, 0, 0, 1, -1, 0, 0, -1},
    };
    visit(origin.x, origin.y);
    for (int octant = 0; octant < 8; ++octant) {
      CastOctant(origin, radius, 1, 1.F, 0.F, kOctants[0][octant],
                 kOctants[1][octant], kOctants[2][octant], kOctants[3][octant],
                 visit);
    }
  }

  template <class Visit>
  void CastOctant(Point origin, int radius, int row, float start, float end,
                  int xx, int xy, int yx, int yy, Visit& visit) const {
    if (start < end) {
      return;
    }
    float next_start = start;
    bool blocked = false;
    for (int distance = row; distance <= radius && !blocked; ++distance) {
      const int dy = -distance;
      for (int dx = -distance; dx <= 0; ++dx) {
        const int x = origin.x + dx * xx + dy * xy;
        const int y = origin.y + dx * yx + dy * yy;
        const float left = (float(dx) - 0.5F) / (float(dy) + 0.5F);
        const float right = (float(dx) + 0.5F) / (float(dy) - 0.5F);
        if (!InMap(x, y) || start < right) {
          continue;
        }
        if (end > left) {
          break;
        }
        if (dx * dx + dy * dy <= radius * radius) {
          visit(x, y);
        }
        if (blocked) {
          if (Opaque(x, y)) {
            next_start = right;
            continue;
          }
          blocked = false;
          start = next_start;
        } else if (Opaque(x, y) && distance < radius) {
          blocked = true;
          CastOctant(origin, radius, distance + 1, start, left, xx, xy, yx, yy,
                     visit);
          next_start = right;
        }
      }
    }
  }

  // What the player can see from here, and how far everything is.
  void Look() {
    visible_.fill(false);
    Cast(player_, kSightRadius, [&](int x, int y) {
      visible_[TileIndex(x, y)] = true;
      explored_[TileIndex(x, y)] = true;
    });
    for (Monster& m : monsters_) {
      if (visible_[TileIndex(m.at.x, m.at.y)]) {
        m.awake = true;
      }
    }

    // Steps from the player to every tile, for the monsters to follow.
    distance_.fill(-1);
    std::vector<Point> queue = {player_};
    distance_[TileIndex(player_.x, player_.y)] = 0;
    for (size_t head = 0; head < queue.size(); ++head) {
      const Point p = queue[head];
      for (const Point& step : kSteps) {
        const Point next = {p.x + step.x, p.y + step.y};
        if (Walkable(next) && distance_[TileIndex(next.x, next.y)] < 0) {
          distance_[TileIndex(next.x, next.y)] = distance_[TileIndex(p.x, p.y)] + 1;
          queue.push_back(next);
        }
      }
    }
  }

  // -- Turns ---------------------------------------------------------------

  Monster* MonsterAt(Point p) {
    for (Monster& m : monsters_) {
      if (m.at == p) {
        return &m;
      }
    }
    return nullptr;
  }

  std::vector<Item>::iterator ItemAt(Point p) {
    return std::find_if(items_.begin(), items_.end(),
                        [&](const Item& item) { return item.at == p; });
  }

  void Float(Point at, const std::string& text, Color colour) {
    floaters_.push_back({at, text, colour, 0.F});
  }

  // The player moves a step, or attacks what stands there.
  void Step(Point step) {
    const Point to = {player_.x + step.x, player_.y + step.y};
    if (Monster* m = MonsterAt(to)) {
      const MonsterKind& kind = kMonsters[m->kind];
      const int damage = std::max(1, attack_ + Random(0, 2) - kind.defence);
      m->hp -= damage;
      m->flash = 0.18F;
      m->awake = true;
      Float(to, std::to_string(damage), Color::RGB(255, 235, 150));
      if (m->hp <= 0) {
        Say(std::string("You kill the ") + kind.name + ".");
        xp_ += kind.xp;
        monsters_.erase(monsters_.begin() + (m - monsters_.data()));
        while (xp_ >= level_ * 12) {
          xp_ -= level_ * 12;
          ++level_;
          max_hp_ += 5;
          hp_ = std::min(max_hp_, hp_ + 8);
          ++attack_;
          Say("You reach level " + std::to_string(level_) + ".");
          Float(player_, "level!", Color::RGB(150, 255, 170));
        }
      }
      EndTurn();
      return;
    }
    if (!Walkable(to)) {
      return;  // A wall: no turn is spent.
    }
    player_ = to;
    PickUp();
    if (mode_ == Mode::Won) {
      return;
    }
    if (tiles_[TileIndex(to.x, to.y)] == Tile::Stairs && !demo_game_) {
      Say("Stairs lead down. Press Enter to take them.");
    }
    EndTurn();
  }

  void PickUp() {
    const auto item = ItemAt(player_);
    if (item == items_.end()) {
      return;
    }
    switch (item->kind) {
      case ItemKind::Potion:
        ++potions_;
        Say("You pick up a potion.");
        break;
      case ItemKind::Gold: {
        const int amount = Random(4, 10) * depth_;
        gold_ += amount;
        Say("You pick up " + std::to_string(amount) + " gold.");
        break;
      }
      case ItemKind::Blade:
        ++attack_;
        Say("A sharper blade: attack " + std::to_string(attack_) + ".");
        break;
      case ItemKind::Mail:
        ++defence_;
        Say("A coat of mail: armour " + std::to_string(defence_) + ".");
        break;
      case ItemKind::Sunstone:
        Say("The Sunstone is yours, and the dark draws back.");
        mode_ = Mode::Won;
        since_step_ = 0.F;
        break;
    }
    items_.erase(item);
  }

  void Drink() {
    if (potions_ == 0) {
      Say("You have no potion.");
      return;
    }
    if (hp_ == max_hp_) {
      Say("You are not hurt.");
      return;
    }
    --potions_;
    const int before = hp_;
    hp_ = std::min(max_hp_, hp_ + 15);
    Say("You drink a potion.");
    Float(player_, "+" + std::to_string(hp_ - before), Color::RGB(150, 255, 170));
    EndTurn();
  }

  void Descend() {
    if (tiles_[TileIndex(player_.x, player_.y)] != Tile::Stairs) {
      Say("There are no stairs here.");
      return;
    }
    ++depth_;
    Say(depth_ == kLastDepth ? "The last level. The Sunstone is near."
                             : "You climb down to depth " +
                                   std::to_string(depth_) + ".");
    NewLevel();
  }

  // The monsters take their turn.
  void EndTurn() {
    ++turn_;
    if (turn_ % 12 == 0 && hp_ < max_hp_) {
      ++hp_;
    }
    Look();
    for (size_t i = 0; i < monsters_.size() && mode_ != Mode::Dead; ++i) {
      const int speed = kMonsters[monsters_[i].kind].speed;
      const int moves = speed == 2 ? 2 : (speed == 0 && turn_ % 2 == 0) ? 0 : 1;
      for (int move = 0; move < moves && mode_ != Mode::Dead; ++move) {
        Act(monsters_[i]);
      }
    }
  }

  void Act(Monster& m) {
    const MonsterKind& kind = kMonsters[m.kind];
    const int dx = std::abs(m.at.x - player_.x);
    const int dy = std::abs(m.at.y - player_.y);
    if (m.awake && std::max(dx, dy) == 1) {
      const int damage = std::max(1, kind.attack + Random(-1, 1) - defence_);
      hp_ -= damage;
      hurt_ = 0.2F;
      Float(player_, "-" + std::to_string(damage), Color::RGB(255, 110, 100));
      if (hp_ <= 0) {
        hp_ = 0;
        Say(std::string("The ") + kind.name + " kills you on depth " +
            std::to_string(depth_) + ".");
        mode_ = Mode::Dead;
        since_step_ = 0.F;
      }
      return;
    }

    // Asleep, it mostly stays put. A bat flutters. The rest close in along
    // the shortest way.
    Point best = m.at;
    const bool wander = !m.awake ? Random(0, 4) == 0
                                 : kind.erratic && Random(0, 1) == 0;
    if (wander) {
      const Point step = kSteps[Random(0, 7)];
      best = {m.at.x + step.x, m.at.y + step.y};
    } else if (m.awake) {
      int nearest = distance_[TileIndex(m.at.x, m.at.y)];
      for (const Point& step : kSteps) {
        const Point next = {m.at.x + step.x, m.at.y + step.y};
        if (!Walkable(next) || MonsterAt(next) != nullptr) {
          continue;
        }
        const int d = distance_[TileIndex(next.x, next.y)];
        if (d >= 0 && (nearest < 0 || d < nearest)) {
          nearest = d;
          best = next;
        }
      }
    }
    if (Walkable(best) && MonsterAt(best) == nullptr && !(best == player_)) {
      m.at = best;
    }
  }

  // -- The demo's player ---------------------------------------------------

  // The first step of a shortest path, over tiles already seen, to the
  // nearest tile that is a goal. {0, 0} when there is none.
  template <class Goal>
  Point StepToward(Goal&& goal) const {
    std::array<int, kTiles> parent;
    parent.fill(-1);
    std::vector<Point> queue = {player_};
    parent[TileIndex(player_.x, player_.y)] = int(TileIndex(player_.x, player_.y));
    for (size_t head = 0; head < queue.size(); ++head) {
      const Point p = queue[head];
      if (head > 0 && goal(p)) {
        // Walk back to the tile next to the player.
        size_t at = TileIndex(p.x, p.y);
        while (parent[at] != int(TileIndex(player_.x, player_.y))) {
          at = size_t(parent[at]);
        }
        return {int(at) % kWidth - player_.x, int(at) / kWidth - player_.y};
      }
      for (const Point& step : kSteps) {
        const Point next = {p.x + step.x, p.y + step.y};
        if (Walkable(next) && explored_[TileIndex(next.x, next.y)] &&
            parent[TileIndex(next.x, next.y)] < 0) {
          parent[TileIndex(next.x, next.y)] = int(TileIndex(p.x, p.y));
          queue.push_back(next);
        }
      }
    }
    return {0, 0};
  }

  void DemoStep() {
    if (hp_ * 100 <= max_hp_ * 40 && potions_ > 0) {
      Drink();
      return;
    }
    // Fight what is in reach, the weakest first.
    Monster* target = nullptr;
    for (Monster& m : monsters_) {
      if (std::max(std::abs(m.at.x - player_.x), std::abs(m.at.y - player_.y)) == 1 &&
          (target == nullptr || m.hp < target->hp)) {
        target = &m;
      }
    }
    if (target != nullptr) {
      Step({target->at.x - player_.x, target->at.y - player_.y});
      return;
    }

    auto seen_monster = [&](Point p) {
      return visible_[TileIndex(p.x, p.y)] &&
             std::any_of(monsters_.begin(), monsters_.end(),
                         [&](const Monster& m) { return m.at == p; });
    };
    auto item = [&](Point p) {
      return std::any_of(items_.begin(), items_.end(),
                         [&](const Item& i) { return i.at == p; });
    };
    auto frontier = [&](Point p) {
      for (const Point& step : kSteps) {
        if (InMap(p.x + step.x, p.y + step.y) &&
            !explored_[TileIndex(p.x + step.x, p.y + step.y)]) {
          return true;
        }
      }
      return false;
    };
    auto stairs = [&](Point p) {
      return tiles_[TileIndex(p.x, p.y)] == Tile::Stairs;
    };

    Point step = StepToward(seen_monster);
    if (step == Point{}) {
      step = StepToward(item);
    }
    if (step == Point{}) {
      step = StepToward(frontier);
    }
    if (step == Point{}) {
      if (stairs(player_)) {
        Descend();
        return;
      }
      step = StepToward(stairs);
    }
    if (step == Point{}) {
      EndTurn();  // Nothing to do but wait.
      return;
    }
    Step(step);
  }

  // -- Drawing -------------------------------------------------------------

  std::string Banner() const {
    switch (mode_) {
      case Mode::Dead:
        return demo_game_ ? "the demo's hero has died"
                          : "YOU DIED   press Enter to try again";
      case Mode::Won:
        return demo_game_ ? "the demo's hero has the Sunstone"
                          : "YOU WIN   press Enter to play again";
      case Mode::Demo:
      case Mode::Playing:
        break;
    }
    return "";
  }

  // A steady number from 0 to 1 for each tile, to roughen the stone.
  static float Grain(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393U + uint32_t(y) * 668265263U;
    h = (h ^ (h >> 13)) * 1274126177U;
    return float((h ^ (h >> 16)) & 1023U) / 1023.F;
  }

  static float Flicker(float clock, float phase) {
    return 1.F + 0.10F * std::sin(clock * 9.F + phase) +
           0.06F * std::sin(clock * 21.F + phase * 2.3F);
  }

  void Draw(Canvas& c) {
    const int view_w = c.width() / 4;  // In tiles: two cells, four dots.
    const int view_h = c.height() / 4;
    // The player in the middle, without showing more of the outside than
    // need be; a map smaller than the view is centred.
    auto camera = [](int player, int view, int size) {
      return size <= view ? -(view - size) / 2
                          : std::clamp(player - view / 2, 0, size - view);
    };
    const int left = camera(player_.x, view_w, kWidth);
    const int top = camera(player_.y, view_h, kHeight);

    // The dark: the terminal's own background may be any colour.
    const std::string row(size_t(c.width() / 2), ' ');
    for (int y = 0; y < view_h; ++y) {
      c.DrawText(0, y * 4, row, [](Cell& cell) {
        cell.background_color = Color::RGB(5, 6, 10);
      });
    }

    // The light on every tile.
    light_.fill(Light{});
    for (const Lamp& lamp : lamps_) {
      const Light colour = lamp.colour * Flicker(clock_, lamp.phase);
      for (const auto& [index, strength] : lamp.reach) {
        light_[index] += colour * strength;
      }
    }
    const Light torch = Light{1.0F, 0.74F, 0.45F} * Flicker(clock_, 0.F);
    for (int y = player_.y - kSightRadius; y <= player_.y + kSightRadius; ++y) {
      for (int x = player_.x - kSightRadius; x <= player_.x + kSightRadius; ++x) {
        if (!InMap(x, y) || !visible_[TileIndex(x, y)]) {
          continue;
        }
        const float dx = float(x - player_.x);
        const float dy = float(y - player_.y);
        const float falloff =
            std::max(0.F, 1.F - std::sqrt(dx * dx + dy * dy) / float(kSightRadius));
        // Bright at hand, and never quite dark where the player can see.
        light_[TileIndex(x, y)] += torch * (0.22F + 1.2F * falloff * std::sqrt(falloff));
      }
    }

    // Each depth has its own stone.
    static const Light kStone[kLastDepth] = {
        {1.00F, 0.92F, 0.80F}, {0.78F, 1.00F, 0.78F}, {0.76F, 0.88F, 1.10F},
        {1.00F, 0.78F, 1.08F}, {1.12F, 0.76F, 0.70F},
    };
    const Light stone = kStone[size_t(std::clamp(depth_, 1, kLastDepth) - 1)];
    const Light ambient = {0.09F, 0.10F, 0.14F};

    for (int ty = 0; ty < view_h; ++ty) {
      for (int tx = 0; tx < view_w; ++tx) {
        const int x = left + tx;
        const int y = top + ty;
        if (!InMap(x, y) || !explored_[TileIndex(x, y)]) {
          continue;
        }
        const Tile tile = tiles_[TileIndex(x, y)];
        const bool seen = visible_[TileIndex(x, y)];
        const float grain = 0.86F + 0.28F * Grain(x, y);
        Light light = light_[TileIndex(x, y)];
        light += ambient;

        std::string glyph = "  ";
        Color fg = Color::RGB(60, 64, 84);
        Color bg = Color::RGB(11, 12, 18);
        bool strong = false;
        if (!seen) {
          // Remembered, in a flat dusk.
          if (tile == Tile::Wall) {
            bg = Color::RGB(uint8_t(30 * grain), uint8_t(32 * grain),
                            uint8_t(46 * grain));
          } else if (tile == Tile::Stairs) {
            glyph = "> ";
            fg = Color::RGB(70, 120, 150);
          } else if (tile == Tile::Brazier) {
            glyph = "& ";
            fg = Color::RGB(120, 80, 50);
          } else if (tile == Tile::Water) {
            glyph = "~ ";
            fg = Color::RGB(40, 60, 100);
          } else if (Grain(x + 7, y + 3) < 0.5F) {
            glyph = "· ";
          }
        } else {
          const Light floor = stone * (128.F * grain);
          switch (tile) {
            case Tile::Wall:
              bg = Lit(stone * (170.F * grain), light);
              break;
            case Tile::Floor:
              bg = Lit(floor, light, 0.58F);
              fg = Lit(floor, light, 1.1F);
              if (Grain(x + 7, y + 3) < 0.5F) {
                glyph = "· ";
              }
              break;
            case Tile::Water: {
              const float ripple =
                  0.85F + 0.25F * std::sin(clock_ * 2.2F + float(x) * 0.9F +
                                           float(y) * 1.7F);
              const Light water = Light{40.F, 95.F, 170.F} * ripple;
              bg = Lit(water, light, 0.9F);
              fg = Lit(water, light, 1.8F);
              glyph = std::sin(clock_ * 1.3F + float(x * 3 + y * 5)) > 0.F ? "~ "
                                                                           : " ~";
              break;
            }
            case Tile::Stairs:
              bg = Lit(floor, light, 0.58F);
              fg = Color::RGB(120, 220, 255);
              glyph = "> ";
              strong = true;
              break;
            case Tile::Brazier: {
              bg = Lit(floor, light, 0.58F);
              const float f = Flicker(clock_, float(x + y));
              fg = Color::RGB(255, uint8_t(std::clamp(170.F * f, 0.F, 255.F)),
                              uint8_t(std::clamp(50.F * f, 0.F, 255.F)));
              glyph = "& ";
              strong = true;
              break;
            }
          }
        }
        c.DrawText(tx * 4, ty * 4, glyph, [&](Cell& cell) {
          cell.foreground_color = fg;
          cell.background_color = bg;
          cell.bold = strong;
        });
      }
    }

    // Things on the floor, then the creatures. Each keeps
    // the lit background of its tile.
    auto put = [&](Point at, char glyph, Color colour, bool has_bg, Color bg) {
      const int tx = at.x - left;
      const int ty = at.y - top;
      if (tx < 0 || ty < 0 || tx >= view_w || ty >= view_h) {
        return;
      }
      c.DrawText(tx * 4, ty * 4, std::string(1, glyph), [&](Cell& cell) {
        cell.foreground_color = colour;
        cell.bold = true;
        if (has_bg) {
          cell.background_color = bg;
        }
      });
    };
    for (const Item& item : items_) {
      if (!explored_[TileIndex(item.at.x, item.at.y)]) {
        continue;
      }
      const bool seen = visible_[TileIndex(item.at.x, item.at.y)];
      char glyph = '$';
      Color colour = Color::RGB(255, 215, 80);
      switch (item.kind) {
        case ItemKind::Potion:
          glyph = '!';
          colour = Color::RGB(255, 110, 190);
          break;
        case ItemKind::Gold:
          break;
        case ItemKind::Blade:
          glyph = '/';
          colour = Color::RGB(200, 225, 255);
          break;
        case ItemKind::Mail:
          glyph = ']';
          colour = Color::RGB(170, 200, 230);
          break;
        case ItemKind::Sunstone:
          glyph = '*';
          colour = Color::RGB(255, 240, 150);
          break;
      }
      put(item.at, glyph, seen ? colour : Color::RGB(90, 94, 120), false, {});
    }
    for (const Monster& m : monsters_) {
      if (!visible_[TileIndex(m.at.x, m.at.y)]) {
        continue;
      }
      const MonsterKind& kind = kMonsters[m.kind];
      put(m.at, kind.glyph, Color::RGB(kind.r, kind.g, kind.b), m.flash > 0.F,
          Color::RGB(200, 40, 40));
    }

    for (const Floater& f : floaters_) {
      const int tx = f.at.x - left;
      const int ty = f.at.y - top - 1 - int(f.age * 4.F);
      if (tx < 0 || ty < 0 || tx >= view_w || ty >= view_h) {
        continue;
      }
      c.DrawText(tx * 4, ty * 4, f.text, [&](Cell& cell) {
        cell.foreground_color = f.colour;
        cell.bold = true;
      });
    }
    // Last, so that nothing hides the player.
    put(player_, '@',
        mode_ == Mode::Dead ? Color::RGB(160, 60, 60) : Color::RGB(255, 255, 255),
        hurt_ > 0.F, Color::RGB(200, 40, 40));
  }

  Mode mode_ = Mode::Demo;
  bool demo_game_ = true;  // This game was started by the demo.
  int depth_ = 1;
  int level_ = 1;
  int xp_ = 0;
  int gold_ = 0;
  int hp_ = 30;
  int max_hp_ = 30;
  int attack_ = 4;
  int defence_ = 0;
  int potions_ = 1;
  int turn_ = 0;
  Point player_;

  std::array<Tile, kTiles> tiles_{};
  std::array<bool, kTiles> explored_{};
  std::array<bool, kTiles> visible_{};
  std::array<int, kTiles> distance_{};  // Steps from the player, or -1.
  std::array<Light, kTiles> light_{};
  std::vector<Monster> monsters_;
  std::vector<Item> items_;
  std::vector<Lamp> lamps_;
  std::vector<Floater> floaters_;
  std::deque<std::string> messages_;

  float clock_ = 0.F;
  float since_step_ = 0.F;
  float hurt_ = 0.F;
  std::mt19937 random_{std::random_device{}()};
};

}  // namespace

int main() {
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<Rogue>());
  return 0;
}
