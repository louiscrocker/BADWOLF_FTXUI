<p align="center">
  <a href="#"><img src="https://img.shields.io/badge/c++-%2300599C.svg?style=flat&logo=c%2B%2B&logoColor=white" alt="C++"></a>
  <a href="http://opensource.org/licenses/MIT"><img src="https://img.shields.io/github/license/louiscrocker/BADWOLF_FTXUI?color=black" alt="MIT License"></a>
  <a href="https://github.com/louiscrocker/BADWOLF_FTXUI/actions"><img src="https://github.com/louiscrocker/BADWOLF_FTXUI/actions/workflows/build.yaml/badge.svg" alt="Build"></a>
  <a href="https://codecov.io/gh/louiscrocker/BADWOLF_FTXUI"><img src="https://codecov.io/gh/louiscrocker/BADWOLF_FTXUI/branch/master/graph/badge.svg?token=C41FdRpNVA" alt="Coverage"></a>
  <a href="https://github.com/louiscrocker/BADWOLF_FTXUI/stargazers"><img src="https://img.shields.io/github/stars/louiscrocker/BADWOLF_FTXUI" alt="Stars"></a>
  <a href="https://repology.org/project/ftxui/versions"><img src="https://repology.org/badge/latest-versions/ftxui.svg" alt="Packaged versions"></a>
</p>

# FTXUI BadWolf — The C++ Terminal UI Framework

```
     ████████████████████████████████████████████████████████████
     ██  ⣾⣷⣦⡀  ⣶⣶  ⣶⣶⣶  ⣶⣶⣶  ⣠⣶⣶⣦   ⣶  ⣶  ⣶  ██  ┌─ FTXUI ─────────────────┐
     ██ ⣿⣿⣿⣿⣿  ──  ─────  ────  ────  ⣿⣿⣿⣿⣿  ██  │  ✅ Charts & Braille art  │
     ██  ⠛⠉⠉⠉   Braille Globe            ⠙⠋    ██  │  ✅ 3D Spinning Globe     │
     ██ ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░  ██  │  ✅ GeoJSON World Maps    │
     ██ ⡤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⠤⡄  ██  │  ✅ Markdown Renderer     │
     ██ ⡇ ╭──────────────────────────╮     ⡇  ██  │  ✅ Reactive State        │
     ██ ⡇ │  ▓▓▓▓▓▓▓▓▓▓░░░░░░░░░░░  │     ⡇  ██  │  ✅ Process Runner        │
     ██ ⡇ │  Progress: 62%           │     ⡇  ██  │  ✅ 6 Built-in Themes     │
     ██ ⡇ ╰──────────────────────────╯     ⡇  ██  │  ✅ Zero dependencies     │
     ████████████████████████████████████████████████████████████  └──────────────────────────┘
```

> Build beautiful terminal applications in C++ — inspired by React, as fast as bare metal.

<p align="center">
  <img src="doc/demos/globe.gif" width="49%" alt="A globe drawn in braille characters, spinning in a terminal">
  <img src="doc/demos/ftop.gif" width="49%" alt="ftop, a system monitor: per-core CPU bars, memory and a process table">
</p>
<p align="center">
  <img src="doc/demos/charts.gif" width="49%" alt="Line, bar, scatter and histogram charts in a terminal">
  <img src="doc/demos/command_palette.gif" width="49%" alt="A command palette opened with Ctrl+P, filtering as the user types">
</p>
<p align="center">
  <b><a href="https://louiscrocker.github.io/BADWOLF_FTXUI/">Try it in your browser</a></b>: the examples, compiled to WebAssembly.
</p>

**FTXUI BadWolf** is a cross-platform, zero-dependency C++ library for terminal UIs. Its functional
style (declarative DOM + reactive components) makes complex TUIs feel simple to write.
The new high-level `ftxui::ui` layer cuts boilerplate to near zero — a full interactive form
in 10 lines of code.

