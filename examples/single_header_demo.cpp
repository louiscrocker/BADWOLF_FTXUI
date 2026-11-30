// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

// Demo: FTXUI BadWolf single-header usage
//
// Compile from the repo root (no cmake, no linking, just one file):
//   g++ -std=c++20 -pthread examples/single_header_demo.cpp -o demo
//   cl /std:c++20 /EHsc /utf-8 /bigobj examples/single_header_demo.cpp

#define BADWOLF_IMPLEMENTATION
#include "../dist/ftxui.hpp"

int main() {
  using namespace ftxui;
  using namespace ftxui::ui;

  auto screen = ScreenInteractive::TerminalOutput();

  auto console = Console::Create(100);
  console->Info("BadWolf single-header demo");
  console->Warn("No cmake required!");
  console->Success("Just #define BADWOLF_IMPLEMENTATION and go.");

  auto ui = console->Build("Single-Header Demo");
  screen.Loop(ui);
  return 0;
}
