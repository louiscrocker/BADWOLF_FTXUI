Changelog
=========

Next
----

### Games

- Six small games in `apps/`, one source file each, built with `-DFTXUI_BUILD_APPS=ON` on Linux, macOS and Windows and for the browser with the examples:
  - `ftsnake`: snake, drawn in braille dots on a `Canvas`.
  - `ftmerge`: a sliding-tile merge puzzle with animated tiles (`ftmerge 5` for a 5x5 board).
  - `ftlife`: Conway's Game of Life with one cell per braille dot, coloured by age; the mouse draws cells.
  - `ftspace`: a fixed shooter with particles, whose aliens are generated afresh for every wave.
  - `ftchess`: chess against a small alpha-beta engine, with braille pieces that slide across the board; keyboard or mouse. A pawn always promotes to a queen.
  - `ftrogue`: a roguelike with five generated levels, line of sight by shadow casting, and flickering true-colour light from the torch and the braziers.
- Each is driven from `OnAnimation()` on the main loop, with no thread, and starts in a self-playing demo.
- `ftspace` and `ftrogue` paint their own dark background, so they look the same on a terminal whose background is not black.

### Bug fixes

- Windows: the main loop runs at 60 frames a second. It slept with `sleep_for()`, which wakes on the 15.6ms system timer, so animations ran at about 30. It now waits on a high-resolution timer (Windows 10 1803 and later).

### Packaging

