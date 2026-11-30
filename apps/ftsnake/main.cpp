// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftsnake/main.cpp
/// Snake, drawn in braille dots on an ftxui::Canvas.
///
/// The game starts in a self-playing demo; press Enter (or steer) to take
/// over. Arrow keys, WASD or hjkl steer, p pauses, q quits.
///
/// Everything runs on the main loop: the component asks for animation frames
/// and advances the game from OnAnimation(), so there is no thread and no
/// lock.

#include <algorithm>
#include <deque>
#include <memory>
#include <queue>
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
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

// The board, in snake cells. A cell is 4x4 braille dots: two characters wide
// and one row tall, which is square on a usual terminal font.
constexpr int kWidth = 32;
constexpr int kHeight = 18;
constexpr int kDots = 4;

struct Point {
  int x = 0;
  int y = 0;
  bool operator==(const Point& other) const {
    return x == other.x && y == other.y;
  }
};

enum class Mode { Demo, Playing, Paused, Dead };

class Snake : public ComponentBase {
 public:
  Snake() { Reset(Mode::Demo); }

  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    Canvas c(kWidth * kDots, kHeight * kDots);
    DrawFood(c);
    DrawSnake(c);

    Element board = canvas(std::move(c));
    const std::string banner = Banner();
    if (!banner.empty()) {
      board = dbox({
          board,
          text(" " + banner + " ") | bold | color(Color::RGB(0, 0, 0)) |
              bgcolor(Color::RGB(120, 255, 150)) | center,
      });
    }

    return vbox({
               hbox({
                   text(" ftsnake ") | bold | color(Color::RGB(120, 255, 150)),
                   text(mode_ == Mode::Demo ? " DEMO  press Enter to play "
                                            : "") |
                       bold | color(Color::RGB(0, 0, 0)) |
                       bgcolor(Color::RGB(120, 255, 150)),
                   filler(),
                   text("score " + std::to_string(score_)) | bold,
                   text("   best " + std::to_string(best_) + " ") | dim,
               }),
               board | border,
               text(" arrows / WASD steer   p pause   Enter new game   q "
                    "quit ") |
                   dim,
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
      if (mode_ == Mode::Paused) {
        mode_ = Mode::Playing;
      } else if (mode_ != Mode::Playing) {
        Reset(Mode::Playing);
      }
      return true;
    }
    if (event == Event::Character('p')) {
      if (mode_ == Mode::Playing) {
        mode_ = Mode::Paused;
      } else if (mode_ == Mode::Paused) {
        mode_ = Mode::Playing;
      }
      return true;
    }

    Point direction;
    if (event == Event::ArrowLeft || event == Event::Character('a') ||
        event == Event::Character('h')) {
      direction = {-1, 0};
    } else if (event == Event::ArrowRight || event == Event::Character('d') ||
               event == Event::Character('l')) {
      direction = {1, 0};
    } else if (event == Event::ArrowUp || event == Event::Character('w') ||
               event == Event::Character('k')) {
      direction = {0, -1};
    } else if (event == Event::ArrowDown || event == Event::Character('s') ||
               event == Event::Character('j')) {
      direction = {0, 1};
    } else {
      return false;
    }

    // Steering takes over from the demo, and starts again after a crash.
    if (mode_ == Mode::Demo || mode_ == Mode::Dead) {
      Reset(Mode::Playing);
    }
    if (mode_ == Mode::Playing && turns_.size() < 2) {
      turns_.push_back(direction);
    }
    return true;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.1F);
    clock_ += dt;

    if (mode_ == Mode::Paused) {
      return;
    }
    if (mode_ == Mode::Dead) {
      dead_for_ += dt;
      // The demo starts itself again; a player's game waits for Enter.
      if (was_demo_ && dead_for_ > 1.5F) {
        Reset(Mode::Demo);
      }
      return;
    }

