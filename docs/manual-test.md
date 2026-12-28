# Test on the real desktop

The automated tests run in an invisible session with another compositor, so a few things can only be checked by hand. Go
through this list after installing, and whenever something about windows and focus has changed. It takes five minutes.

Open Thunar in a folder with a few files.

1. **Opening.** Select a file and press Space. The preview opens in the middle of the monitor that you are working on, on the
   current workspace, in front of everything, and Escape works without clicking into it first.
2. **The other monitor.** Move Thunar to the other monitor and try again.
3. **No flash.** The window appears with its content. There is no empty or white moment, and the opening animation of the
   desktop looks normal.
4. **Closing.** After Escape, the arrow keys move the selection in Thunar right away, and the mouse is where it was. Try it with
   the mouse over Thunar and beside it.
5. **Return, focus on the program.** This is the default. Try it with a program that opens a new window, and with one that is
   running already, such as the browser. In both cases the program has the focus afterwards.
6. **Return, focus on Thunar.** Press `,` in the preview and choose Thunar, then try the same two programs. In both cases
   Thunar has the focus afterwards, also once the new window is there.
7. **Theme.** Leave a preview open and change the theme with themez. The colors follow without closing the preview.
8. **Moving.** Drag the preview by its header, and make it larger at its edges. The next preview has the new size.
9. **Images with the mouse.** Open a photo. The wheel zooms at the pointer, dragging moves it and letting go lets it glide,
   a double click switches between all of it and 100 %. The buttons at the bottom appear when the mouse moves and leave when it
   rests; each one shows its key. On a touchpad, two fingers zoom by pinching.
10. **Your own PDFs.** Open the ones that are slow elsewhere. Scroll with the wheel, with held keys and by dragging the scroll
    bar; zoom with `ctrl` and the wheel; double click for the whole page. It should be at least as smooth as pdf.js, and no
    page should ever stay white. Close it and open it again: it is at the same place.
11. **Your own texts.** Open source code, a Markdown file, JSON and a CSV file of yours. The colors are those of your
    terminal. In JSON a click opens and closes a branch, and Ctrl and a click everything below it. In a CSV file the edges
    of the columns can be dragged in the header, and a cell that is cut off shows its whole text when it is clicked.
12. **Your own videos and music.** Sound is what the tests cannot hear: it starts with the picture, stops at once when the
    preview closes, and stays in step with the picture. The volume is remembered. Try a video from a phone, held upright, and one
    in HDR.
13. **A folder, an archive and a font of your own.** The numbers of a large folder (your home, for example) should count up without
    anything stuttering, and match `du -s --apparent-size` and `du -s` roughly.
14. **Models of your own:** an STL file, a project of OrcaSlicer (`.3mf`) and, if you have one, a `.glb`. Drag, `shift` and drag, wheel,
    `w`, `f`. The size on the left should be the one that the slicer shows.
15. **G-code of your own**, best of all of something that you have printed. It prints itself when it opens. Drag the handles on the
    right, press `s` and turn it while it prints, try `c` and `t`, and click a type in the list. Compare the time with the slicer.
