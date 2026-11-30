# Records doc/demos/command_palette.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/command_palette.tape
Output doc/demos/command_palette.gif
Set Shell bash
Set FontSize 15
Set Width 1100
Set Height 660
Set Padding 12
Set Framerate 15
Set TypingSpeed 80ms

Hide
Type "clear && build/examples/ui/ftxui_example_command_palette_demo"
Enter
Sleep 1s
Show
Sleep 1500ms
Ctrl+P
Sleep 1500ms
Type "th"
Sleep 1500ms
Down
Sleep 800ms
Down
Sleep 1500ms
Enter
Sleep 2s
Screenshot doc/demos/command_palette.png
Hide
Type "q"
Sleep 500ms