- The release workflow builds the macOS packages again (CPack's NuGet generator is not used there: the runners have no `nuget`), and one platform failing no longer cancels the others.

### Website

- Removed figures that had no measurement or source behind them: the startup-time and memory numbers, the comparison table with other libraries, the WebGL timing table and the quotations on the home page. The test count is the real one (1,153).
- `docs/executive.html` is deleted.
- The typewriter page's example uses its own text.

1.0.0 (2026-11-21)
------------------

The first FTXUI BadWolf release. BadWolf is a fork of
[FTXUI](https://github.com/ArthurSonzogni/FTXUI) taken after its 6.1.9, with
the `ftxui::ui` layer on top. Its version numbers start again at 1.0.0; the
entries below this one are upstream FTXUI's history.

### Website and live examples

- The site is published to GitHub Pages: the hand-written pages at the root, the API reference under `/api/`, and every example built for the browser under `/examples/`. The home page and the playground run an example in place, and the examples gallery links each one that runs in a browser.
- The example runner works with current Emscripten again (its service worker missed the pthread worker script, so no example started), and has an `?embed=1` mode.

### Bug fixes

- Animation from a background thread is drawn in a native terminal. The globe, the typewriter, the galaxy and spatial views, `AnimationLoop`, `ProcessPanel` and the collaboration views advanced their state on a thread and then posted an empty task, which runs on the UI thread but does not ask for a frame, so the screen stayed as it was until a key was pressed. They post `Event::Custom` now. (The browser build redraws every tick, which hid it.)
- `MultiplayerServer::Stop()` no longer hangs on macOS when the accept thread is already waiting for a connection.

### Apps

- `ftop` runs on Windows: per-core CPU, memory, uptime, the process list with CPU and memory per process, and kill. Windows has no load average, so that row shows busy cores smoothed over 1, 5 and 15 minutes. The process table has column separators on every platform.

### Single header and attribution

- `dist/ftxui.hpp` now compiles as one translation unit with GCC, Clang and MSVC. It carries `screen`, `dom`, `component` and the portable `ftxui::ui` modules; the modules that need POSIX sockets, `dlopen`, `popen` or SQLite are left out and built with CMake. `tools/amalgamate.py` expands includes in place, renames file-local names that collide once the sources share a translation unit, and has a `--check` mode. `ctest` builds and runs `dist/test_amalgamate.cpp`.
- The files of the BadWolf layer carry a BADWOLF Software copyright line next to Arthur Sonzogni's; the README and LICENSE credit upstream FTXUI.

### New: `ftxui::ui` — High-Level API Layer

A new `ftxui::ui` namespace provides a Go-inspired (Bubbletea/tview style) high-level API
that abstracts away boilerplate. Single include: `#include "ftxui/ui.hpp"`. New CMake target: `ftxui::ui`.

**Core infrastructure:**
- `Theme` — 6 built-in presets (Default/Dark/Light/Nord/Dracula/Monokai), global `SetTheme`/`GetTheme`, `ScopedTheme`, `SaveTheme`/`LoadTheme` for persistence.
- `State<T>` — reactive wrapper; `Set()`/`Mutate()` auto-trigger redraws.
- `MVU<Model,Msg>` — Elm/Bubbletea Model-View-Update architecture template.
- `BackgroundTask` — `RunAsync<T>(work, on_complete)` thread-safe async with UI-thread callback.
- `App::Fullscreen()` / `App::Fit()` / `App::Fixed(w,h)` — one-liner app runners.

**Interactive components:**
- `Form` — fluent field builder: `Field`/`Password`/`Multiline`/`Check`/`Radio`/`Select`/`Integer`/`Float`/`Section`/`Submit`/`Cancel`.
- `TextInput` — standalone input with label, validation, error message, char limit, password mode.
- `DataTable<T>` — sortable, selectable, filterable interactive table.
- `List<T>` — filterable item list with custom renderer and `Label()` extractor.
- `Tree` — collapsible tree-view via `TreeNode::Leaf`/`Branch`.
- `Router` — named view navigation with `Push`/`Pop`/`Replace` history stack.
- `CommandPalette` — Ctrl+P fuzzy command launcher with categories.
- `Wizard` — multi-step guided flow with progress indicator.
- `FilePicker` — OS filesystem browser with filter, hidden-file toggle, keyboard navigation.

**Overlays & dialogs:**
- `WithConfirm` / `WithAlert` / `WithHelp` — overlay decorators.
- `WithModal` — general-purpose centered modal with configurable button row.
- `WithDrawer` — slide-in panel anchored to Left/Right/Bottom.
- `Notification` / `WithNotifications` — thread-safe toast overlay with auto-dismiss.

**Layout & widgets:**
- `Panel`, `Row`, `Column`, `HSplit`, `VSplit`, `TabView`, `StatusBar`, `ScrollView`, `Labeled`.
- `Grid(cols)` — auto-fill column grid with `Cell`/`CellComponent`, gap support.
- `SimpleTable` — DOM table builder with alternate rows.
- `Badge`, `EmptyState`, `LabeledSeparator`, `Kbd`, `StatusDot`.
- `ThemedProgressBar`, `WithSpinner`.
- `Sparkline` — inline braille mini-chart.

**Charts (braille-rendered via `ftxui::Canvas`):**
- `BrailleCanvas` — coordinate-system canvas with `Plot`/`Scatter`/`DrawFunction`/`Axes`/`Grid`.
- `LineChart` — multi-series line chart with legend, auto-scaling.
- `BarChart` — horizontal/vertical bar chart with value labels.
- `ScatterPlot` — multi-series scatter chart.
- `Histogram` — frequency distribution chart.

**GeoJSON & terminal maps:**
- `ParseGeoJSON` / `LoadGeoJSON` — zero-dependency GeoJSON parser (Point/LineString/Polygon/MultiPolygon/FeatureCollection).
- `GeoMap` — braille terminal map renderer with Equirectangular/Mercator projection, graticule grid, zoom/pan, feature selection.
- `GlobeMap` — animated 3D spinning globe rendered in braille; configurable rotation speed, tilt, graticule grid.

**Markdown:**
- `MarkdownComponent` / `MarkdownElement` — live Markdown renderer supporting bold, italic, code spans, fenced code blocks, ATX headings, ordered/unordered lists, blockquotes, horizontal rules, and links.

**Process runner:**
- `ProcessPanel` — subprocess runner that streams stdout/stderr into a scrollable log panel. Start/stop/restart, SIGTERM on `Stop()`, auto-scroll.
- `LogPanel` — thread-safe scrolling log panel; `AppendLine()` safe from any thread.

**Virtual table:**
- `VirtualTable<T>` — virtualized table for large datasets; renders only visible rows; supports sorting, keyboard navigation, and row selection.

**Config:**
- `ConfigEditor` — persistent key-value settings editor (String/Int/Float/Bool fields, auto-load/save).
- `Keymap` — `Bind("Ctrl+X", fn, "desc")` key registry with `.AsDecorator()` and `.HelpElement()`.

**Tests:** 94+ unit tests in `src/ftxui/ui/` covering all major components.

**Examples** (in `examples/ui/`):
`form_demo`, `mvu_counter`, `mvu_todo`, `layout_demo`, `keymap_demo`, `state_demo`,
`simple_table_demo`, `progress_demo`, `datatable_demo`, `list_demo`, `tree_demo`,
`router_demo`, `command_palette_demo`, `notification_demo`, `wizard_demo`, `log_demo`,
`filepicker_demo`, `config_demo`, `charts_demo`, `geomap_demo`, `globe_demo`,
`markdown_demo`, `process_demo`, `virtual_table_demo`, `showcase`, `new_features_demo`.

### Doc
- Fix broken Doxygen output. See @markmandel in #1029.
- Use Doxygen awesome. Add our own theme.
- Break the documentation into several pages.
- Complete README overhaul — comparison table, feature showcase, one-line examples.
- New: `doc/getting-started.md` — step-by-step beginner tutorial.
- New: `doc/cookbook.md` — 30+ copy-paste recipes.
- New: `doc/ui-layer.md` — full `ftxui::ui` API reference.
- New: `doc/migration-ncurses.md` — side-by-side ncurses → FTXUI migration guide.
- New: `doc/migration-bubbletea.md` — Bubbletea/Go → FTXUI migration guide.
- New: `doc/migration-textual.md` — Textual/Python → FTXUI migration guide.
- New: `doc/migration-ratatui.md` — Ratatui/Rust → FTXUI migration guide.
- New: `.github/ISSUE_TEMPLATE/bug_report.md` and `feature_request.md`.
- New: `.github/PULL_REQUEST_TEMPLATE.md`.

### Build
- Feature: Support C++20 modules. 
  This requires:
  - Using the Ninja or MSVC generator
  - A recent Clang/GCC/MSVC compiler.
  - Cmake 3.28 or higher.
  Usage:
  ```cpp
  import ftxui;
  import ftxui.component;
  import ftxui.dom;
  import ftxui.screen;
  import ftxui.util;
  ```
  Thanks @mikomikotaishi for PR #1015.
- Remove dependency on 'pthread'.
- Bugfix: Bazel target @ftxui is now visible. Thanks @dskkato in #1157.

### General
- Breaking (Renames):
  - `Pixel` is renamed to `Cell`.
  - `Image` is renamed to `Surface`.
  - `ScreenInteractive` is renamed to `App`.
  - `PixelAt` method is renamed to `CellAt`.
  Compatibility aliases and headers are provided to avoid breaking existing code.

- Breaking. Move to `std::string_view` instead of `const std::string&` where
  applicable. This yields better interoperability with string literals and
  avoids unnecessary copies. Thanks @mikomikotaishi for PR #1154

### Component
- Fix `Input` cursor positioning and scroll stability. See #1196. Thanks @739C1AE2.
- Fix `Input` support for non-ASCII characters in password mode. See #1196. Thanks @739C1AE2.
- Performance: Mitigate cursor flickering during redraw in `App`. See #1196. Thanks @739C1AE2.
- Feature: POSIX Piped Input Handling.
  - Allows FTXUI applications to read data from stdin (when piped) while still receiving keyboard input from the terminal.
  - Enabled by default.
  - Can be disabled using `App::HandlePipedInput(false)`.
  - Only available on Linux and macOS.
  Thanks @HarryPehkonen for PR #1094.
- Fix App::FixedSize screen stomps on the preceding terminal
  output. Thanks @zozowell in #1064.
- Fix vertical `ftxui::Slider`. The "up" key was previously decreasing the
  value. Thanks @its-pablo in #1093 for reporting the issue.
- Fix Windows UTF-16 key input handling. Emoji and other code points outside the
  Basic Multilingual Plane (BMP) are now correctly processed. Thanks @739C1AE2
  in #1160 for fixing the issue.
- Fix Input style is now colorschem agnostic. Thanks @Smail in #1170 for reporting
  and fixing the issue.
- Fix `App::Post(..)` is now thread safe. Thanks @739C1AE2 in
  ~1183 for reporting the issue. This regressed in non released versions.

### Dom
- Bugfix: `dbox` now propagates focus from top-most layers to bottom-most
  layers, matching the visual representation. See #1213. Thanks @vtnerd.
- Feature: Support for table border decorators. This allows for instance to
  color the border of a table. Thanks @Sckab in #1186 for proposing it.
- Fix integer overflow in `ComputeShrinkHard`. Thanks @its-pablo in #1137 for
  reporting and fixing the issue.
- Add specialization for `vbox/hbox/dbox` to allow a container of Element as
  as input. Thanks @nbusser in #1117.
- Bugfix: In the gridbox, add the children to the tree so that the default
  behaviors inherited from Node are correctly implemented. Thanks KenReneris for
  #1070.
- Update: The `gauge` in a flexible now takes the available space in the
  opposite direction. Thanks @Ardet696 in #1203.

### Screen
- Performance: Optimize `Screen::ToString()`, `Color::Print()` and
  `string_width()`. 
  This was achieved by:
  1. Skipping calling `string_width` for cells with single-byte data (the
     primary driver for performance gains).
  2. Pre-allocating memory for the output string.
  3. Optimizing the ASCII path for string width calculation.
  Benchmarks show a significant improvement:
  - Basic rendering: ~27% faster.
  - Text rendering: ~27% faster.
  - Styled rendering: ~38% faster.
  Thanks @killerdevildog for initiating (2) in #1188.

6.1.9 (2025-05-07)
------------

### Build
If all goes well (pending), ftxui should appear in the Bazel central repository.
It can be imported into your project using the following lines:

**MODULE.bazel**
```bazel
bazel_dep(name = "ftxui", version = "6.1.9")
```

Thanks @robinlinden and @kcc for the reviews.

### dom
- Bugfix: Restore the `dbox` behavior from ftxui 5.0.0. To apply bgcolor
  blending between the two layers, a new `dboxBlend` will be added.

6.1.8 (2025-05-01)
------------------

### Build
- Feature: Support `bazel` build system. See #1032.
  Proposed by Kostya Serebryany @kcc

  **BUILD.bazel**
  ```bazel
  deps = [
    // Depend on the whole library:
    "@ftxui//:ftxui",

    // Choose a specific submodule:
    "@ftxui//:component",
    "@ftxui//:dom",
    "@ftxui//:screen",
  ]
  ```

### Component
- Bugfix: Fix a crash with ResizeableSplit. See #1023.
  - Clamp screen size to terminal size.
  - Disallow `ResizeableSplit` with negative size.

### Dom
- Bugfix: Disallow specifying a negative size constraint. See #1023.


6.0.2 (2025-03-30)
-----

### Component
- BugFix: Fix major crash on Windows affecting all components. See #1020
- BugFix: Fix focusRelative.

6.0.1 (2025-03-28)
-----

Same as v6.0.0.

Due to a problem tag v6.0.0 was replaced. This isn't a good practice and affect
developers that started using it in the short timeframe. Submitting a new
release with the same content is the best way to fix this.

See #1017 and #1019.

6.0.0 (2025-03-23)
-----

### Component
- Feature: Add support for raw input. Allowing more keys to be detected.
- Feature: Add `App::ForceHandleCtrlC(false)` to allow component
  to fully override the default `Ctrl+C` handler.
- Feature: Add `App::ForceHandleCtrlZ(false)` to allow component
  to fully override the default `Ctrl+Z` handler.
- Feature: Add `Mouse::WeelLeft` and `Mouse::WeelRight` events on supported
  terminals.
- Feature: Add `Event::DebugString()`.
- Feature: Add support for `Input`'s insert mode. Add `InputOption::insert`
  option. Added by @mingsheng13.
- Feature: Add `DropdownOption` to configure the dropdown. See #826.
- Feature: Add support for Selection. Thanks @clement-roblot. See #926.
  - See `App::GetSelection()`.
  - See `App::SelectionChange(...)` listener.
- Bugfix/Breaking change: `Mouse transition`:
  - Detect when the mouse move, as opposed to being pressed.
    The Mouse::Moved motion was added.
  - Dragging the mouse with the left button pressed now avoids activating
    multiple checkboxes.
  - A couple of components are now activated when the mouse is pressed,
  as opposed to being released.
  This fixes: https://github.com/louiscrocker/FTXUI_BADWOLF/issues/773
  This fixes: https://github.com/louiscrocker/FTXUI_BADWOLF/issues/792
- Bugfix: mouse.control is now reported correctly.
- Feature: Add `App::FullscreenPrimaryScreen()`. This allows
  displaying a fullscreen component on the primary screen, as opposed to the
  alternate screen.
- Bugfix: `Input` `onchange` was not called on backspace or delete key.
  Fixed by @chrysante in chrysante in PR #776.
- Bugfix: Propertly restore cursor shape on exit. See #792.
- Bugfix: Fix cursor position in when in the last column. See #831.
- Bugfix: Fix `ResizeableSplit` keyboard navigation. Fixed by #842.
- Bugfix: Fix `Menu` focus. See #841
- Feature: Add `ComponentBase::Index()`. This allows to get the index of a
  component in its parent. See #932
- Feature: Add `EntryState::index`. This allows to get the index of a menu entry.
  See #932
- Feature: Add `SliderOption::on_change`. This allows to set a callback when the
  slider value changes. See #938.
- Bugfix: Handle `Dropdown` with no entries.
- Bugfix: Fix crash in `LinearGradient` due to float precision and an off-by-one
          mistake. See #998.

### Dom
- Feature: Add `italic` decorator. For instance:
  ```cpp
  auto italic_text = text("Italic text") | italic;
  ```
  ```cpp
  auto italic_text = italic(text("Italic text"));
  ```
  Proposed by @kenReneris in #1009.
- Feature: Add `hscroll_indicator`. It display an horizontal indicator
  reflecting the current scroll position. Proposed by @ibrahimnasson in
  [issue 752](https://github.com/louiscrocker/FTXUI_BADWOLF/issues/752)
- Feature: Add `extend_beyond_screen` option to `Dimension::Fit(..)`, allowing
  the element to be larger than the screen. Proposed by @LordWhiro. See #572 and
  #949.
- Feature: Add support for Selection. Thanks @clement-roblot. See #926.
  - See `selectionColor` decorator.
  - See `selectionBackgroundColor` decorator.
  - See `selectionForegroundColor` decorator.
  - See `selectionStyle(style)` decorator.
  - See `selectionStyleReset` decorator.
- Breaking change: Change how "focus"/"select" are handled. This fixes the
  behavior.
- Breaking change: `Component::OnRender()` becomes the method to override to
  render a component. This replaces `Component::Render()` that is still in use
  to call the rendering method on the children. This change allows to fix a
  couple of issues around focus handling.

### Screen
- Feature: Add `Box::IsEmpty()`.
- Feature: Color transparency
    - Add `Color::RGBA(r,g,b,a)`.
    - Add `Color::HSVA(r,g,b,a)`.
    - Add `Color::Blend(Color)`.
    - Add `Color::IsOpaque()`

### Util
- Feature: Support arbitrary `Adapter` for `ConstStringListRef`. See #843.

### Build
- Support for cmake's "unity/jumbo" builds. Fixed by @ClausKlein.

5.0.0
-----

### Component
- Breaking: MenuDirection enum is renamed Direction
- Breaking: GaugeDirection enum is renamed Direction
- Breaking: Direction enum is renamed WidthOrHeight
- Breaking: Remove `ComponentBase` copy constructor/assignment.
- Breaking: MenuOption::entries is renamed MenuOption::entries_option.
- Breaking: `Ref<{Component}Option>` becomes `{Component}Option` in component constructors.
- Feature: `ResizeableSplit` now support arbitrary element as a separator.
- Feature: `input` is now supporting multiple lines.
- Feature: `input` style is now customizeable.
- Bugfix: Support F1-F5 from OS terminal.
- Feature: Add struct based constructor:
  ```cpp
  Component Button(ButtonOption options);
  Component Checkbox(CheckboxOption options);
  Component Input(InputOption options);
  Component Menu(MenuOption options);
  Component MenuEntry(MenuEntryOption options);
  Component Radiobox(RadioboxOption options);
  Component Slider(SliderOption<T> options);
  Component ResizableSplit(ResizableSplitOption options);
  ```
- Feature: Add `App::TrackMouse(false)` disable mouse support.

### Dom
- Feature: Add `hyperlink` decorator. For instance:
  ```cpp
  auto link = text("Click here") | hyperlink("https://github.com/FTXUI")
  ```
  See the [OSC 8 page](https://gist.github.com/egmontkob/eb114294efbcd5adb1944c9f3cb5feda).
  FTXUI support proposed by @aaleino in [#662](https://github.com/louiscrocker/FTXUI_BADWOLF/issues/662).

### Screen
- Breaking: `WordBreakProperty` becomes a uint8_t enum. This yields a 0.8%
  performance improvement.
- Breaking: Remove user defined Pixel constructor and equality operator.
- Performance: 19% faster on benchmarks.


### Build
- Check version compatibility when using cmake find_package()
- Add `FTXUI_DEV_WARNING` options to turn on warnings when building FTXUI
- Turn OFF by default `FTXUI_BUILD_DOCS`
- Turn OFF by default `FTXUI_BUILD_EXAMPLE`

4.1.1
-----

### Component
- Fix: Support arrow keys in application mode
- Fix: Remove useless new line when using an alternative screen.

### Dom
- Feature: Add the dashed style for border and separator:
  - See `DASHED` enum, and  `separatorDashed()`, `borderDashed()` functions.
- Feature: Add colored borders.
  - See functions: `borderStyled(BorderStyle, Color)` and `borderStyled(Color)`.
- Feature: Add `LinearGradient`. It can be used in `color` and `bgColor`.
- Improvement: Color::Interpolate() uses gamma correction.
- Fix: Check the `graph` area is positive.

### Build/Install
- Use globally set CMAKE_CXX_STANDARD if it is set.
- Expose the pkg-config file
- Check version compatibility when using cmake find_package()

4.1.0  (Abandonned)
-----
This version is abandonned and must not be used. It introduced a breaking change in the API.

4.0.0
-----

### DOM
- Feature: more styles:
  - `strikethrough`
  - `underlinedDouble`
- Feature: Customize the cursor. Add the following decorators:
  - `focusCursorBlock`
  - `focusCursorBlockBlinking`
  - `focusCursorBar`
  - `focusCursorBarBlinking`
  - `focusCursorUnderline`
  - `focusCursorUnderlineBlinking`
- Bugfix: Fix `focus`/`select` when the `vbox`/`hbox`/`dbox` contains a
  `flexbox`
- Bugfix: Fix the selected/focused area. It used to be 1 cell larger/longer than
  requested
- Bugfix: Forward the selected/focused area from the child in gridbox.
- Bugfix: Fix incorrect Canvas computed dimensions.
- Bugfix: Support `vscroll_indicator` with a zero inner size.
- Bugfix: Fix `vscroll_indicator` hidding the last column.

### Component:
- Feature: Add the `Modal` component.
- Feature: `Slider` supports taking references for all its arguments.
- Feature: `Slider` supports `SliderOption`. It supports:
    - multiple directions.
    - multiple colors.
    - various values (value, min, max, increment).
- Feature: Define `App::Exit()`.
- Feature: Add `Loop` to give developers a better control on the main loop. This
  can be used to integrate FTXUI into another main loop, without taking the full
  control.
- Feature: `Input` supports CTRL+Left and CTRL+Right
- Feature: Use a blinking bar in the `Input` component.
- Improvement: The `Menu` keeps the focus when an entry is selected with the
  mouse.
- Bugfix: Add implementation of `ButtonOption::Border()`. It was missing.
- Bugfix: Provide the correct key for F1-F4 and F11.
- Feature: Add the `Hoverable` component decorators.

### Screen
- Feature: add `Box::Union(a,b) -> Box`
- Bugfix: Fix resetting `dim` clashing with resetting of `bold`.
- Feature: Add emscripten screen resize support.
- Bugfix: Add unicode 13 support for full width characters.
- Bugfix: Fix MSVC treating codecvt C++17 deprecated function as an error.

### Build
- Support using the google test version provided by the package manager.

3.0.0
-----

### Build
- **breaking**: The library prefix is now back to "lib" (the default). This
    means non-cmake users should not link against "libftxui-dom" for instance.

### Component
- **Animations** module! Components can implement the `OnAnimation` method and
  the animation::Animator to define some animated properties.
  - `Menu` now support animations.
  - `Button` now supports animations.
- Support SIGTSTP. (ctrl+z).
- Support task posting. `App::Post(Task)`.
- `Menu` can now be used in the 4 directions, using `MenuOption.direction`.
- `Menu` can display an animated underline, using
  `MenuOption.underline.enabled`.
- `Button` is now taking the focus in frame.
- **breaking** All the options are now using a transform function.
- **breaking** The `Toggle` component is now implemented using `Menu`.
- **bugfix** Container::Tab implements `Focusable()`.
- **bugfix** Improved default implementations of ComponentBase `Focusable()` and
  `ActiveChild()` methods.
- **bugfix** Automatically convert '\r' keys into '\n' for Linux programs that
  do not send the correct code for the return key, like the 'bind'.
  https://github.com/louiscrocker/FTXUI_BADWOLF/issues/337
- Add decorator for components:
  - `operator|(Component, ComponentDecorator)`
  - `operator|(Component, ElementDecorator)`
  - `operator|=(Component, ComponentDecorator)`
  - `operator|=(Component, ElementDecorator)`
  - Add the `Maybe` decorator.
  - Add the `CatchEvent` decorator.
  - Add the `Renderer` decorator.
- **breaking** remove the "deprectated.hpp" header and Input support for wide
    string.

### DOM:
- **breaking**: The `inverted` decorator now toggle in the inverted attribute.
- Add `gauge` for the 4 directions. Expose the following API:
```cpp
Element gauge(float ratio);
Element gaugeLeft(float ratio);
Element gaugeRight(float ratio);
Element gaugeUp(float ratio);
Element gaugeDown(float ratio);
Element gaugeDirection(float ratio, GaugeDirection);
```
- Add `separatorHSelector` and `separatorVSelector` elements. This can be used
  to highlight an area.
- Add the `automerge` decorator. This makes separator characters to be merged
  with others nearby.
- Fix the `Table` rendering function, to allow automerging characters.
- **Bugfix**: The `vscroll_indicator` now computes its offset and size
  correctly.
- Add the `operator|=(Element, Decorator)`

### Screen:
- Add: `Color::Interpolate(lambda, color_a, color_b)`.

2.0.0
-----

### Features:

#### Screen
- Add the `automerge` to the Pixel bit field. This now controls which pixels are
  automatically merged.

#### DOM:
- Add the `Canvas` class and `ElementFrom('canvas')` function. Together users of
  the library can draw using braille and block characters.
- Support `flexbox` dom elements. This is build symmetrically to the HTML one.
  All the following attributes are supported: direction, wrap, justify-content,
  align-items, align-content, gap
- Add the dom elements helper based on `flexbox`:
  - `paragraph`
  - `paragraphAlignLeft`
  - `paragraphAlignCenter`
  - `paragraphAlignRight`
  - `paragraphAlignJustify`
- Add the helper elements based on `flexbox`: `hflow()`, `vflow()`.
- Add: `focusPositionRelative` and `focusPosition`
- Add `Table` constructor from 2D vector of Element, instead of string.

#### Component 
- Add the `collapsible` component.
- Add the `App::WithRestoredIO`. This decorates a callback. This
  runs it with the terminal hooks temporarilly uninstalled. This is useful if
  you want to execute command using directly stdin/stdout/sterr.

### Bug

#### Table
- The `table` horizontal and vertical separator are now correctly expanded.

#### Component 
- `Input` shouldn't take focus when hovered by the mouse.
- Modifying `Input`'s during on_enter/on_change event is now working correctly.

### Breaking changes:
- The behavior of `paragraph` has been modified. It now returns en Element,
  instead of a list of elements.

0.11.1
------

# Component
- Feature: Support for PageUp/PageDown/Home/End buttons.
- Bugfix: Check the selected element are within bounds for Dropdown.

# Build
- Bugfix: Package library using the "Release config". Not debug.

0.11
----

## github workflow
- Add Windows ad MacOS artefacts.
- Merge all the workflows.

## Bug
- On Unix system, fallback to {80,25} screen dimension on failure.

## CMake
- Support for shared library, via `BUILD_SHARED_LIBS` option.
- Add library version and symlinks.

0.10 (2021-09-30)
--------------------

## Bug
- Fix the automated merge of borders.

### Dom
- `Table()` class to build stylised table.
   See https://github.com/louiscrocker/FTXUI_BADWOLF/discussions/228
- `vscroll_indicator`. Show a scrollbar indicator on the right.
- `separatorEmpty`. A separator drawing nothing.
- `separatorFixed`. A separator drawing the provided character.

### Component
- `Maybe`: Display an component conditionnally based on a boolean.
- `Dropdown`: A dropdown select list.

0.9 (2021-09-26)
----------------

The initial release where changelog where written.

This version includes:

### screen
- Style:
  - Bold.
  - Blink.
  - Dim.
  - Inverted.
  - Underlined.
  - Foreground color.
  - Background color.
- Support for UTF8 unicode.
  - Full wide character: 测试.
  - Combining characters: a⃒
- A Stencil buffer.
- Automatically merge box drawing characters.
- Detect terminal dimension.

### DOM

- Element:
  - `text` & `vtext`
  - `separator` and 5 variations.
  - `gauge`
  - `border` and 6 variations.
  - `window`
  - `spinner`
  - `paragraph` and `hflow`.

- Layout:
  - `hbox`
  - `vbox`
  - `dbox`
  - `gridbox`
  - `frame`: Drawing inside a virtual area, potentially larger than the real
             one.
  - `focus`, `select`: scroll the inner view of a frame, to be in view.
  - `flex` & 8 variations. `filler`
  
- Decorators:
  - `bold`
  - `dim`
  - `inverted`
  - `blink`
  - `color`
  - `bgcolor`
  - `clearunder`

### Component

- Container:
  - `Container::Vertical`
  - `Container::Horizontal`
  - `Container::Tab`
- `Button`
- `Checkbox`
- `Input`
- `Menu`
- `MenuEntry`
- `Radiobox`
- `Toggle`
- `Slider`
- `Renderer` & variations
- `CatchEvent`

### MISC

- Fuzzer
- Tests using gtest.
- Doxygen documentation
- IWYU
- 52 examples.
- Support for WebAssembly.
- Support for Window and fallback for broken terminal.

## [BadWolf 1.0.0] - 2026-03-25

### Added — FTXUI BadWolf high-level API layer

#### Core
- `ftxui::ui` namespace with Theme (11 presets), App runners, MVU pattern

#### Reactive & Binding
- `Reactive<T>`, `Computed<T>`, `ReactiveGroup`
- `Bind<T>` two-way binding, `BindModel`, `DataContext`
- `ReactiveList<T>` observable collections
- `ReactiveJson` JSON reactive state

#### Data Types
- `JsonValue` — full JSON type (null/bool/number/string/array/object)
- `Json::Parse` / `Json::Stringify` — RFC 8259 compliant
- `JsonPath` — JSONPath subset (`$.users[*].name`)
- `JsonTreeView`, `JsonTableView`, `JsonForm`, `JsonDiff`

#### Text & Richness
- `TextStyle` fluent builder — all 9 ANSI attributes + TrueColor
- `RichText` inline markup `[bold red]text[/]`
- `AnsiParser` ANSI escape sequence decoder
- `TypewriterText`, `TypewriterSequence`, `Console`, `ConsolePrompt`
- `Markdown` component

#### Visualization
- `LineChart`, `BarChart`, `ScatterPlot`, `Histogram`, `Sparkline`
- `BrailleCanvas` with adaptive scaling
- `GeoMap` with NE110m world map, mouse pan/zoom
- `GlobeMap` spinning 3D orthographic
- `GalaxyMap` 3D star fields (StarWars + StarTrek catalogs)

#### Animation
- `AnimationLoop` 60fps singleton
- `Tween` with 7 easing functions
- `ParticleSystem` (Explosion, WarpStreaks, Rain, Sparkle)
- `FadeIn`, `FadeOut`, `SlideIn` transitions

#### Networking & Collaboration
- `NetworkReactive` TCP shared state
- `CollabServer`/`CollabClient` multi-cursor TUI sessions
- `LiveSource<T>` — HTTP/Prometheus/FileTail/Stdin adapters

#### AI & Intelligence
- `NLParser` rule-based NL→UI intent engine
- `UIGenerator` generates Components from intents
- `LLMAdapter` Ollama/OpenAI bridge
- `Registry` C++ component marketplace + `badwolf install` CLI

#### Theming & Branding
- LCARS, Imperial, Rebel, Enterprise, Matrix themes
- `AlertSystem` Red/Yellow/Blue/AllClear with reactive borders
- LCARS layout engine (`LCARSPanel`, `LCARSBar`, `LCARSScreen`)

#### Developer Tools
- `WithDebugOverlay` (Ctrl+D), `WithInspector` (Ctrl+I)
- `EventRecorder` record/replay
- `UIBuilder` visual TUI composer

#### WebAssembly
- `cmake/ftxui_wasm.cmake` Emscripten support
- `WebGLRenderer` GPU-accelerated braille canvas
- `WasmBridge` unified native/WASM app runner
