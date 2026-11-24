#ifndef MARBLE_SOLITAIRE_SRC_CHESS_AI_H_
#define MARBLE_SOLITAIRE_SRC_CHESS_AI_H_

#include <optional>
#include <random>

#include "chess_game.h"

namespace chess {

// How hard the computer player tries. The values must match the ids given to
// the tiles in kChessDifficultyOptions in main_window.cc.
enum class Difficulty {
    kEasy = 0,    // Plays a random legal move.
    kNormal = 1,  // Looks two half moves ahead.
    kHard = 2,    // Looks three half moves ahead.
};

// Scores the position in centipawns from White's point of view: material
// plus a small bonus for well-placed pieces and advanced pawns. Positive
// favors White. Ignores whose turn it is.
int Evaluate(const Game& game);

// Chooses a move for the side to move. Returns std::nullopt if there is no
// legal move. `generator` breaks ties between equally good moves and drives
// the random choice on kEasy; it must not be null.
//
// The search runs on the calling thread and takes longer at higher
// difficulties, so call it from the GUI thread only for modest depths.
std::optional<Move> ChooseMove(const Game& game, Difficulty difficulty,
                               std::mt19937* generator);

}  // namespace chess

#endif  // MARBLE_SOLITAIRE_SRC_CHESS_AI_H_