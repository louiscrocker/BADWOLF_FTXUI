// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftlife/main.cpp
/// Conway's Game of Life, one cell per braille dot.
///
/// The world fills the terminal (eight cells per character) and wraps at the
/// edges. Cells are coloured by how long they have been alive: new growth is
/// white, settled structures turn blue, then violet.
///
/// Space pauses, n steps once, +/- change the speed, r reseeds at random,
/// c clears, 1-5 load a pattern, the mouse draws cells, q quits.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "ftxui/component/animation.hpp"
#include "ftxui/component/app.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/component_base.hpp"
#include "ftxui/component/event.hpp"
#include "ftxui/component/mouse.hpp"
#include "ftxui/dom/canvas.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/screen/box.hpp"
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

using Pattern = std::vector<std::string>;

const Pattern kGliderGun = {
    "........................O...........",
    "......................O.O...........",
    "............OO......OO............OO",
    "...........O...O....OO............OO",
    "OO........O.....O...OO..............",
    "OO........O...O.OO....O.O...........",
    "..........O.....O.......O...........",
    "...........O...O....................",
    "............OO......................",
};

const Pattern kPulsar = {
    "..OOO...OOO..", ".............", "O....O.O....O", "O....O.O....O",
    "O....O.O....O", "..OOO...OOO..", ".............", "..OOO...OOO..",
    "O....O.O....O", "O....O.O....O", "O....O.O....O", ".............",
    "..OOO...OOO..",
};

const Pattern kAcorn = {
    ".O.....",
    "...O...",
    "OO..OOO",
};

const Pattern kRPentomino = {
    ".OO",
    "OO.",
    ".O.",
};

const Pattern kSpaceship = {
    ".O..O",
    "O....",
    "O...O",
    "OOOO.",
};

constexpr int kRates[] = {2, 5, 10, 20, 30, 60, 120, 240};
constexpr int kRateCount = int(sizeof(kRates) / sizeof(kRates[0]));

class Life : public ComponentBase {
 public:
  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    auto world = canvas([this](Canvas& c) {
      Resize(c.width(), c.height());
      Draw(c);
    });

    const std::string stats =
        "gen " + std::to_string(generation_) + "   alive " +
        std::to_string(population_) + "   " + std::to_string(width_) + "x" +
        std::to_string(height_) + " cells   " +
        std::to_string(int(measured_rate_ + 0.5F)) + " gen/s   step " +
        std::to_string(int(step_microseconds_ + 0.5F)) + " us ";

