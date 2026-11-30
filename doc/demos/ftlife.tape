# Records doc/demos/ftlife.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftlife.tape
Output doc/demos/ftlife.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 540
Set Padding 12
Set Framerate 20
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftlife"
Enter
Sleep 1s
Show
Sleep 8s
Screenshot doc/demos/ftlife.png
Hide
Type "q"
Sleep 500ms
