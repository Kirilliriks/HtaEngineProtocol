// WindowFit.h
//
// Fits a window made from a layout to its texts, which are as long as the player's language makes
// them: a label or button whose caption does not fit grows wider, centred where it was, and its
// window with it.
//  - A caption on one line (the layout's wrap 0) needs its measured width and a margin on both
//    sides; a wrapping caption grows only when its lines do not fit its height, as wide as they
//    then need (and no wider than the screen).
//  - A child that grows takes along its siblings: one that spans it (a frame, a background, a
//    button's emboss, a separator, a column of buttons as wide) grows as much, one beside it in its
//    row (a button next to it) moves out by half the growth.
//  - A parent grows, centred, when its children do not fit it with their margin (at most
//    KeptMargin of it). A window covering the screen (a modal dialog's) grows only when its
//    contents reach the screen's edge.
//
//     WindowFit fit;                        // one per window it fits
//     status->SetText(text);
//     fit.Apply(window);                    // after every change of its texts
//
// Apply puts the window and its children back to their layout's rectangles first (taken at its
// first Apply), so a shorter text shrinks them again. Edit boxes and lists keep their size. Game
// thread.

#pragma once

#include "objects/EngineWindow.h"

#include <vector>

class WindowFit
{
public:
    void Apply(EngineWindow* window);

private:
    struct Original
    {
        EngineWindow* window;
        EngineWindow::Rectangle rectangle;
    };

    std::vector<Original> originals;  // the window, then its children at every depth, as made
};