    return vbox({
        hbox({
            text(" ftlife ") | bold | color(Color::RGB(120, 220, 255)),
            text(paused_ ? " PAUSED " : "") | bold | color(Color::RGB(0, 0, 0)) |
                bgcolor(Color::RGB(120, 220, 255)),
            filler(),
            text(stats) | dim,
        }),
        world | flex | reflect(box_),
        text(" space pause  n step  +/- speed  r random  c clear  "
             "1-5 patterns  q quit ") |
            dim,
    });
  }

  bool OnEvent(Event event) override {
    if (event.is_mouse()) {
      return OnMouse(event.mouse());
    }
    if (event == Event::Character('q') || event == Event::Escape) {
      if (App* app = App::Active()) {
        app->Exit();
      }
      return true;
    }
    if (event == Event::Character(' ') || event == Event::Character('p')) {
      paused_ = !paused_;
      return true;
    }
    if (event == Event::Character('n')) {
      paused_ = true;
      Step();
      return true;
    }
    if (event == Event::Character('+') || event == Event::Character('=')) {
      rate_ = std::min(rate_ + 1, kRateCount - 1);
      return true;
    }
    if (event == Event::Character('-') || event == Event::Character('_')) {
      rate_ = std::max(rate_ - 1, 0);
      return true;
    }
    if (event == Event::Character('r')) {
      Randomize();
      return true;
    }
    if (event == Event::Character('c')) {
      Clear();
      return true;
    }
    if (event == Event::Character('1')) {
      Clear();
      Stamp(kGliderGun, 4, 4);
      return true;
    }
    if (event == Event::Character('2')) {
      Clear();
      // A field of pulsars.
      for (int y = 6; y + 13 < height_; y += 22) {
        for (int x = 6; x + 13 < width_; x += 22) {
          Stamp(kPulsar, x, y);
        }
      }
      return true;
    }
    if (event == Event::Character('3')) {
      Clear();
      Stamp(kAcorn, width_ / 2 - 3, height_ / 2 - 1);
      return true;
    }
    if (event == Event::Character('4')) {
      Clear();
      Stamp(kRPentomino, width_ / 2 - 1, height_ / 2 - 1);
      return true;
    }
    if (event == Event::Character('5')) {
      Clear();
      // A fleet of spaceships.
      for (int y = 4; y + 4 < height_; y += 10) {
        Stamp(kSpaceship, (y * 3) % std::max(width_ - 6, 1), y);
      }
      return true;
    }
    return false;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.1F);
    if (paused_ || width_ == 0) {
      return;
    }

    pending_ += dt * float(kRates[rate_]);
    int steps = int(pending_);
    pending_ -= float(steps);
    steps = std::min(steps, 16);  // Never hold a frame for long.
    for (int i = 0; i < steps; ++i) {
      Step();
    }
    if (dt > 0.F) {
      measured_rate_ += 0.1F * (float(steps) / dt - measured_rate_);
    }

    // A random world that has settled into still lifes and blinkers starts
    // over. A world the user set up is left alone.
    if (reseed_when_settled_ && settled_for_ > 150) {
      Randomize();
    }
  }

 private:
  size_t Index(int x, int y) const { return size_t(y * width_ + x); }

  void Resize(int width, int height) {
    if (width == width_ && height == height_) {
      return;
    }
    if (width <= 0 || height <= 0) {
      return;
    }
    const bool first = width_ == 0;
    std::vector<uint8_t> cells(size_t(width * height), 0);
    std::vector<uint8_t> age(cells.size(), 0);
    for (int y = 0; y < std::min(height, height_); ++y) {
      for (int x = 0; x < std::min(width, width_); ++x) {
        cells[size_t(y * width + x)] = cells_[Index(x, y)];
        age[size_t(y * width + x)] = age_[Index(x, y)];
      }
    }
    width_ = width;
    height_ = height;
    cells_ = cells;
    age_ = age;
    next_.assign(cells_.size(), 0);
    if (first) {
      Randomize();
    }
  }

  void Clear() {
    std::fill(cells_.begin(), cells_.end(), uint8_t(0));
    std::fill(age_.begin(), age_.end(), uint8_t(0));
    generation_ = 0;
    population_ = 0;
    history_.clear();
    settled_for_ = 0;
    reseed_when_settled_ = false;
  }

  void Randomize() {
    Clear();
    std::uniform_int_distribution<int> percent(0, 99);
    for (uint8_t& cell : cells_) {
      cell = percent(random_) < 22 ? 1 : 0;
    }
    population_ = int(std::count(cells_.begin(), cells_.end(), uint8_t(1)));
    reseed_when_settled_ = true;
  }

  void Stamp(const Pattern& pattern, int left, int top) {
    if (width_ == 0) {
      return;
    }
    for (size_t row = 0; row < pattern.size(); ++row) {
      for (size_t column = 0; column < pattern[row].size(); ++column) {
        if (pattern[row][column] != 'O') {
          continue;
        }
        const int x = ((left + int(column)) % width_ + width_) % width_;
        const int y = ((top + int(row)) % height_ + height_) % height_;
        cells_[Index(x, y)] = 1;
      }
    }
    population_ = int(std::count(cells_.begin(), cells_.end(), uint8_t(1)));
  }

  void Step() {
    if (width_ == 0) {
      return;
    }
    const auto start = std::chrono::steady_clock::now();

    int population = 0;
    for (int y = 0; y < height_; ++y) {
      const int up = (y == 0 ? height_ - 1 : y - 1) * width_;
      const int row = y * width_;
      const int down = (y == height_ - 1 ? 0 : y + 1) * width_;
      for (int x = 0; x < width_; ++x) {
        const int left = x == 0 ? width_ - 1 : x - 1;
        const int right = x == width_ - 1 ? 0 : x + 1;
        const int neighbours =
            cells_[size_t(up + left)] + cells_[size_t(up + x)] +
            cells_[size_t(up + right)] + cells_[size_t(row + left)] +
            cells_[size_t(row + right)] + cells_[size_t(down + left)] +
            cells_[size_t(down + x)] + cells_[size_t(down + right)];
        const size_t i = size_t(row + x);
        const bool alive = neighbours == 3 || (neighbours == 2 && cells_[i]);
        next_[i] = alive ? 1 : 0;
        if (alive) {
          ++population;
          age_[i] = cells_[i] ? uint8_t(std::min(int(age_[i]) + 1, 255))
                              : uint8_t(0);
        } else {
          age_[i] = 0;
        }
      }
    }
    cells_.swap(next_);
    population_ = population;
    ++generation_;

    // Settled: the population repeats with a period of 1, 2, 3, 4, 6 or 12.
    history_.push_back(population);
    if (history_.size() > 12) {
      settled_for_ = history_.front() == population ? settled_for_ + 1 : 0;
      history_.pop_front();
    }

    const std::chrono::duration<float, std::micro> elapsed =
        std::chrono::steady_clock::now() - start;
    step_microseconds_ += 0.1F * (elapsed.count() - step_microseconds_);
  }

  static Color AgeColor(int age) {
    const Color fresh = Color::RGB(240, 255, 255);
    const Color settled = Color::RGB(40, 170, 255);
    const Color old = Color::RGB(150, 80, 230);
    const float t = std::min(float(age) / 48.F, 1.F);
    return t < 0.5F ? Color::Interpolate(t * 2.F, fresh, settled)
                    : Color::Interpolate((t - 0.5F) * 2.F, settled, old);
  }

  void Draw(Canvas& c) const {
    // A character holds 2x4 cells and has one colour: the youngest of its
    // live cells picks it, so that growth stands out.
    for (int y = 0; y < height_; y += 4) {
      for (int x = 0; x < width_; x += 2) {
        int youngest = 256;
        for (int dy = 0; dy < 4 && y + dy < height_; ++dy) {
          for (int dx = 0; dx < 2 && x + dx < width_; ++dx) {
            const size_t i = Index(x + dx, y + dy);
            if (cells_[i]) {
              youngest = std::min(youngest, int(age_[i]));
            }
          }
        }
        if (youngest == 256) {
          continue;
        }
        const Color color = AgeColor(youngest);
        for (int dy = 0; dy < 4 && y + dy < height_; ++dy) {
          for (int dx = 0; dx < 2 && x + dx < width_; ++dx) {
            if (cells_[Index(x + dx, y + dy)]) {
              c.DrawPoint(x + dx, y + dy, true, color);
            }
          }
        }
      }
    }
  }

  bool OnMouse(const Mouse& mouse) {
    if (mouse.button == Mouse::Left && mouse.motion == Mouse::Pressed) {
      drawing_ = true;
    } else if (mouse.motion == Mouse::Released) {
      drawing_ = false;
      return false;
    }
    if (!drawing_ || width_ == 0 || !box_.Contain(mouse.x, mouse.y)) {
      return false;
    }
    // Scatter live cells over the character under the pointer.
    const int left = (mouse.x - box_.x_min) * 2;
    const int top = (mouse.y - box_.y_min) * 4;
    std::uniform_int_distribution<int> percent(0, 99);
    for (int dy = 0; dy < 4; ++dy) {
      for (int dx = 0; dx < 2; ++dx) {
        if (left + dx < width_ && top + dy < height_ &&
            percent(random_) < 60) {
          cells_[Index(left + dx, top + dy)] = 1;
        }
      }
    }
    population_ = int(std::count(cells_.begin(), cells_.end(), uint8_t(1)));
    reseed_when_settled_ = false;
    return true;
  }

  int width_ = 0;  // In cells. Set from the canvas the first time it is drawn.
  int height_ = 0;
  std::vector<uint8_t> cells_;
  std::vector<uint8_t> next_;
  std::vector<uint8_t> age_;  // Generations alive, up to 255.

  bool paused_ = false;
  int rate_ = 3;  // Index into kRates.
  float pending_ = 0.F;
  int generation_ = 0;
  int population_ = 0;
  float measured_rate_ = 0.F;
  float step_microseconds_ = 0.F;

  std::deque<int> history_;  // Population of the last 12 generations.
  int settled_for_ = 0;
  bool reseed_when_settled_ = true;

  bool drawing_ = false;
  Box box_;
  std::mt19937 random_{std::random_device{}()};
};

}  // namespace

int main() {
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<Life>());
  return 0;
}
