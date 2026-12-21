#ifndef OW_REBASEY_H
#define OW_REBASEY_H

// When the open-world window moves up or down (ticket 103). Pure: no game headers, unit-tested in tests/ow_rebasey_test.c.
enum {
	kOwRebaseRows = 8,    // Most rows one re-base moves the window.
	kOwRebaseDown = 18,   // A player on this table row or lower asks for the window to move down.
	kOwRebaseUp = 9,      // A player above this table row asks for it to move up (when nobody asks for down).
	kOwRebaseKeep = 25    // No player is shifted past the table's row 1 .. kOwRebaseKeep.
};

// Rows to move the window for a window whose table row 0 is world row y0, given the table rows of the highest (min_row)
// and lowest (max_row) player. +n: the window moves down n rows (positions move up by n rows); -n: up; 0: none. Down has
// priority. A shift never takes a player out of rows 1..kOwRebaseKeep and an up shift never makes a player ask for down,
// so there is no ping-pong (a down shift that would make the top player ask for up is cut to what settles both); players spread over more rows than fit never get a shift that would lose one.
int OwRebaseRows(int y0, int min_row, int max_row);

#endif
