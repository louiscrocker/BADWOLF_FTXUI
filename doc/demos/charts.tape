# Records doc/demos/charts.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/charts.tape
Output doc/demos/charts.gif
Set Shell bash
Set FontSize 15
Set Width 1100
Set Height 660
Set Padding 12
Set Framerate 15
Set TypingSpeed 80ms

Hide
Type "clear && build/examples/ui/ftxui_example_charts_demo"
Enter
Sleep 1s
Show
Sleep 6s
Screenshot doc/demos/charts.png
Hide
Type "q"
Sleep 500ms
