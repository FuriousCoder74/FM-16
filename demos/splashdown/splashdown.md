## Splashdown

This will become a demo for the FM-16 computer. We will create a disk image called Splashdown.f32 that contains a game based on the contents of this directory.

Splashdown.z5 is an Infocom Z-Machine format interactive text adventure. To execute it, we will need to port a Z-Machine interpreter to the FM-16 system. I recommend porting and adjusting (as necessary) the open source Frotz Z-Machine interpreter to run on this system.

splashdown.pdf is the manual for Splashdown, and we should find a way to convert this into some kind of viewable format on the FM-16 system. We do not need to generate a full PDF parser, but can instead extract the text and image assets and convert them to some kind of page-viewed format so that the content is viewable on the system.

The final output should be a single application that when loaded, has the title "Splashdown", the subtitle "an Interactive Text Adventure", and three options:

1) Play Splashdown - enters the Z-Machine Interpreter and runs the Splashdown game on the FM-16
2) Read Manual - displays the converted version of the Splashdown manual
3) Exit - exits back to FuryOS

Leaving the Z-Machine or the Manual view should return back to that menu.  All other Z-Machine functionality should remain intact (loading and saving games, state updates, etc.)

Make reasonable choices about behavior and conversion of the PDF, given the capabilities of the FM-16 system.