FTXUI BadWolf is built on top of [FTXUI](https://github.com/ArthurSonzogni/FTXUI) by Arthur Sonzogni — the
original reactive C++ terminal UI library. BadWolf extends it with a comprehensive high-level layer:
charts, maps, reactive state, SQL, networking, physics, and more.

---

## Why FTXUI BadWolf?

- **C++17, no dependencies** beyond the standard library: one CMake target,
  or one header.
- **A declarative layout**: `hbox`, `vbox`, `flex` and pipe-style decorators
  in place of coordinates and manual refreshes.
- **A high-level layer** (`ftxui::ui`): reactive state, forms, tables,
  braille charts, a 3D globe, GeoJSON maps, a Markdown renderer.
- **Runs where a terminal does**: Linux, macOS, Windows, and the browser
  through WebAssembly.
- **Tested**: 1,153 unit tests, run on Linux, macOS and Windows in CI.

---

## 30-Second Quick Start

**CMakeLists.txt:**
```cmake
include(FetchContent)
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/louiscrocker/BADWOLF_FTXUI
  GIT_TAG main
)
```

**main.cpp — a full interactive form:**
```cpp
#include <string>
#include "ftxui/ui.hpp"
using namespace ftxui::ui;

int main() {
  SetTheme(Theme::Nord());
  std::string name, email;
  auto form = Form()
    .Title("Sign Up")
    .Field("Name",  &name)
    .Field("Email", &email)
    .Submit("OK", []{ App::Active()->Exit(); });
  RunFullscreen(form.Build());
}
```

That's it. No `initscr()`, no `endwin()`, no manual `refresh()`.

---

## Feature Showcase

### 📊 Charts & Visualizations

Braille-rendered charts at sub-character resolution. All chart types share a fluent builder API.

```cpp
#include "ftxui/ui.hpp"
using namespace ftxui::ui;

// Multi-series line chart
auto chart = LineChart()
  .Title("CPU Usage")
  .Series("core0", data0, Color::Cyan)
  .Series("core1", data1, Color::Yellow)
  .Domain(0.f, 60.f).Range(0.f, 100.f)
  .ShowLegend(true).ShowAxes(true)
  .Build();

// Also: BarChart(), ScatterPlot(), Histogram(), Sparkline()
```

### 🌍 GeoJSON Maps & Globe

Render any GeoJSON data as a terminal map. Or spin a 3D globe — in braille.

```cpp
// Interactive world map with zoom/pan
auto geo = LoadGeoJSON("world.geojson");
auto map = GeoMap()
  .Data(geo)
  .Projection(Projection::Mercator)
  .ShowGraticule(true)
  .Build();

// 3D spinning globe
auto globe = GlobeMap()
  .LineColor(Color::GreenLight)
  .RotationSpeed(0.8)
  .Build();
```

### 🔄 Reactive State

`State<T>` wraps any value. Any mutation automatically triggers a redraw — no manual refresh calls.

```cpp
State<int> count(0);
State<std::string> status("idle");

auto ui = Renderer([&] {
  return vbox({
    text("Count: " + std::to_string(*count)) | bold,
    text("Status: " + *status),
  }) | border | center;
});
ui |= CatchEvent([&](Event e) {
  if (e == Event::ArrowUp) { count.Mutate([](int& v){ v++; }); return true; }
  return false;
});
RunFullscreen(ui);
```

### 🏗️ MVU Architecture

Full Elm/Bubbletea-style Model-View-Update pattern, typed and pure.

```cpp
struct Model { int count = 0; };
enum class Msg { Inc, Dec, Quit };

Model Update(Model m, Msg msg) {
  switch (msg) {
    case Msg::Inc:  m.count++; break;
    case Msg::Dec:  m.count--; break;
    case Msg::Quit: App::Active()->Exit(); break;
  }
  return m;
}

Element View(const Model& m) {
  return text(std::to_string(m.count)) | border | center;
}
```

### 📝 Markdown Renderer

Live-render Markdown in your terminal UI. Bold, italic, code blocks, tables, and links.

```cpp
auto preview = MarkdownComponent(markdown_source_string);
RunFullscreen(preview);
```

### ⚡ Process Runner

Stream subprocess stdout/stderr into a scrollable log panel.

```cpp
auto panel = ProcessPanel::Create();
panel->SetCommand("cmake --build . --parallel 8");
panel->Start();
RunFullscreen(panel->AsComponent());
```

### 📋 DataTable & Virtual List

Sortable, filterable tables and lists over arbitrary data types.

```cpp
struct Employee { std::string name, dept; int salary; };
std::vector<Employee> staff = { /* ... */ };

auto table = DataTable<Employee>()
  .Column("Name",   [](auto& e){ return e.name; })
  .Column("Dept",   [](auto& e){ return e.dept; })
  .Column("Salary", [](auto& e){ return "$" + std::to_string(e.salary); })
  .Data(&staff)
  .Sortable(true)
  .Build();
```

### 🎨 6 Built-in Themes

One call switches every component in your app.

```cpp
SetTheme(Theme::Nord());      // calm blue
SetTheme(Theme::Dracula());   // classic purple-dark
SetTheme(Theme::Monokai());   // warm editor colors
SetTheme(Theme::Dark());      // high-contrast dark
SetTheme(Theme::Light());     // light background
SetTheme(Theme::Default());   // cyan accent
```

Or build your own:
```cpp
SetTheme(Theme::Dark()
  .WithPrimary(Color::Magenta)
  .WithBorderStyle(ROUNDED));
```

### 🗂️ More High-Level Components

| Component | Description |
|---|---|
| `Form` | Fluent form builder: text, password, checkbox, radio, select, integer |
| `Wizard` | Multi-step guided flow with progress indicator |
| `Router` | Named view navigation with push/pop history |
| `CommandPalette` | Ctrl+P fuzzy command launcher |
| `FilePicker` | OS filesystem browser with keyboard navigation |
| `Tree` | Collapsible tree-view |
| `ConfigEditor` | Persistent key-value settings editor |
| `Keymap` | Keybinding registry with auto-generated help view |
| `WithNotifications` | Thread-safe toast overlay with auto-dismiss |
| `WithModal` / `WithDrawer` | Overlays and slide-in panels |
| `TabView` / `HSplit` / `VSplit` | Layout containers |
| `LogPanel` | Thread-safe scrolling log |
| `BackgroundTask` | `RunAsync<T>` thread-safe async with UI-thread callback |

---

## Games

Six small games ship in `apps/`, each one source file you can read in a
sitting. They run in a terminal on Linux, macOS and Windows, and
[in your browser](https://louiscrocker.github.io/BADWOLF_FTXUI/#games).

<p align="center">
  <img src="doc/demos/ftsnake.gif" width="49%" alt="ftsnake: a snake drawn in braille dots chasing food">
  <img src="doc/demos/ftmerge.gif" width="49%" alt="ftmerge: numbered tiles sliding and merging on a 4x4 board">
</p>
<p align="center">
  <img src="doc/demos/ftlife.gif" width="49%" alt="ftlife: Conway's Game of Life filling the terminal in braille dots">
  <img src="doc/demos/ftspace.gif" width="49%" alt="ftspace: a ship shooting rows of aliens, with particle explosions">
</p>
<p align="center">
  <img src="doc/demos/ftchess.gif" width="49%" alt="ftchess: a chess board with braille pieces, the engine playing itself">
  <img src="doc/demos/ftrogue.gif" width="49%" alt="ftrogue: a torch-lit dungeon being explored">
</p>

| Game | What it shows |
|---|---|
| [`ftsnake`](apps/ftsnake/main.cpp) | Snake, drawn in braille dots on a `Canvas` |
| [`ftmerge`](apps/ftmerge/main.cpp) | A sliding-tile merge puzzle: tiles animated with `Canvas::DrawText` |
| [`ftlife`](apps/ftlife/main.cpp) | Conway's Game of Life, one cell per braille dot, drawn with the mouse |
| [`ftspace`](apps/ftspace/main.cpp) | A fixed shooter with particles and generated aliens |
| [`ftchess`](apps/ftchess/main.cpp) | Chess against a small engine: braille pieces that slide, keyboard or mouse |
| [`ftrogue`](apps/ftrogue/main.cpp) | A roguelike: generated levels, line of sight, flickering true-colour torchlight |

```bash
cmake -S . -B build -DFTXUI_BUILD_APPS=ON
cmake --build build --target ftsnake ftmerge ftlife ftspace ftchess ftrogue
./build/apps/ftsnake
```

Each starts in a self-playing demo; press Enter to play.

---

## Installation

### CMake FetchContent (recommended)

```cmake
include(FetchContent)
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/louiscrocker/BADWOLF_FTXUI
  GIT_TAG main   # or a specific release tag
)
FetchContent_MakeAvailable(ftxui)

# Link to what you need:
target_link_libraries(my_app PRIVATE
  ftxui::ui        # high-level API (pulls in component, dom, screen)
  # ftxui::component  # interactive components only
  # ftxui::dom        # layout / elements only
  # ftxui::screen     # terminal rendering only
)
```

### Package Managers

FTXUI BadWolf is not in any package registry yet; use CMake FetchContent or the
single header. The packages named `ftxui` in vcpkg, Conan, Debian, Arch, Nix and
the others are upstream [FTXUI](https://github.com/ArthurSonzogni/FTXUI): they
provide `screen`, `dom` and `component`, but not the `ftxui::ui` layer.

### C++20 Modules

```cpp
import ftxui;
import ftxui.component;
import ftxui.dom;
import ftxui.screen;
```

Requires CMake 3.28+, Ninja generator, and a recent Clang/GCC/MSVC compiler.

---

## Architecture

### Dependency Stack

```
┌─────────────────────────────────────────────────────────────┐
│                    Your Application                          │
└──────────────────────────┬──────────────────────────────────┘
                           │ #include "ftxui/ui.hpp"
┌──────────────────────────▼──────────────────────────────────┐
│                  ftxui::ui  (BadWolf Layer)                   │
│                                                              │
│  Text & Richness    │  Data           │  AI & Intelligence   │
│  ─ TypewriterText   │  ─ JsonValue    │  ─ NLParser          │
│  ─ RichText         │  ─ Json::Parse  │  ─ UIGenerator       │
│  ─ AnsiParser       │  ─ JsonPath     │  ─ LLMAdapter        │
│                     │  ─ ReactiveJson │                      │
│  Reactive & Binding │  Visualization │  Networking           │
│  ─ Reactive<T>      │  ─ BrailleCanvas│  ─ CollabServer      │
│  ─ Bind<T>          │  ─ LineChart    │  ─ NetworkReactive   │
│  ─ ReactiveList<T>  │  ─ GeoMap       │  ─ LiveSource<T>     │
│  ─ ReactiveJson     │  ─ GlobeMap     │                      │
│                     │  ─ GalaxyMap    │  Animation           │
│  Themes             │               │  ─ AnimationLoop      │
│  ─ LCARS / Imperial │  WebAssembly  │  ─ Tween              │
│  ─ Enterprise/Rebel │  ─ WebGLRenderer│ ─ ParticleSystem    │
│  ─ Matrix/Dracula   │  ─ WasmBridge  │                      │
└─────────────────────┴───────────────┴──────────────────────┘
                           │ links against
┌──────────────────────────▼──────────────────────────────────┐
│              ftxui::component                                │
│  Interactive components, event loop, App runner              │
└──────────────────────────┬──────────────────────────────────┘
                           │ links against
┌──────────────────────────▼──────────────────────────────────┐
│                   ftxui::dom                                 │
│  Layout engine, Elements, Canvas, Flexbox                    │
└──────────────────────────┬──────────────────────────────────┘
                           │ links against
┌──────────────────────────▼──────────────────────────────────┐
│                  ftxui::screen                               │
│  Terminal I/O, Color, ANSI rendering, String utilities       │
└─────────────────────────────────────────────────────────────┘
```

### Distribution Options

| Method | Command | Best For |
|--------|---------|----------|
| **CMake FetchContent** | See below | Most projects |
| **vcpkg** | Not published yet (port in `packaging/vcpkg/`) | Enterprise / Windows |
| **Conan** | Not published yet (recipe in `packaging/conan/`) | Conan users |
| **Single-header** | `#define BADWOLF_IMPLEMENTATION` + `#include "ftxui.hpp"` (from `dist/`) | Small projects, no build system (core + portable `ui`) |
| **Homebrew** | Not published yet (formula in `packaging/homebrew/`) | macOS quick install |

### Single-Header Usage

`dist/ftxui.hpp` is the framework in one file, generated by `tools/amalgamate.py`.
No CMake and nothing to link but the standard library and threads:

```cpp
// In exactly ONE .cpp file in your project:
#define BADWOLF_IMPLEMENTATION
#include "ftxui.hpp"

// In all other files:
#include "ftxui.hpp"
```

```sh
g++ -std=c++20 -pthread myapp.cpp -o myapp
cl /std:c++20 /EHsc /utf-8 /bigobj myapp.cpp
```

**What is in it:** `screen`, `dom`, `component`, and the portable part of `ftxui::ui`:
reactive state, MVU, forms, tables, charts, globe and maps, markdown, JSON, themes,
layout, physics, and the rest of the modules that build on every platform.

**What is not:** the modules that need POSIX sockets, `dlopen`, `popen` or SQLite:
`sql`, `collab`, `distributed`, `live_source`, `llm_bridge`, `multiplayer`,
`network_reactive`, `plugin`, `process_panel`, `video`, `voice`, `voice_theme`,
`nl_theme`, `codegen`, `wasm_bridge` and `web_bridge`. Use CMake for those.

On Windows the implementation file is compiled with `UNICODE` and `NOMINMAX`
(the header defines them if you have not); include `<windows.h>` after it, not before.
`dist/test_amalgamate.cpp` is the smoke test, and it runs as part of `ctest`.

You can use any layer independently, or build from the top down with `ftxui::ui`.

---

## Documentation

| Resource | Link |
|---|---|
| Website | [louiscrocker.github.io/BADWOLF_FTXUI](https://louiscrocker.github.io/BADWOLF_FTXUI/) |
| API Reference | [louiscrocker.github.io/BADWOLF_FTXUI/api](https://louiscrocker.github.io/BADWOLF_FTXUI/api/) |
| Getting Started | [doc/getting-started.md](doc/getting-started.md) |
| Cookbook (30+ recipes) | [doc/cookbook.md](doc/cookbook.md) |
| High-Level UI Layer | [doc/ui-layer.md](doc/ui-layer.md) |
| Migrating from ncurses | [doc/migration-ncurses.md](doc/migration-ncurses.md) |
| Migrating from Bubbletea | [doc/migration-bubbletea.md](doc/migration-bubbletea.md) |
| Migrating from Textual | [doc/migration-textual.md](doc/migration-textual.md) |
| Migrating from Ratatui | [doc/migration-ratatui.md](doc/migration-ratatui.md) |
| Live Examples (WASM) | [louiscrocker.github.io/BADWOLF_FTXUI/examples](https://louiscrocker.github.io/BADWOLF_FTXUI/examples/) |
| CMake Starter Project | [ftxui-starter](https://github.com/ArthurSonzogni/ftxui-starter) |
| Bazel Starter Project | [ftxui-bazel](https://github.com/ArthurSonzogni/ftxui-bazel) |

Available in: [English](https://louiscrocker.github.io/BADWOLF_FTXUI/api/) · [Français](https://louiscrocker.github.io/BADWOLF_FTXUI/api/fr/) · [Español](https://louiscrocker.github.io/BADWOLF_FTXUI/api/es/) · [繁體中文](https://louiscrocker.github.io/BADWOLF_FTXUI/api/zh-TW/) · [简体中文](https://louiscrocker.github.io/BADWOLF_FTXUI/api/zh-CH/) · [日本語](https://louiscrocker.github.io/BADWOLF_FTXUI/api/ja/)

---

## Core DOM API (Low-Level)

For those who want fine-grained control, the DOM layer is always available:

```cpp
#include "ftxui/dom/elements.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/app.hpp"
using namespace ftxui;

int main() {
  auto document = vbox({
    hbox({ text("one") | border, text("two") | border | flex }),
    gauge(0.62f) | color(Color::Cyan),
    hbox({ text("Press "), text("q") | bold, text(" to quit") }),
  });

  auto screen = App::TerminalOutput();
  screen.Loop(Renderer([&]{ return document; }));
}
```

**DOM features at a glance:**

<details><summary>Layout</summary>

- `hbox` / `vbox` / `gridbox` / `flexbox` — arrange elements
- `flex` / `flex_grow` / `flex_shrink` — responsive sizing
- `filler()` — push elements apart

</details>

<details><summary>Styling</summary>

- `bold` · `italic` · `dim` · `inverted` · `underlined` · `blink` · `strikethrough`
- `color(Color::X)` · `bgcolor(Color::X)` — 256-color and true-color support
- `hyperlink("url")` — clickable links in supporting terminals

</details>

<details><summary>Borders & Separators</summary>

- `border` · `borderStyled(ROUNDED)` · `borderDouble` · `borderHeavy`
- `separator()` · `separatorLight()` · `separatorHeavy()`

</details>

<details><summary>Advanced</summary>

- `canvas(w, h, fn)` — braille pixel canvas
- `table(cells)` — grid table with full cell styling
- `paragraph(text)` — auto-wrapping text
- `scrollable` — scrollable regions

</details>

---

## Platform Support

| Platform | Status |
|---|---|
| Linux | ✅ Primary target: everything, including the full `ui` extension |
| macOS | ✅ Primary target: everything, including the full `ui` extension |
| Windows | ✅ Core (`screen`, `dom`, `component`) and most of `ui`; the POSIX-only `ui` modules below are not built |
| WebAssembly | ✅ Core |
| FreeBSD | ✅ Core |

**POSIX-only `ui` modules.** These use POSIX sockets, `dlopen`, `popen` or
process APIs (or build on a module that does) and have no Windows
implementation yet, so CMake leaves them out of `ui` on Windows, along with
their tests and examples, and `ftxui/ui.hpp` does not include their headers
there: `collab`, `distributed`, `live_source`, `llm_bridge`, `multiplayer`,
`network_reactive`, `plugin`, `process_panel`, `video`, `voice`,
`wasm_bridge`, `web_bridge`, `codegen`, `nl_theme`, `voice_theme`.

**What CI checks.** Every push builds everything and runs every test on Linux
with GCC. The full matrix (Linux Clang, Windows MSVC, macOS, Bazel and C++20
modules, both core only, plus the Python bindings, apps, demos and docs) runs
for releases (`v*` tags) or when started by hand (Actions → Run workflow).

---

## WebAssembly

Any BadWolf app can be compiled to WebAssembly and run directly in a browser.

```bash
# Configure with Emscripten
emcmake cmake -S . -B build-wasm -DFTXUI_BUILD_WASM=ON
cmake --build build-wasm
```

Then serve the output with the required COOP/COEP headers (e.g. using
`examples/run_webassembly.py`) and open `badwolf_playground.html` in a browser.

See the [live playground](docs/playground.html) and
[cmake/ftxui_wasm.cmake](cmake/ftxui_wasm.cmake) for full details.

---

## Contributing

Contributions are welcome! Please read the [contributing guide](.github/CONTRIBUTING.md) and open a PR.

- 🐛 [Report a bug](.github/ISSUE_TEMPLATE/bug_report.md)
- 💡 [Request a feature](.github/ISSUE_TEMPLATE/feature_request.md)
- 📖 [Improve documentation](doc/)

---

## License

MIT. The original FTXUI is © [Arthur Sonzogni](https://github.com/ArthurSonzogni) and contributors; the BadWolf
layer (`ftxui::ui`, the apps, the bindings and their tests and examples) is © 2026 Lou Crocker / BADWOLF Software LLC.

See [LICENSE](LICENSE) for the full text.
