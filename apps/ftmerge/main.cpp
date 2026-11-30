// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftmerge/main.cpp
/// A sliding-tile merge puzzle with animated tiles.
///
/// Slide every tile one way; two equal tiles that meet become one tile of
/// twice the value. Reach 2048, then keep going. `ftmerge 5` plays on a 5x5
/// board (3 to 6 are accepted).
///
/// The game starts in a self-playing demo; press Enter (or move) to take
/// over. Arrow keys, WASD or hjkl move, q quits.
///
/// The tiles are drawn with Canvas::DrawText, which places text at any
/// character position: that is what lets them slide between the slots.

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "ftxui/component/animation.hpp"
#include "ftxui/component/app.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/component_base.hpp"
#include "ftxui/component/event.hpp"
#include "ftxui/dom/canvas.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/screen/cell.hpp"
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

// Sizes in characters.
constexpr int kTileWidth = 8;
constexpr int kTileHeight = 3;
constexpr int kGapX = 2;
constexpr int kGapY = 1;

constexpr float kSlideTime = 0.10F;
constexpr float kPopTime = 0.14F;

constexpr int kGoal = 11;  // 2^11 = 2048

enum class Mode { Demo, Playing };
enum class Direction { Left, Right, Up, Down };

// A tile on its way from one slot to another.
struct Slide {
  int exponent = 0;
  int from_row = 0;
  int from_column = 0;
  int to_row = 0;
  int to_column = 0;
};

Color TileColor(int exponent) {
  if (exponent >= kGoal) {
    return Color::RGB(255, 215, 80);
  }
  // A walk around the colour wheel, one step per doubling.
  return Color::HSV(uint8_t((140 + 19 * exponent) % 256), 150, 215);
}

class MergeGame : public ComponentBase {
 public:
  explicit MergeGame(int size) : size_(size) { Reset(Mode::Demo); }

  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    const int width = size_ * (kTileWidth + kGapX) + kGapX;
    const int height = size_ * (kTileHeight + kGapY) + kGapY;
    Canvas c(width * 2, height * 4);
    Fill(c, 0, 0, width, height, Color::RGB(28, 30, 38));
    for (int row = 0; row < size_; ++row) {
      for (int column = 0; column < size_; ++column) {
        Fill(c, SlotX(float(column)), SlotY(float(row)), kTileWidth,
             kTileHeight, Color::RGB(46, 49, 62));
      }
    }
    if (slide_clock_ < kSlideTime) {
      DrawSliding(c);
    } else {
      DrawSettled(c);
    }

    Element board = canvas(std::move(c));
    const std::string banner = Banner();
    if (!banner.empty()) {
      board = dbox({
          board,
          text(" " + banner + " ") | bold | color(Color::RGB(0, 0, 0)) |
              bgcolor(Color::RGB(255, 215, 80)) | center,
      });
    }

    return vbox({
               hbox({
                   text(" ftmerge ") | bold | color(Color::RGB(255, 215, 80)),
                   text(mode_ == Mode::Demo ? " DEMO  press Enter to play "
                                            : "") |
                       bold | color(Color::RGB(0, 0, 0)) |
                       bgcolor(Color::RGB(255, 215, 80)),
                   filler(),
                   text("  score " + std::to_string(score_)) | bold,
                   text("   best " + std::to_string(best_) + " ") | dim,
               }),
               board | border | hcenter,
               text(" arrows / WASD move   Enter new game   q quit ") | dim |
                   hcenter,
           }) |
           center;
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
    if (event == Event::Return || event == Event::Character(' ')) {
      Reset(Mode::Playing);
      return true;
    }

    Direction direction;
    if (event == Event::ArrowLeft || event == Event::Character('a') ||
        event == Event::Character('h')) {
      direction = Direction::Left;
    } else if (event == Event::ArrowRight || event == Event::Character('d') ||
               event == Event::Character('l')) {
      direction = Direction::Right;
    } else if (event == Event::ArrowUp || event == Event::Character('w') ||
               event == Event::Character('k')) {
      direction = Direction::Up;
    } else if (event == Event::ArrowDown || event == Event::Character('s') ||
               event == Event::Character('j')) {
      direction = Direction::Down;
    } else {
      return false;
    }

