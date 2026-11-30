// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.
//
// The single header included without BADWOLF_IMPLEMENTATION: declarations
// only. See test_amalgamate.cpp.
#include "ftxui.hpp"

#include <string>

std::string RenderFromOtherFile() {
  using namespace ftxui;
  auto screen = Screen::Create(Dimension::Fixed(20), Dimension::Fixed(3));
  Render(screen, border(text("other file")));
  return screen.ToString();
}
