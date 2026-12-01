#ifndef MARBLE_SOLITAIRE_SRC_MARBLE_RANDOMIZER_H_
#define MARBLE_SOLITAIRE_SRC_MARBLE_RANDOMIZER_H_

#include <optional>
#include <string>
#include <vector>

#include "marble_game.h"

namespace marble {

// What one randomization did, in enough detail to repeat it exactly.
struct RandomizeResult {
    // The seed the shuffle started from.
    unsigned int seed = 0;

    // The board after the shuffle, in the format of Game::LayoutRows(). A
    // replay applies this layout rather than re-running the shuffle, so a
    // recording stays exact even if the shuffle code changes later.
    std::vector<std::string> layout;
};

// Shuffles which of the board's spots hold marbles and which are empty. The
// number of marbles, the number of empty holes, the board's shape and
// game->captured_count() are unchanged, and so is game->start_hole().
//
// The shuffle is a Fisher-Yates shuffle driven by std::mt19937 seeded with
// `seed`. It is repeated, continuing the same generator, until the result
// differs from the current board and still has a legal jump, up to a fixed
// number of attempts. Returns std::nullopt and leaves `game` unchanged if no
// attempt succeeds (for example when only one marble is left). `game` must
// not be null.
std::optional<RandomizeResult> Randomize(Game* game, unsigned int seed);

}  // namespace marble

#endif  // MARBLE_SOLITAIRE_SRC_MARBLE_RANDOMIZER_H_