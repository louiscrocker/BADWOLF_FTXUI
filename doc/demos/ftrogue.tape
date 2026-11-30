# Records doc/demos/ftrogue.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftrogue.tape
Output doc/demos/ftrogue.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 600
Set Padding 12
Set Framerate 20
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftrogue"
Enter
Sleep 1s
Show
Sleep 16s
Screenshot doc/demos/ftrogue.png
Hide
Type "q"
Sleep 500ms
