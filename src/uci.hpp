#pragma once

#include <iosfwd>

#include "types.hpp"

namespace chess {

/// How long to think about a move, given what's left on the clock, what each
/// move earns, and how many moves the clock must last (0 if it's for the whole game).
int thinkingTime(int remaining, int increment, int movesToGo);

/// Speaks UCI, the text protocol that chess programs and websites use to talk
/// to each other, until it reads "quit" or the input ends.
void runUci(std::istream& in, std::ostream& out);

}  // namespace chess