    since_step_ += dt;
    const float interval = StepInterval();
    while (since_step_ >= interval && mode_ != Mode::Dead) {
      since_step_ -= interval;
      Step();
    }
  }

 private:
  void Reset(Mode mode) {
    mode_ = mode;
    was_demo_ = mode == Mode::Demo;
    body_.clear();
    for (int i = 0; i < 4; ++i) {
      body_.push_back({kWidth / 2 - i, kHeight / 2});
    }
    direction_ = {1, 0};
    turns_.clear();
    score_ = 0;
    since_step_ = 0.F;
    dead_for_ = 0.F;
    PlaceFood();
  }

  // Faster as the snake grows. The demo plays at a steady, watchable pace.
  float StepInterval() const {
    if (mode_ == Mode::Demo) {
      return 0.045F;
    }
    return std::max(0.055F, 0.12F - 0.0012F * float(body_.size()));
  }

  bool Occupied(Point p) const {
    return std::find(body_.begin(), body_.end(), p) != body_.end();
  }

  static bool Inside(Point p) {
    return p.x >= 0 && p.x < kWidth && p.y >= 0 && p.y < kHeight;
  }

  void PlaceFood() {
    std::vector<Point> free_cells;
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        if (!Occupied({x, y})) {
          free_cells.push_back({x, y});
        }
      }
    }
    if (free_cells.empty()) {
      mode_ = Mode::Dead;  // The board is full: nothing left to eat.
      return;
    }
    std::uniform_int_distribution<size_t> pick(0, free_cells.size() - 1);
    food_ = free_cells[pick(random_)];
  }

  void Step() {
    if (mode_ == Mode::Demo) {
      direction_ = DemoDirection();
    } else if (!turns_.empty()) {
      const Point turn = turns_.front();
      turns_.pop_front();
      // A snake cannot reverse into its own neck.
      if (turn.x != -direction_.x || turn.y != -direction_.y) {
        direction_ = turn;
      }
    }

    const Point head = {body_.front().x + direction_.x,
                        body_.front().y + direction_.y};
    const bool eats = head == food_;
    // The tail moves out of the way this step, unless the snake grows.
    const bool hits_body =
        std::find(body_.begin(), body_.end() - (eats ? 0 : 1), head) !=
        body_.end() - (eats ? 0 : 1);
    if (!Inside(head) || hits_body) {
      mode_ = Mode::Dead;
      dead_for_ = 0.F;
      return;
    }

    body_.push_front(head);
    if (eats) {
      score_ += 10;
      best_ = std::max(best_, score_);
      PlaceFood();
    } else {
      body_.pop_back();
    }
  }

  // The demo's player: the first step of a shortest path to the food, or
  // failing that, the neighbouring cell with the most room around it.
  Point DemoDirection() const {
    static const Point kDirections[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    const Point head = body_.front();

    std::vector<int> distance(size_t(kWidth * kHeight), -1);
    auto index = [](Point p) { return size_t(p.y * kWidth + p.x); };
    std::queue<Point> queue;
    distance[index(food_)] = 0;
    queue.push(food_);
    while (!queue.empty()) {
      const Point p = queue.front();
      queue.pop();
      for (const Point& d : kDirections) {
        const Point next = {p.x + d.x, p.y + d.y};
        if (!Inside(next) || distance[index(next)] >= 0) {
          continue;
        }
        if (Occupied(next) && !(next == head)) {
          continue;
        }
        distance[index(next)] = distance[index(p)] + 1;
        queue.push(next);
      }
    }

    Point best = direction_;
    int best_score = -1;
    for (const Point& d : kDirections) {
      const Point next = {head.x + d.x, head.y + d.y};
      if (!Inside(next) || Occupied(next)) {
        continue;
      }
      int score = 0;
      if (distance[index(next)] >= 0) {
        score = 1000 - distance[index(next)];
      } else {
        for (const Point& e : kDirections) {
          const Point around = {next.x + e.x, next.y + e.y};
          score += (Inside(around) && !Occupied(around)) ? 1 : 0;
        }
      }
      if (score > best_score) {
        best_score = score;
        best = d;
      }
    }
    return best;
  }

  std::string Banner() const {
    switch (mode_) {
      case Mode::Demo:
        break;
      case Mode::Paused:
        return "PAUSED   press p to continue";
      case Mode::Dead:
        return was_demo_ ? "" : "GAME OVER   press Enter to play again";
      case Mode::Playing:
        break;
    }
    return "";
  }

  void DrawFood(Canvas& c) const {
    // The food pulses between a small and a large dot.
    const bool large = int(clock_ * 4.F) % 2 == 0;
    const int x = food_.x * kDots + 1;
    const int y = food_.y * kDots + 1;
    const Color red = Color::RGB(255, 90, 90);
    for (int dy = 0; dy < 2; ++dy) {
      for (int dx = 0; dx < 2; ++dx) {
        c.DrawPoint(x + dx, y + dy, true, red);
      }
    }
    if (large) {
      c.DrawPoint(x - 1, y, true, red);
      c.DrawPoint(x + 2, y + 1, true, red);
      c.DrawPoint(x, y - 1, true, red);
      c.DrawPoint(x + 1, y + 2, true, red);
    }
  }

  void DrawSnake(Canvas& c) const {
    const Color head_color =
        mode_ == Mode::Dead ? Color::RGB(255, 80, 80) : Color::RGB(230, 255, 200);
    const Color neck = Color::RGB(90, 255, 120);
    const Color tail = Color::RGB(0, 120, 170);
    const float length = float(body_.size());

    // Tail first, so the head is drawn on top. Each segment is a 3x3 square
    // of dots, joined to the next one by another square halfway between.
    for (size_t i = body_.size(); i-- > 0;) {
      const Color segment_color =
          mode_ == Mode::Dead ? Color::RGB(200, 60, 60)
                              : Color::Interpolate(float(i) / length, neck, tail);
      const int x = body_[i].x * kDots;
      const int y = body_[i].y * kDots;
      if (i + 1 < body_.size()) {
        const int mx = (x + body_[i + 1].x * kDots) / 2;
        const int my = (y + body_[i + 1].y * kDots) / 2;
        Square(c, mx, my, 3, segment_color);
      }
      if (i == 0) {
        Square(c, x, y, 4, head_color);
      } else {
        Square(c, x, y, 3, segment_color);
      }
    }
  }

  static void Square(Canvas& c, int x, int y, int side, const Color& color) {
    for (int dy = 0; dy < side; ++dy) {
      for (int dx = 0; dx < side; ++dx) {
        c.DrawPoint(x + dx, y + dy, true, color);
      }
    }
  }

  Mode mode_ = Mode::Demo;
  bool was_demo_ = true;
  std::deque<Point> body_;  // Head first.
  Point direction_ = {1, 0};
  std::deque<Point> turns_;  // Turns typed ahead, at most two.
  Point food_;
  int score_ = 0;
  int best_ = 0;
  float clock_ = 0.F;
  float since_step_ = 0.F;
  float dead_for_ = 0.F;
  std::mt19937 random_{std::random_device{}()};
};

}  // namespace

int main() {
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<Snake>());
  return 0;
}
