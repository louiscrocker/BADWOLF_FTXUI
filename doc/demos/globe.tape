# Records doc/demos/globe.gif. Run from the repository root, after
# building the examples and the apps into build/ (see
# .github/workflows/demos.yaml):  vhs doc/demos/globe.tape
# The committed GIF was also reduced to 16 colours, which VHS does not do:
# a full-colour recording of the moving globe is about 6 MB.
Output doc/demos/globe.gif
Set Shell bash
Set FontSize 12
Set Width 825
Set Height 495
Set Padding 12
Set Framerate 12
Set TypingSpeed 80ms

Hide
Type "clear && build/examples/ui/ftxui_example_globe_demo"
Enter
Sleep 1s
Show
Sleep 7s
Screenshot doc/demos/globe.png
Hide
Type "q"
Sleep 500ms
