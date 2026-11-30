// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftspace/main.cpp
/// A fixed shooter in braille dots, with particles.
///
/// Waves of aliens sweep across and down the screen. Their shapes are
/// generated afresh for every wave, so no two games look the same. Shoot
/// them all before they reach you.
///
/// The game starts in a self-playing demo; press Enter to take over.
/// A terminal reports key presses but not releases, so the ship glides:
/// left / right start it moving, down stops it, space fires. p pauses,
/// q quits.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

// The playfield, in braille dots: 72 x 22 characters.
constexpr int kWidth = 144;
constexpr int kHeight = 88;

constexpr int kColumns = 8;
constexpr int kRows = 4;
constexpr int kAlienWidth = 8;
constexpr int kAlienHeight = 6;
constexpr int kPitchX = 14;
constexpr int kPitchY = 10;

constexpr int kShipWidth = 9;
constexpr int kShipHeight = 5;
constexpr float kShipY = float(kHeight - kShipHeight - 2);

// One bit per dot, most significant bit on the left.
using Sprite = std::array<uint16_t, kAlienHeight>;

constexpr std::array<uint16_t, kShipHeight> kShip = {
    0b000010000, 0b000111000, 0b001111100, 0b111111111, 0b110111011,
};

struct Particle {
  float x = 0.F;
  float y = 0.F;
  float vx = 0.F;
  float vy = 0.F;
  float life = 0.F;
  float lifetime = 1.F;
  Color color;
};

struct Shot {
  float x = 0.F;
  float y = 0.F;
};

struct Star {
  float x = 0.F;
  float y = 0.F;
  int layer = 0;
};

enum class State { Running, Paused, Over };

class Space : public ComponentBase {
 public:
  Space() {
    std::uniform_real_distribution<float> x(0.F, float(kWidth));
    std::uniform_real_distribution<float> y(0.F, float(kHeight));
    for (int i = 0; i < 46; ++i) {
      stars_.push_back({x(random_), y(random_), i % 3});
    }
    Reset(true);
  }

  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    Canvas c(kWidth, kHeight);
    // Space is black, whatever the terminal's own background. The canvas
    // draws its own cells, and bgcolor() below covers what is left when the
    // header is wider than the field.
    const Color black = Color::RGB(4, 5, 12);
    const std::string row(size_t(kWidth / 2), ' ');
    for (int y = 0; y < kHeight; y += 4) {
      c.DrawText(0, y, row, [&](Cell& cell) { cell.background_color = black; });
    }
    Draw(c);

    Element field = canvas(std::move(c)) | bgcolor(black);
    const std::string banner = Banner();
    if (!banner.empty()) {
      field = dbox({
          field,
          text(" " + banner + " ") | bold | color(Color::RGB(0, 0, 0)) |
              bgcolor(Color::RGB(255, 170, 60)) | center,
      });
    }

