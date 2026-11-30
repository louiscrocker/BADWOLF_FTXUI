// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.
#include "ftxui/ui/theme.hpp"

#include <array>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <unordered_map>

namespace ftxui::ui {

namespace {
Theme g_theme;
}  // namespace

void SetTheme(const Theme& theme) {
  g_theme = theme;
}

const Theme& GetTheme() {
  return g_theme;
}

ScopedTheme::ScopedTheme(const Theme& theme) : previous_(GetTheme()) {
  SetTheme(theme);
}

ScopedTheme::~ScopedTheme() {
  SetTheme(previous_);
}

// ── Preset factories
// ──────────────────────────────────────────────────────────

Theme Theme::Default() {
  return {};
}

Theme Theme::Dark() {
  Theme t;
  t.primary = Color::Cyan;
  t.secondary = Color::Blue;
  t.accent = Color::GreenLight;
  t.error_color = Color::Red;
  t.warning_color = Color::Yellow;
  t.success_color = Color::Green;
  t.text = Color::White;
  t.text_muted = Color::GrayLight;
  t.border_color = Color::GrayDark;
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::White;
  t.button_bg_active = Color::CyanLight;
  t.button_fg_active = Color::Black;
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Light() {
  Theme t;
  t.primary = Color::Blue;
  t.secondary = Color::CyanLight;
  t.accent = Color::Green;
  t.error_color = Color::Red;
  t.warning_color = Color::Yellow;
  t.success_color = Color::GreenLight;
  t.text = Color::Default;
  t.text_muted = Color::GrayDark;
  t.border_color = Color::GrayDark;
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::Default;
  t.button_bg_active = Color::Blue;
  t.button_fg_active = Color::White;
  t.border_style = LIGHT;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Nord() {
  Theme t;
  t.primary = Color::RGB(136, 192, 208);        // Nord8  – frost blue
  t.secondary = Color::RGB(129, 161, 193);      // Nord9
  t.accent = Color::RGB(163, 190, 140);         // Nord14 – aurora green
  t.error_color = Color::RGB(191, 97, 106);     // Nord11 – red
  t.warning_color = Color::RGB(235, 203, 139);  // Nord13 – yellow
  t.success_color = Color::RGB(163, 190, 140);  // Nord14
  t.text = Color::RGB(216, 222, 233);           // Nord4
  t.text_muted = Color::RGB(76, 86, 106);       // Nord2
  t.border_color = Color::RGB(59, 66, 82);      // Nord1
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(216, 222, 233);
  t.button_bg_active = Color::RGB(136, 192, 208);
  t.button_fg_active = Color::RGB(46, 52, 64);  // Nord0
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Dracula() {
  Theme t;
  t.primary = Color::RGB(189, 147, 249);        // purple
  t.secondary = Color::RGB(139, 233, 253);      // cyan
  t.accent = Color::RGB(80, 250, 123);          // green
  t.error_color = Color::RGB(255, 85, 85);      // red
  t.warning_color = Color::RGB(241, 250, 140);  // yellow
  t.success_color = Color::RGB(80, 250, 123);   // green
  t.text = Color::RGB(248, 248, 242);           // foreground
  t.text_muted = Color::RGB(98, 114, 164);      // comment
  t.border_color = Color::RGB(68, 71, 90);      // current-line
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(248, 248, 242);
  t.button_bg_active = Color::RGB(189, 147, 249);
  t.button_fg_active = Color::RGB(40, 42, 54);  // background
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Monokai() {
  Theme t;
  t.primary = Color::RGB(102, 217, 239);        // cyan
  t.secondary = Color::RGB(166, 226, 46);       // green
  t.accent = Color::RGB(249, 38, 114);          // pink
  t.error_color = Color::RGB(249, 38, 114);     // pink
  t.warning_color = Color::RGB(230, 219, 116);  // yellow
  t.success_color = Color::RGB(166, 226, 46);   // green
  t.text = Color::RGB(248, 248, 242);           // foreground
  t.text_muted = Color::RGB(117, 113, 94);      // comment
  t.border_color = Color::RGB(117, 113, 94);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(248, 248, 242);
  t.button_bg_active = Color::RGB(102, 217, 239);
  t.button_fg_active = Color::RGB(39, 40, 34);
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::LCARS() {
  Theme t;
  t.primary = Color::RGB(255, 153, 0);
  t.secondary = Color::RGB(153, 153, 255);
  t.accent = Color::RGB(153, 153, 255);
  t.error_color = Color::RGB(255, 51, 51);
  t.warning_color = Color::RGB(255, 255, 102);
  t.success_color = Color::RGB(153, 255, 153);
  t.text = Color::RGB(255, 204, 153);
  t.text_muted = Color::RGB(153, 102, 51);
  t.border_color = Color::RGB(255, 153, 0);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(255, 204, 153);
  t.button_bg_active = Color::RGB(255, 153, 0);
  t.button_fg_active = Color::RGB(0, 0, 0);
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Imperial() {
  Theme t;
  t.primary = Color::RGB(200, 0, 0);
  t.secondary = Color::RGB(180, 180, 180);
  t.accent = Color::RGB(180, 180, 180);
  t.error_color = Color::RGB(255, 0, 0);
  t.warning_color = Color::RGB(255, 140, 0);
  t.success_color = Color::RGB(0, 180, 0);
  t.text = Color::RGB(220, 220, 220);
  t.text_muted = Color::RGB(100, 100, 100);
  t.border_color = Color::RGB(100, 0, 0);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(220, 220, 220);
  t.button_bg_active = Color::RGB(200, 0, 0);
  t.button_fg_active = Color::RGB(255, 255, 255);
  t.border_style = HEAVY;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Rebel() {
  Theme t;
  t.primary = Color::RGB(255, 140, 0);
  t.secondary = Color::RGB(255, 200, 0);
  t.accent = Color::RGB(255, 200, 0);
  t.error_color = Color::RGB(255, 60, 60);
  t.warning_color = Color::RGB(255, 200, 0);
  t.success_color = Color::RGB(0, 255, 100);
  t.text = Color::RGB(200, 255, 200);
  t.text_muted = Color::RGB(0, 120, 0);
  t.border_color = Color::RGB(0, 180, 0);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(200, 255, 200);
  t.button_bg_active = Color::RGB(255, 140, 0);
  t.button_fg_active = Color::RGB(0, 0, 0);
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Enterprise() {
  Theme t;
  t.primary = Color::RGB(255, 200, 0);
  t.secondary = Color::RGB(200, 50, 50);
  t.accent = Color::RGB(100, 200, 255);
  t.error_color = Color::RGB(255, 0, 0);
  t.warning_color = Color::RGB(255, 165, 0);
  t.success_color = Color::RGB(100, 200, 255);
  t.text = Color::RGB(255, 255, 200);
  t.text_muted = Color::RGB(150, 120, 0);
  t.border_color = Color::RGB(150, 150, 0);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(255, 255, 200);
  t.button_bg_active = Color::RGB(255, 200, 0);
  t.button_fg_active = Color::RGB(0, 0, 0);
  t.border_style = ROUNDED;
  t.animations_enabled = true;
  return t;
}

Theme Theme::Matrix() {
  Theme t;
  t.primary = Color::RGB(0, 255, 65);
  t.secondary = Color::RGB(0, 180, 45);
  t.accent = Color::RGB(0, 180, 45);
  t.error_color = Color::RGB(255, 50, 50);
  t.warning_color = Color::RGB(200, 255, 0);
  t.success_color = Color::RGB(0, 255, 65);
  t.text = Color::RGB(0, 255, 65);
  t.text_muted = Color::RGB(0, 80, 15);
  t.border_color = Color::RGB(0, 100, 20);
  t.button_bg_normal = Color::Default;
  t.button_fg_normal = Color::RGB(0, 255, 65);
  t.button_bg_active = Color::RGB(0, 180, 45);
  t.button_fg_active = Color::RGB(0, 0, 0);
  t.border_style = LIGHT;
  t.animations_enabled = true;
  return t;
}

// ── Style factories
// ───────────────────────────────────────────────────────────

ButtonOption Theme::MakeButtonStyle() const {
  if (animations_enabled) {
    return ButtonOption::Animated(button_bg_normal, button_fg_normal,
                                  button_bg_active, button_fg_active);
  }
  auto opt = ButtonOption::Simple();
  return opt;
}

InputOption Theme::MakeInputStyle() const {
  InputOption opt;
  Color fg = primary;
  opt.transform = [fg](InputState state) {
    if (state.focused) {
      state.element = state.element | color(fg);
    }
    if (state.is_placeholder) {
      state.element = state.element | dim;
    }
    return state.element;
  };
  return opt;
}

Decorator Theme::MakeBorderDecorator() const {
  return borderStyled(border_style, border_color);
}

Decorator Theme::PrimaryTextDecorator() const {
  return color(primary);
}

Decorator Theme::MutedTextDecorator() const {
  return color(text_muted);
}

// ── Theme persistence
// ─────────────────────────────────────────────────────────

namespace {

// Serialize Color as its object representation. Color is five bytes (type,
// red, green, blue, alpha) and trivially copyable. This used to copy it into a
// uint32_t, which wrote one byte past that variable on every save and read one
// byte past it on every load. The format is now "v2:" and two hex digits a
// byte; a bare decimal number is the old format, which held the first four
// bytes, and is still read.
static_assert(std::is_trivially_copyable_v<Color>, "Color is serialized by its bytes");
static_assert(sizeof(Color) == 5, "Color layout changed: revisit the theme format");

std::string ColorToString(Color c) {
  std::array<unsigned char, sizeof(Color)> bytes{};
  std::memcpy(bytes.data(), static_cast<const void*>(&c), sizeof(Color));
  static const char* const hex = "0123456789abcdef";
  std::string out = "v2:";
  for (const unsigned char b : bytes) {
    out += hex[b >> 4];
    out += hex[b & 0x0F];
  }
  return out;
}

Color ColorFromString(const std::string& s) {
  if (s.empty()) {
    return Color::Default;
  }
  std::array<unsigned char, sizeof(Color)> bytes{};
  try {
    if (s.rfind("v2:", 0) == 0) {
      if (s.size() != 3 + 2 * sizeof(Color)) {
        return Color::Default;
      }
      for (size_t i = 0; i < sizeof(Color); ++i) {
        bytes[i] = static_cast<unsigned char>(std::stoul(s.substr(3 + 2 * i, 2), nullptr, 16));
      }
    } else {
      // The old format: type, red, green, blue as a little-endian uint32. Its
      // alpha byte was never stored; a palette-1 entry is the default colour
      // and anything else was opaque.
      const auto legacy = static_cast<uint32_t>(std::stoul(s));
      for (size_t i = 0; i < 4; ++i) {
        bytes[i] = static_cast<unsigned char>((legacy >> (8 * i)) & 0xFF);
      }
      if (bytes[0] == 0) {
        return Color::Default;
      }
      bytes[4] = 255;
    }
  } catch (...) {
    return Color::Default;
  }
  Color c;
  std::memcpy(static_cast<void*>(&c), bytes.data(), sizeof(Color));
  return c;
}

}  // namespace

bool SaveTheme(std::string_view path) {
  std::string path_str{path};
  std::ofstream f{path_str};
  if (!f) {
    return false;
  }
  const Theme& t = GetTheme();
#define W(key, val) f << (key) << "=" << ColorToString(val) << "\n"
  W("primary", t.primary);
  W("secondary", t.secondary);
  W("accent", t.accent);
  W("error_color", t.error_color);
  W("warning_color", t.warning_color);
  W("success_color", t.success_color);
  W("text", t.text);
  W("text_muted", t.text_muted);
  W("border_color", t.border_color);
  W("button_bg_normal", t.button_bg_normal);
  W("button_fg_normal", t.button_fg_normal);
  W("button_bg_active", t.button_bg_active);
  W("button_fg_active", t.button_fg_active);
#undef W
  f << "border_style=" << static_cast<int>(t.border_style) << "\n";
  f << "animations=" << (t.animations_enabled ? "1" : "0") << "\n";
  return f.good();
}

bool LoadTheme(std::string_view path) {
  std::string path_str{path};
  std::ifstream f{path_str};
  if (!f) {
    return false;
  }

  std::unordered_map<std::string, std::string> kv;
  std::string line;
  while (std::getline(f, line)) {
    auto eq = line.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    kv[line.substr(0, eq)] = line.substr(eq + 1);
  }

  Theme t = GetTheme();
#define R(key, field) \
  if (kv.count(key))  \
  t.field = ColorFromString(kv.at(key))
  R("primary", primary);
  R("secondary", secondary);
  R("accent", accent);
  R("error_color", error_color);
  R("warning_color", warning_color);
  R("success_color", success_color);
  R("text", text);
  R("text_muted", text_muted);
  R("border_color", border_color);
  R("button_bg_normal", button_bg_normal);
  R("button_fg_normal", button_fg_normal);
  R("button_bg_active", button_bg_active);
  R("button_fg_active", button_fg_active);
#undef R
  if (kv.count("border_style")) {
    t.border_style = static_cast<BorderStyle>(std::stoi(kv.at("border_style")));
  }
  if (kv.count("animations")) {
    t.animations_enabled = (kv.at("animations") == "1");
  }

  SetTheme(t);
  return true;
}

}  // namespace ftxui::ui
