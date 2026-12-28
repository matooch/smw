#ifndef OW_REBASE_H
#define OW_REBASE_H

// When the open-world window moves (ticket 021). Pure: no game headers, unit-tested in tests/ow_rebase_test.c.
enum { kOwRebaseCols = 128, kOwRebaseNear = 384 };  // Shift size (8 screens) and the column that triggers a shift right.

// Next re-base for a window starting at world column x0, given the window columns of the leftmost and rightmost
// player. +1: the window moves right by kOwRebaseCols; -1: left; 0: none. A shift right needs the leftmost player
// past kOwRebaseNear and the rightmost still inside the window; left is the mirror. Players spread too far apart
// to fit one window never shift.
int OwRebaseDir(int x0, int min_col, int max_col);

#endif
