#pragma once

#include <chrono>

#include "types.hpp"

namespace chess {

/// Plays a game against the person at the keyboard, until it ends or they quit.
void playInTerminal(Color human, std::chrono::milliseconds timePerMove);

}  // namespace chess
