# Records doc/demos/ftmerge.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftmerge.tape
Output doc/demos/ftmerge.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 540
Set Padding 12
Set Framerate 20
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftmerge"
Enter
Sleep 1s
Show
Sleep 9s
Screenshot doc/demos/ftmerge.png
Hide
Type "q"
Sleep 500ms
