#pragma once
#include <stddef.h>

// Ticket 305: finishing a name at the command prompt. How many of the names start with `typed`; out gets the longest
// start that all of those share, cut to its size. Names may be NULL. Without a candidate out is empty.
int OwComplete(const char *typed, const char *const *names, int count, char *out, size_t size);