    if (mode_ == Mode::Demo) {
      Reset(Mode::Playing);
    }
    announce_goal_ = false;
    Move(direction);
    return true;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.1F);
    if (slide_clock_ < kSlideTime) {
      slide_clock_ += dt;
    } else {
      pop_clock_ += dt;
    }

    if (mode_ != Mode::Demo) {
      return;
    }
    demo_clock_ += dt;
    if (stuck_) {
      if (demo_clock_ > 2.5F) {
        Reset(Mode::Demo);
      }
      return;
    }
    if (demo_clock_ > 0.32F) {
      demo_clock_ = 0.F;
      // Keep the large tiles in one corner: prefer down, then left.
      for (Direction d : {Direction::Down, Direction::Left, Direction::Right,
                          Direction::Up}) {
        if (Move(d)) {
          break;
        }
      }
    }
  }

 private:
  int& At(int row, int column) { return board_[size_t(row * size_ + column)]; }
  int At(int row, int column) const {
    return board_[size_t(row * size_ + column)];
  }

  void Reset(Mode mode) {
    mode_ = mode;
    board_.assign(size_t(size_ * size_), 0);
    merged_.assign(board_.size(), false);
    slides_.clear();
    score_ = 0;
    stuck_ = false;
    reached_goal_ = false;
    announce_goal_ = false;
    spawned_ = -1;
    slide_clock_ = kSlideTime;
    pop_clock_ = kPopTime;
    demo_clock_ = 0.F;
    Spawn();
    Spawn();
    spawned_ = -1;
  }

  void Spawn() {
    std::vector<int> free_slots;
    for (int i = 0; i < int(board_.size()); ++i) {
      if (board_[size_t(i)] == 0) {
        free_slots.push_back(i);
      }
    }
    if (free_slots.empty()) {
      return;
    }
    std::uniform_int_distribution<size_t> pick(0, free_slots.size() - 1);
    std::uniform_int_distribution<int> ten(0, 9);
    spawned_ = free_slots[pick(random_)];
    board_[size_t(spawned_)] = ten(random_) == 0 ? 2 : 1;
  }

  // The slot that is `i` places from the edge the tiles slide towards, on
  // line `line`.
  void Slot(Direction direction, int line, int i, int* row, int* column) const {
    switch (direction) {
      case Direction::Left:
        *row = line;
        *column = i;
        break;
      case Direction::Right:
        *row = line;
        *column = size_ - 1 - i;
        break;
      case Direction::Up:
        *row = i;
        *column = line;
        break;
      case Direction::Down:
        *row = size_ - 1 - i;
        *column = line;
        break;
    }
  }

  /// Slides the board. Returns false, and changes nothing, if no tile can
  /// move that way.
  bool Move(Direction direction) {
    std::vector<int> next(board_.size(), 0);
    std::vector<bool> merged(board_.size(), false);
    std::vector<Slide> slides;
    int gained = 0;
    bool changed = false;

    for (int line = 0; line < size_; ++line) {
      int filled = 0;  // Slots already taken on this line, from the edge.
      for (int i = 0; i < size_; ++i) {
        int row = 0;
        int column = 0;
        Slot(direction, line, i, &row, &column);
        const int exponent = At(row, column);
        if (exponent == 0) {
          continue;
        }
        int to_row = 0;
        int to_column = 0;
        if (filled > 0) {
          Slot(direction, line, filled - 1, &to_row, &to_column);
          const size_t previous = size_t(to_row * size_ + to_column);
          if (next[previous] == exponent && !merged[previous]) {
            next[previous] = exponent + 1;
            merged[previous] = true;
            gained += 1 << (exponent + 1);
            slides.push_back({exponent, row, column, to_row, to_column});
            changed = true;
            continue;
          }
        }
        Slot(direction, line, filled, &to_row, &to_column);
        next[size_t(to_row * size_ + to_column)] = exponent;
        slides.push_back({exponent, row, column, to_row, to_column});
        changed = changed || i != filled;
        ++filled;
      }
    }
    if (!changed) {
      return false;
    }

    board_ = next;
    merged_ = merged;
    slides_ = slides;
    score_ += gained;
    best_ = std::max(best_, score_);
    slide_clock_ = 0.F;
    pop_clock_ = 0.F;
    Spawn();

    if (!reached_goal_ &&
        *std::max_element(board_.begin(), board_.end()) >= kGoal) {
      reached_goal_ = true;
      announce_goal_ = true;
    }
    stuck_ = !CanMove();
    demo_clock_ = 0.F;
    return true;
  }

  bool CanMove() const {
    for (int row = 0; row < size_; ++row) {
      for (int column = 0; column < size_; ++column) {
        const int exponent = At(row, column);
        if (exponent == 0) {
          return true;
        }
        if (column + 1 < size_ && At(row, column + 1) == exponent) {
          return true;
        }
        if (row + 1 < size_ && At(row + 1, column) == exponent) {
          return true;
        }
      }
    }
    return false;
  }

  std::string Banner() const {
    if (stuck_) {
      return mode_ == Mode::Demo ? "NO MOVES LEFT"
                                 : "NO MOVES LEFT   press Enter to play again";
    }
    if (announce_goal_ && mode_ != Mode::Demo) {
      return "2048!   keep going";
    }
    return "";
  }

  // Character position of a slot. Rows and columns may be fractional while
  // a tile slides.
  static int SlotX(float column) {
    return int(float(kGapX) + column * float(kTileWidth + kGapX) + 0.5F);
  }
  static int SlotY(float row) {
    return int(float(kGapY) + row * float(kTileHeight + kGapY) + 0.5F);
  }

  static void Fill(Canvas& c,
                   int x,
                   int y,
                   int width,
                   int height,
                   const Color& background) {
    if (width <= 0) {
      return;
    }
    const std::string blank(size_t(width), ' ');
    for (int dy = 0; dy < height; ++dy) {
      c.DrawText(x * 2, (y + dy) * 4, blank, [&](Cell& cell) {
        cell.background_color = background;
      });
    }
  }

  // Draws one tile with its top-left corner at character (x, y). `grow`
  // widens it by that many characters on each side (negative shrinks it).
  static void DrawTile(Canvas& c, int exponent, int x, int y, int grow) {
    const Color background = TileColor(exponent);
    if (grow < 0) {
      // A tile that is appearing: only its middle row, narrowed.
      Fill(c, x - grow, y + 1, kTileWidth + 2 * grow, 1, background);
      return;
    }
    Fill(c, x - grow, y, kTileWidth + 2 * grow, kTileHeight, background);
    const std::string label = std::to_string(1 << exponent);
    const int label_x = x + (kTileWidth - int(label.size())) / 2;
    c.DrawText(label_x * 2, (y + 1) * 4, label, [&](Cell& cell) {
      cell.background_color = background;
      cell.foreground_color = Color::RGB(0, 0, 0);
      cell.bold = true;
    });
  }

  void DrawSliding(Canvas& c) const {
    float t = slide_clock_ / kSlideTime;
    t = 1.F - (1.F - t) * (1.F - t);  // Ease out.
    for (const Slide& slide : slides_) {
      const float row =
          float(slide.from_row) + t * float(slide.to_row - slide.from_row);
      const float column = float(slide.from_column) +
                           t * float(slide.to_column - slide.from_column);
      DrawTile(c, slide.exponent, SlotX(column), SlotY(row), 0);
    }
  }

  void DrawSettled(Canvas& c) const {
    const bool popping = pop_clock_ < kPopTime;
    for (int row = 0; row < size_; ++row) {
      for (int column = 0; column < size_; ++column) {
        const int exponent = At(row, column);
        if (exponent == 0) {
          continue;
        }
        const int i = row * size_ + column;
        int grow = 0;
        if (popping && merged_[size_t(i)]) {
          grow = 1;  // A merged tile swells for a moment.
        } else if (popping && i == spawned_ && pop_clock_ < kPopTime / 2) {
          grow = -2;  // A new tile grows in.
        }
        DrawTile(c, exponent, SlotX(float(column)), SlotY(float(row)), grow);
      }
    }
  }

  const int size_;
  Mode mode_ = Mode::Demo;
  std::vector<int> board_;    // Exponents: 0 is empty, 1 is "2", 2 is "4"...
  std::vector<bool> merged_;  // Slots where the last move merged two tiles.
  std::vector<Slide> slides_;
  int spawned_ = -1;  // Slot of the tile the last move added.
  int score_ = 0;
  int best_ = 0;
  bool stuck_ = false;
  bool reached_goal_ = false;
  bool announce_goal_ = false;
  float slide_clock_ = kSlideTime;
  float pop_clock_ = kPopTime;
  float demo_clock_ = 0.F;
  std::mt19937 random_{std::random_device{}()};
};

}  // namespace

int main(int argc, char** argv) {
  int size = 4;
  if (argc > 1) {
    size = std::clamp(std::atoi(argv[1]), 3, 6);
  }
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<MergeGame>(size));
  return 0;
}
