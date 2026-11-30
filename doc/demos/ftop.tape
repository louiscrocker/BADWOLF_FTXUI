# Records doc/demos/ftop.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftop.tape
Output doc/demos/ftop.gif
Set Shell bash
Set FontSize 15
Set Width 1100
Set Height 660
Set Padding 12
Set Framerate 15
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftop"
Enter
Sleep 1s
Show
Sleep 7s
Screenshot doc/demos/ftop.png
Hide
Type "q"
Sleep 500ms
