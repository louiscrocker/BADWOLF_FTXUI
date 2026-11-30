// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.
//
// Smoke test for the single header. This file is the one translation unit
// that carries the implementation; test_amalgamate_other.cpp includes the
// header a second time, declarations only, to prove the two modes link.
//
//   g++ -std=c++20 -pthread test_amalgamate.cpp test_amalgamate_other.cpp
//   cl /std:c++20 /EHsc /utf-8 /bigobj test_amalgamate.cpp test_amalgamate_other.cpp
#define BADWOLF_IMPLEMENTATION
#include "ftxui.hpp"

#include <iostream>
#include <string>

std::string RenderFromOtherFile();  // test_amalgamate_other.cpp

namespace {

int failures = 0;

void Expect(bool ok, const char* what) {
  if (!ok) {
    std::cerr << "FAILED: " << what << "\n";
    ++failures;
  }
}

std::string Draw(ftxui::Element element, int width, int height) {
  auto screen = ftxui::Screen::Create(ftxui::Dimension::Fixed(width),
                                      ftxui::Dimension::Fixed(height));
  ftxui::Render(screen, element);
  return screen.ToString();
}

}  // namespace

int main() {
  using namespace ftxui;

  // dom + screen.
  Expect(Draw(border(text("single header")), 20, 3).find("single header") !=
             std::string::npos,
         "dom: bordered text renders");

  // component: an event reaches a component and changes what it draws.
  int presses = 0;
  auto button = Button("press", [&] { ++presses; });
  button->OnEvent(Event::Return);
  Expect(presses == 1, "component: button handles Return");
  Expect(Draw(button->Render(), 12, 3).find("press") != std::string::npos,
         "component: button renders");

  // ui: reactive state, a theme, and a braille chart.
  ui::State<int> counter(1);
  counter.Set(41);
  counter.Mutate([](int& value) { ++value; });
  Expect(counter.Get() == 42, "ui: State<int> set and mutate");

  ui::SetTheme(ui::Theme::Nord());
  Expect(!Draw(ui::Sparkline({1.f, 4.f, 2.f, 8.f, 5.f}, 10), 10, 1).empty(),
         "ui: sparkline renders");

  // The second translation unit, declarations only.
  Expect(RenderFromOtherFile().find("other file") != std::string::npos,
         "second translation unit links and renders");

  if (failures == 0) {
    std::cout << "single header: all checks passed\n";
  }
  return failures == 0 ? 0 : 1;
}