    return vbox({
               hbox({
                   text(" ftspace ") | bold | color(Color::RGB(255, 170, 60)),
                   text(demo_ ? " DEMO  press Enter to play " : "") | bold |
                       color(Color::RGB(0, 0, 0)) | bgcolor(Color::RGB(255, 170, 60)),
                   filler(),
                   text(" score " + std::to_string(score_)) | bold,
                   text("   wave " + std::to_string(wave_)),
                   text("   ships " + std::to_string(lives_)),
                   text("   best " + std::to_string(best_) + " ") | dim,
               }),
               field | border,
               text(" left / right glide   down stop   space fire   p pause   "
                    "q quit ") |
                   dim | hcenter,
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
    if (event == Event::Return) {
      if (state_ == State::Paused) {
        state_ = State::Running;
      } else if (demo_ || state_ == State::Over) {
        Reset(false);
      }
      return true;
    }
    if (event == Event::Character('p')) {
      if (state_ == State::Running) {
        state_ = State::Paused;
      } else if (state_ == State::Paused) {
        state_ = State::Running;
      }
      return true;
    }

    const bool left =
        event == Event::ArrowLeft || event == Event::Character('a') ||
        event == Event::Character('h');
    const bool right =
        event == Event::ArrowRight || event == Event::Character('d') ||
        event == Event::Character('l');
    const bool stop =
        event == Event::ArrowDown || event == Event::Character('s') ||
        event == Event::Character('j');
    const bool fire = event == Event::Character(' ') ||
                      event == Event::ArrowUp || event == Event::Character('w');
    if (!left && !right && !stop && !fire) {
      return false;
    }
    // Playing a key takes over from the demo.
    if (demo_) {
      Reset(false);
    }
    if (state_ != State::Running) {
      return true;
    }
    if (left) {
      ship_direction_ = -1;
    } else if (right) {
      ship_direction_ = 1;
    } else if (stop) {
      ship_direction_ = 0;
    } else {
      Fire();
    }
    return true;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.05F);
    if (state_ == State::Paused) {
      return;
    }

    UpdateStars(dt);
    UpdateParticles(dt);
    if (state_ == State::Over) {
      over_for_ += dt;
      if (demo_ && over_for_ > 3.F) {
        Reset(true);
      }
      return;
    }

    cooldown_ = std::max(0.F, cooldown_ - dt);
    shielded_for_ = std::max(0.F, shielded_for_ - dt);
    if (demo_) {
      DemoPilot();
    }
    UpdateShip(dt);
    UpdateShots(dt);

    // A new wave waits a moment before it starts to move.
    if (wave_intro_ > 0.F) {
      wave_intro_ -= dt;
      return;
    }
    UpdateAliens(dt);
  }

 private:
  void Reset(bool demo) {
    demo_ = demo;
    state_ = State::Running;
    score_ = 0;
    lives_ = 3;
    wave_ = 0;
    ship_x_ = float(kWidth) / 2.F;
    ship_direction_ = 0;
    shielded_for_ = 0.F;
    cooldown_ = 0.F;
    over_for_ = 0.F;
    particles_.clear();
    StartWave();
  }

  void StartWave() {
    ++wave_;
    alive_.assign(size_t(kColumns * kRows), true);
    formation_x_ = float(kWidth - (kColumns - 1) * kPitchX - kAlienWidth) / 2.F;
    formation_y_ = 4.F;
    formation_direction_ = 1;
    frame_clock_ = 0.F;
    alien_fire_clock_ = 0.F;
    wave_intro_ = 1.2F;
    shots_.clear();
    alien_shots_.clear();
    GenerateSprites();
  }

  // Every wave gets new aliens: four kinds, each a random shape mirrored
  // left to right, with a second frame that moves the lower two rows.
  void GenerateSprites() {
    std::uniform_int_distribution<int> bits(0, 15);
    std::uniform_int_distribution<int> hue(0, 255);
    const int base_hue = hue(random_);
    for (int kind = 0; kind < kRows; ++kind) {
      std::array<uint16_t, kAlienHeight> half{};
      for (int row = 0; row < kAlienHeight; ++row) {
        half[size_t(row)] = uint16_t(bits(random_) | bits(random_));
      }
      // A solid core, so that the shape holds together.
      half[1] |= 0b0001;
      half[2] |= 0b0011;
      half[3] |= 0b0011;
      for (int frame = 0; frame < 2; ++frame) {
        if (frame == 1) {
          half[4] = uint16_t(bits(random_) | 0b0100);
          half[5] = uint16_t(bits(random_) & bits(random_));
        }
        Sprite& sprite = sprites_[size_t(kind)][size_t(frame)];
        for (int row = 0; row < kAlienHeight; ++row) {
          const uint16_t h = half[size_t(row)];
          uint16_t mirrored = 0;
          for (int bit = 0; bit < 4; ++bit) {
            if (h & (1 << bit)) {
              mirrored |= uint16_t(1 << (3 - bit));
            }
          }
          sprite[size_t(row)] = uint16_t((h << 4) | mirrored);
        }
      }
      colors_[size_t(kind)] =
          Color::HSV(uint8_t((base_hue + kind * 45) % 256), 170, 255);
    }
  }

  float AlienX(int column) const {
    return formation_x_ + float(column * kPitchX);
  }
  float AlienY(int row) const { return formation_y_ + float(row * kPitchY); }
  bool Alive(int column, int row) const {
    return alive_[size_t(row * kColumns + column)];
  }
  int AliveCount() const {
    return int(std::count(alive_.begin(), alive_.end(), true));
  }

