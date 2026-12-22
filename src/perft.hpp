#pragma once

#include "position.hpp"

namespace chess {

/// How many different ways the next `depth` moves can go. The right answers
/// are published for many positions, so one missing or extra move anywhere in
/// millions of positions shows up as a wrong number.
std::uint64_t perft(const Position& position, int depth);

}  // namespace chess
