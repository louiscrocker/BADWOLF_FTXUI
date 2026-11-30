# Records doc/demos/ftchess.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftchess.tape
Output doc/demos/ftchess.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 640
Set Padding 12
Set Framerate 20
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftchess"
Enter
Sleep 1s
Show
Sleep 14s
Screenshot doc/demos/ftchess.png
Hide
Type "q"
Sleep 500ms