  void Fire() {
    if (cooldown_ > 0.F || shots_.size() >= 3) {
      return;
    }
    shots_.push_back({ship_x_, kShipY - 1.F});
    cooldown_ = 0.22F;
  }

  void Burst(float x, float y, int count, float speed, const Color& color) {
    std::uniform_real_distribution<float> angle(0.F, 6.2831853F);
    std::uniform_real_distribution<float> unit(0.F, 1.F);
    for (int i = 0; i < count; ++i) {
      const float a = angle(random_);
      const float v = speed * (0.25F + 0.75F * unit(random_));
      Particle p;
      p.x = x;
      p.y = y;
      p.vx = std::cos(a) * v;
      p.vy = std::sin(a) * v;
      p.lifetime = 0.35F + 0.6F * unit(random_);
      p.life = p.lifetime;
      p.color = color;
      particles_.push_back(p);
    }
  }

  void UpdateStars(float dt) {
    for (Star& star : stars_) {
      star.y += dt * float(3 + 5 * star.layer);
      if (star.y >= float(kHeight)) {
        star.y -= float(kHeight);
      }
    }
  }

  void UpdateParticles(float dt) {
    for (Particle& p : particles_) {
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      p.vy += 25.F * dt;  // A little gravity.
      p.vx *= 1.F - 1.5F * dt;
      p.life -= dt;
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(),
                       [](const Particle& p) { return p.life <= 0.F; }),
        particles_.end());
  }

  void UpdateShip(float dt) {
    const float half = float(kShipWidth) / 2.F;
    ship_x_ += float(ship_direction_) * 70.F * dt;
    ship_x_ = std::clamp(ship_x_, half, float(kWidth) - half);

    // Exhaust sparks while the ship moves.
    if (ship_direction_ != 0) {
      std::uniform_real_distribution<float> unit(0.F, 1.F);
      if (unit(random_) < 40.F * dt) {
        Particle p;
        p.x = ship_x_ - float(ship_direction_) * 3.F;
        p.y = kShipY + float(kShipHeight);
        p.vx = -float(ship_direction_) * 20.F * unit(random_);
        p.vy = 10.F + 20.F * unit(random_);
        p.lifetime = 0.3F;
        p.life = p.lifetime;
        p.color = Color::RGB(255, 190, 80);
        particles_.push_back(p);
      }
    }
  }

  void UpdateShots(float dt) {
    for (Shot& shot : shots_) {
      shot.y -= 130.F * dt;
    }
    for (Shot& shot : alien_shots_) {
      shot.y += (45.F + 5.F * float(wave_)) * dt;
    }

    // The ship's shots against the aliens.
    for (Shot& shot : shots_) {
      for (int row = 0; row < kRows && shot.y >= 0.F; ++row) {
        for (int column = 0; column < kColumns; ++column) {
          if (!Alive(column, row)) {
            continue;
          }
          const float x = AlienX(column);
          const float y = AlienY(row);
          if (shot.x < x - 0.5F || shot.x > x + float(kAlienWidth) + 0.5F ||
              shot.y < y || shot.y > y + float(kAlienHeight) + 2.F) {
            continue;
          }
          alive_[size_t(row * kColumns + column)] = false;
          Burst(x + float(kAlienWidth) / 2.F, y + float(kAlienHeight) / 2.F,
                22, 55.F, colors_[size_t(row)]);
          score_ += 10 * (kRows - row);
          best_ = std::max(best_, score_);
          shot.y = -1.F;  // Spent.
          break;
        }
      }
    }

    // The aliens' shots against the ship.
    if (shielded_for_ <= 0.F) {
      const float half = float(kShipWidth) / 2.F;
      for (Shot& shot : alien_shots_) {
        if (shot.x < ship_x_ - half || shot.x > ship_x_ + half ||
            shot.y < kShipY || shot.y > kShipY + float(kShipHeight)) {
          continue;
        }
        shot.y = float(kHeight);  // Spent.
        LoseShip();
        break;
      }
    }

    auto gone = [](const Shot& shot) {
      return shot.y < 0.F || shot.y >= float(kHeight);
    };
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), gone),
                 shots_.end());
    alien_shots_.erase(
        std::remove_if(alien_shots_.begin(), alien_shots_.end(), gone),
        alien_shots_.end());

    if (AliveCount() == 0 && state_ == State::Running) {
      score_ += 50 * wave_;
      best_ = std::max(best_, score_);
      StartWave();
    }
  }

  void LoseShip() {
    Burst(ship_x_, kShipY + 2.F, 70, 80.F, Color::RGB(255, 200, 90));
    --lives_;
    ship_direction_ = 0;
    if (lives_ <= 0) {
      state_ = State::Over;
      over_for_ = 0.F;
    } else {
      shielded_for_ = 2.F;
    }
  }

  void UpdateAliens(float dt) {
    const int alive = AliveCount();
    if (alive == 0) {
      return;
    }
    frame_clock_ += dt;

    // The fewer are left, the faster they move.
    const float thinned = 1.F - float(alive) / float(kColumns * kRows);
    const float speed = (9.F + 3.F * float(wave_)) * (1.F + 2.5F * thinned);
    formation_x_ += float(formation_direction_) * speed * dt;

    int first = kColumns;
    int last = -1;
    int lowest = -1;
    for (int row = 0; row < kRows; ++row) {
      for (int column = 0; column < kColumns; ++column) {
        if (Alive(column, row)) {
          first = std::min(first, column);
          last = std::max(last, column);
          lowest = std::max(lowest, row);
        }
      }
    }
    const bool at_left = AlienX(first) <= 1.F;
    const bool at_right = AlienX(last) + float(kAlienWidth) >= float(kWidth - 1);
    if ((at_left && formation_direction_ < 0) ||
        (at_right && formation_direction_ > 0)) {
      formation_direction_ = -formation_direction_;
      formation_y_ += 3.F;
    }
    if (AlienY(lowest) + float(kAlienHeight) >= kShipY) {
      Burst(ship_x_, kShipY + 2.F, 70, 80.F, Color::RGB(255, 200, 90));
      lives_ = 0;
      state_ = State::Over;
      over_for_ = 0.F;
      return;
    }

    // The lowest alien of a random column fires.
    alien_fire_clock_ += dt;
    const float interval = std::max(0.35F, 1.2F - 0.1F * float(wave_));
    if (alien_fire_clock_ >= interval && alien_shots_.size() < 6) {
      alien_fire_clock_ = 0.F;
      std::uniform_int_distribution<int> pick(0, kColumns - 1);
      const int column = pick(random_);
      for (int row = kRows - 1; row >= 0; --row) {
        if (Alive(column, row)) {
          alien_shots_.push_back({AlienX(column) + float(kAlienWidth) / 2.F,
                                  AlienY(row) + float(kAlienHeight)});
          break;
        }
      }
    }
  }

  // The demo's pilot: step aside from a shot that is about to land, and
  // otherwise line up under the nearest alien and fire.
  void DemoPilot() {
    for (const Shot& shot : alien_shots_) {
      if (std::abs(shot.x - ship_x_) < 8.F && shot.y > kShipY - 34.F) {
        ship_direction_ = shot.x >= ship_x_ ? -1 : 1;
        // Not into a wall.
        if (ship_x_ < 12.F) {
          ship_direction_ = 1;
        } else if (ship_x_ > float(kWidth) - 12.F) {
          ship_direction_ = -1;
        }
        return;
      }
    }

    float target = ship_x_;
    float nearest = 1e9F;
    for (int row = 0; row < kRows; ++row) {
      for (int column = 0; column < kColumns; ++column) {
        if (!Alive(column, row)) {
          continue;
        }
        // Aim a little ahead of where the alien is going.
        const float x = AlienX(column) + float(kAlienWidth) / 2.F +
                        float(formation_direction_) * 4.F;
        if (std::abs(x - ship_x_) < nearest) {
          nearest = std::abs(x - ship_x_);
          target = x;
        }
      }
    }
    if (std::abs(target - ship_x_) < 2.F) {
      ship_direction_ = 0;
      Fire();
    } else {
      ship_direction_ = target > ship_x_ ? 1 : -1;
    }
  }

  std::string Banner() const {
    if (state_ == State::Paused) {
      return "PAUSED   press p to continue";
    }
    if (state_ == State::Over) {
      return demo_ ? "GAME OVER" : "GAME OVER   press Enter to play again";
    }
    if (wave_intro_ > 0.F) {
      return "WAVE " + std::to_string(wave_);
    }
    return "";
  }

  void Draw(Canvas& c) const {
    static const Color kStarColors[] = {
        Color::RGB(70, 70, 90), Color::RGB(110, 110, 140),
        Color::RGB(170, 170, 200)};
    for (const Star& star : stars_) {
      c.DrawPoint(int(star.x), int(star.y), true, kStarColors[star.layer]);
    }

    const size_t frame = size_t(int(frame_clock_ * 2.5F) % 2);
    for (int row = 0; row < kRows; ++row) {
      for (int column = 0; column < kColumns; ++column) {
        if (!Alive(column, row)) {
          continue;
        }
        const Sprite& sprite = sprites_[size_t(row)][frame];
        const int x = int(AlienX(column));
        const int y = int(AlienY(row));
        for (int dy = 0; dy < kAlienHeight; ++dy) {
          for (int dx = 0; dx < kAlienWidth; ++dx) {
            if (sprite[size_t(dy)] & (1 << (kAlienWidth - 1 - dx))) {
              c.DrawPoint(x + dx, y + dy, true, colors_[size_t(row)]);
            }
          }
        }
      }
    }

    for (const Particle& p : particles_) {
      // Particles dim as they age.
      const Color color = Color::Interpolate(1.F - p.life / p.lifetime,
                                             p.color, Color::RGB(60, 40, 40));
      c.DrawPoint(int(p.x), int(p.y), true, color);
    }

    for (const Shot& shot : shots_) {
      for (int dy = 0; dy < 3; ++dy) {
        c.DrawPoint(int(shot.x), int(shot.y) + dy, true,
                    Color::RGB(255, 255, 160));
      }
    }
    for (const Shot& shot : alien_shots_) {
      for (int dy = 0; dy < 3; ++dy) {
        // A zigzag, to tell them from the ship's shots.
        c.DrawPoint(int(shot.x) + (dy % 2), int(shot.y) - dy, true,
                    Color::RGB(255, 90, 90));
      }
    }

    // The ship blinks while it is shielded after a hit.
    const bool visible =
        state_ != State::Over &&
        (shielded_for_ <= 0.F || int(shielded_for_ * 10.F) % 2 == 0);
    if (visible) {
      const int x = int(ship_x_) - kShipWidth / 2;
      const int y = int(kShipY);
      for (int dy = 0; dy < kShipHeight; ++dy) {
        for (int dx = 0; dx < kShipWidth; ++dx) {
          if (kShip[size_t(dy)] & (1 << (kShipWidth - 1 - dx))) {
            c.DrawPoint(x + dx, y + dy, true, Color::RGB(120, 220, 255));
          }
        }
      }
    }
  }

  bool demo_ = true;
  State state_ = State::Running;
  int score_ = 0;
  int best_ = 0;
  int lives_ = 3;
  int wave_ = 0;

  float ship_x_ = 0.F;  // The ship's centre.
  int ship_direction_ = 0;
  float cooldown_ = 0.F;
  float shielded_for_ = 0.F;
  float over_for_ = 0.F;
  float wave_intro_ = 0.F;

  std::vector<bool> alive_;  // kRows x kColumns.
  float formation_x_ = 0.F;  // Top-left corner of the formation.
  float formation_y_ = 0.F;
  int formation_direction_ = 1;
  float frame_clock_ = 0.F;
  float alien_fire_clock_ = 0.F;
  std::array<std::array<Sprite, 2>, kRows> sprites_{};  // Per row, two frames.
  std::array<Color, kRows> colors_{};

  std::vector<Shot> shots_;
  std::vector<Shot> alien_shots_;
  std::vector<Particle> particles_;
  std::vector<Star> stars_;
  std::mt19937 random_{std::random_device{}()};
};

}  // namespace

int main() {
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<Space>());
  return 0;
}
