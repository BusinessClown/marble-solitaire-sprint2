#include "checkers_ai.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <random>
#include <vector>

#include "checkers_game.h"

namespace checkers {
namespace {

// How many turns (plies) ahead each searching difficulty looks.
constexpr int kNormalDepth = 2;
constexpr int kHardDepth = 6;

// Evaluation weights. A man is worth more the closer it is to being crowned.
constexpr int kManValue = 100;
constexpr int kKingValue = 175;
constexpr int kAdvanceBonus = 4;

// Score of a won game; quicker wins score higher. Larger than any material
// score the evaluation can produce.
constexpr int kWinScore = 10000;

// Larger than any score Search() can return.
constexpr int kInfinity = 1000000;

// How many rows a man has travelled toward the row where it is crowned.
int Advance(Piece piece, int row) {
    return Game::OwnerOf(piece) == Player::kBlack
               ? Game::kBoardSize - 1 - row
               : row;
}

int PieceValue(Piece piece, int row) {
    if (Game::IsKing(piece)) {
        return kKingValue;
    }
    return kManValue + kAdvanceBonus * Advance(piece, row);
}

// Material balance from `cpu`'s point of view: positive if it is ahead.
int Evaluate(const Game& game, Player cpu) {
    int score = 0;
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            const Piece piece = game.PieceAt(row, col);
            if (piece == Piece::kEmpty) {
                continue;
            }
            const int value = PieceValue(piece, row);
            score += Game::OwnerOf(piece) == cpu ? value : -value;
        }
    }
    return score;
}

// Score of a finished game. `depth` is the number of plies still unsearched.
int FinishedScore(const Game& game, Player cpu, int depth) {
    if (game.state() == GameState::kDraw) {
        return 0;
    }
    const GameState cpu_wins =
        cpu == Player::kBlack ? GameState::kBlackWins : GameState::kRedWins;
    return game.state() == cpu_wins ? kWinScore + depth : -kWinScore - depth;
}

// Alpha-beta search to `depth` plies, scoring from `cpu`'s point of view.
int Search(const Game& game, Player cpu, int depth, int alpha, int beta) {
    if (game.is_over()) {
        return FinishedScore(game, cpu, depth);
    }
    if (depth == 0) {
        return Evaluate(game, cpu);
    }

    const bool is_cpu_turn = game.current_player() == cpu;
    int best = is_cpu_turn ? -kInfinity : kInfinity;
    for (const Move& move : game.LegalMoves()) {
        Game next = game;
        next.PlayMove(move);
        const int score = Search(next, cpu, depth - 1, alpha, beta);
        if (is_cpu_turn) {
            best = std::max(best, score);
            alpha = std::max(alpha, best);
        } else {
            best = std::min(best, score);
            beta = std::min(beta, best);
        }
        if (alpha >= beta) {
            break;
        }
    }
    return best;
}

Move PickRandom(const std::vector<const Move*>& moves,
                std::mt19937* generator) {
    std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
    return *moves[pick(*generator)];
}

// Searches every move to `depth` plies and picks one of the best at random.
Move ChooseSearchedMove(const Game& game, const std::vector<Move>& moves,
                        int depth, std::mt19937* generator) {
    const Player cpu = game.current_player();
    std::vector<const Move*> best_moves;
    int best_score = -kInfinity;
    for (const Move& move : moves) {
        Game next = game;
        next.PlayMove(move);
        // Once a best score is known, only moves that match or beat it matter, so
        // the window can start just below it. A move that ties still gets its
        // exact score.
        const int alpha = best_moves.empty() ? -kInfinity : best_score - 1;
        const int score = Search(next, cpu, depth - 1, alpha, kInfinity);
        if (score > best_score) {
            best_score = score;
            best_moves.clear();
        }
        if (score == best_score) {
            best_moves.push_back(&move);
        }
    }
    return PickRandom(best_moves, generator);
}

}  // namespace

std::optional<Move> ChooseMove(const Game& game, Difficulty difficulty,
                               std::mt19937* generator) {
    if (game.is_over()) {
        return std::nullopt;
    }
    const std::vector<Move> moves = game.LegalMoves();
    if (moves.empty()) {
        return std::nullopt;
    }
    if (moves.size() == 1) {
        return moves.front();  // Forced, so there is nothing to search.
    }

    switch (difficulty) {
    case Difficulty::kEasy: {
        std::vector<const Move*> all_moves;
        for (const Move& move : moves) {
            all_moves.push_back(&move);
        }
        return PickRandom(all_moves, generator);
    }
    case Difficulty::kNormal:
        return ChooseSearchedMove(game, moves, kNormalDepth, generator);
    case Difficulty::kHard:
        return ChooseSearchedMove(game, moves, kHardDepth, generator);
    }
    return moves.front();
}

}  // namespace checkers