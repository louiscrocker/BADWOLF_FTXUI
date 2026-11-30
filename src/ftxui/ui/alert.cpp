// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.
#include "ftxui/ui/alert.hpp"

#include <string>
#include <utility>
#include <vector>

#include "ftxui/component/app.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/ui/theme.hpp"

using namespace ftxui;

namespace ftxui::ui {

// ── AlertSystem singleton
// ─────────────────────────────────────────────────────

AlertSystem::AlertSystem() = default;

AlertSystem& AlertSystem::Instance() {
  static AlertSystem instance;
  return instance;
}

namespace {
void PostUIRefresh() {
  if (App* app = App::Active()) {
    app->PostEvent(Event::Custom);
  }
}
}  // namespace

// Listeners are called outside the lock, with the message as it was set,
// so a listener may itself raise or clear an alert.
void AlertSystem::Set(AlertLevel level, std::string message) {
  std::vector<Listener> snapshot;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    level_ = level;
    message_ = message;
    snapshot = listeners_;
  }
  for (auto& l : snapshot) {
    l.fn(level, message);
  }
  PostUIRefresh();
}

void AlertSystem::Red(std::string message) {
  Set(AlertLevel::Red, std::move(message));
}

void AlertSystem::Yellow(std::string message) {
  Set(AlertLevel::Yellow, std::move(message));
}

void AlertSystem::Blue(std::string message) {
  Set(AlertLevel::Blue, std::move(message));
}

void AlertSystem::AllClear() {
  Set(AlertLevel::AllClear, "");
}

AlertLevel AlertSystem::Level() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return level_;
}

std::string AlertSystem::Message() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return message_;
}

int AlertSystem::OnChange(std::function<void(AlertLevel, std::string)> fn) {
  std::lock_guard<std::mutex> lock(mutex_);
  const int id = next_listener_id_++;
  listeners_.push_back({id, std::move(fn)});
  return id;
}

void AlertSystem::RemoveOnChange(int id) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::erase_if(listeners_, [id](const Listener& l) { return l.id == id; });
}

// ── WithAlertOverlay
// ──────────────────────────────────────────────────────────

Component AlertSystem::WithAlertOverlay(Component inner) {
  return Renderer(inner, [inner]() -> Element {
    const Theme& t = GetTheme();
    AlertLevel level = AlertSystem::Instance().Level();
    std::string msg = AlertSystem::Instance().Message();

    Element rendered = inner->Render();

    switch (level) {
      case AlertLevel::Red: {
        auto header = text(" \U0001F6A8 " + msg + " \U0001F6A8 ") | blink |
                      bold | color(t.error_color);
        return vbox({header | hcenter, rendered | flex}) |
               borderStyled(HEAVY, t.error_color);
      }
      case AlertLevel::Yellow: {
        auto header = text(" \u26A0 " + msg) | bold | color(t.warning_color);
        return vbox({header | hcenter, rendered | flex}) |
               borderStyled(ROUNDED, t.warning_color);
      }
      case AlertLevel::Blue: {
        auto header = text(" \u2139 " + msg) | color(t.secondary);
        return vbox({header | hcenter, rendered | flex}) |
               borderStyled(ROUNDED, t.secondary);
      }
      case AlertLevel::AllClear:
        return rendered;
    }
    return rendered;
  });
}

// ── Free function
// ─────────────────────────────────────────────────────────────

Component WithAlertOverlay(Component inner) {
  return AlertSystem::Instance().WithAlertOverlay(std::move(inner));
}

}  // namespace ftxui::ui
