#ifndef MARBLE_SOLITAIRE_SRC_CHECKERS_AI_H_
#define MARBLE_SOLITAIRE_SRC_CHECKERS_AI_H_

#include <optional>
#include <random>

#include "checkers_game.h"

namespace checkers {

// How well the computer plays. The values must match the ids given to the
// tiles in kDifficultyOptions in main_window.cc.
enum class Difficulty {
    // Any legal move, chosen at random.
    kEasy = 0,
    // Looks a couple of turns ahead.
    kNormal = 1,
    // Looks several turns ahead.
    kHard = 2,
};

// Chooses a move for the player whose turn it is in `game`. Returns
// std::nullopt if the game is over. `generator` must not be null. Equally
// good moves are chosen at random so that games vary.
//
// kHard searches deeply enough to take noticeable time (a fraction of a
// second), so call this from a timer rather than from tight UI code.
std::optional<Move> ChooseMove(const Game& game, Difficulty difficulty,
                               std::mt19937* generator);

}  // namespace checkers

#endif  // MARBLE_SOLITAIRE_SRC_CHECKERS_AI_H_