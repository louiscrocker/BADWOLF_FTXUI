# Records doc/demos/ftsnake.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/ftsnake.tape
Output doc/demos/ftsnake.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 540
Set Padding 12
Set Framerate 20
Set TypingSpeed 80ms

Hide
Type "clear && build/apps/ftsnake"
Enter
Sleep 1s
Show
Sleep 9s
Screenshot doc/demos/ftsnake.png
Hide
Type "q"
Sleep 500ms
