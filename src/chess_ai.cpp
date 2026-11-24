#include "chess_ai.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <random>
#include <vector>

namespace chess {
namespace {

// Half moves searched at each level. Raise kHardDepth to 4 for a stronger
// opponent in release builds; debug builds are much slower.
constexpr int kNormalDepth = 2;
constexpr int kHardDepth = 3;

// A mate found sooner scores higher than one found later.
constexpr int kMateScore = 100000;
constexpr int kInfinity = 1000000;

// Centipawns.
constexpr int kPawnValue = 100;
constexpr int kKnightValue = 320;
constexpr int kBishopValue = 330;
constexpr int kRookValue = 500;
constexpr int kQueenValue = 900;

// Weights, in centipawns, of the positional terms.
constexpr int kPawnAdvanceBonus = 5;
constexpr int kPawnCentralityBonus = 2;
constexpr int kKnightCentralityBonus = 8;
constexpr int kBishopCentralityBonus = 4;
constexpr int kQueenCentralityBonus = 2;

int PieceValue(PieceType type) {
    switch (type) {
    case PieceType::kPawn:
        return kPawnValue;
    case PieceType::kKnight:
        return kKnightValue;
    case PieceType::kBishop:
        return kBishopValue;
    case PieceType::kRook:
        return kRookValue;
    case PieceType::kQueen:
        return kQueenValue;
    case PieceType::kKing:
    case PieceType::kNone:
        return 0;
    }
    return 0;
}

// How close a square is to the middle of the board: 0 on the edge, 3 on the
// four central squares.
int Centrality(int row, int col) {
    const int last = Game::kBoardSize - 1;
    const int row_distance = std::abs(2 * row - last);
    const int col_distance = std::abs(2 * col - last);
    return (last - std::max(row_distance, col_distance)) / 2;
}

int PositionalBonus(const Piece& piece, int row, int col) {
    const int centrality = Centrality(row, col);
    switch (piece.type) {
    case PieceType::kPawn: {
        const int advance =
            piece.color == Color::kWhite ? Game::kBoardSize - 1 - row : row;
        return kPawnAdvanceBonus * advance + kPawnCentralityBonus * centrality;
    }
    case PieceType::kKnight:
        return kKnightCentralityBonus * centrality;
    case PieceType::kBishop:
        return kBishopCentralityBonus * centrality;
    case PieceType::kQueen:
        return kQueenCentralityBonus * centrality;
    case PieceType::kRook:
    case PieceType::kKing:
    case PieceType::kNone:
        return 0;
    }
    return 0;
}

// Higher scores are searched first. Captures of valuable pieces by cheap
// pieces come first, which lets alpha-beta pruning cut off sooner.
int MoveOrderingScore(const Game& game, const Move& move) {
    int score = 0;
    const Piece victim = game.PieceAt(move.to.row, move.to.col);
    if (victim.type != PieceType::kNone) {
        const Piece mover = game.PieceAt(move.from.row, move.from.col);
        score = 10 * PieceValue(victim.type) - PieceValue(mover.type);
    }
    if (move.promotion == PieceType::kQueen) {
        score += kQueenValue;
    }
    return score;
}

void OrderMoves(const Game& game, std::vector<Move>* moves) {
    std::stable_sort(moves->begin(), moves->end(),
                     [&game](const Move& a, const Move& b) {
                         return MoveOrderingScore(game, a) >
                                MoveOrderingScore(game, b);
                     });
}

// Negamax search with alpha-beta pruning. Returns the score for the side to
// move in `game`. `ply` is the distance from the root, used to prefer
// quicker mates.
int Search(const Game& game, int depth, int alpha, int beta, int ply) {
    if (depth == 0) {
        const int sign = game.side_to_move() == Color::kWhite ? 1 : -1;
        return sign * Evaluate(game);
    }

    std::vector<Move> moves = game.LegalMoves();
    if (moves.empty()) {
        return game.IsInCheck(game.side_to_move()) ? -kMateScore + ply : 0;
    }
    OrderMoves(game, &moves);

    int best = -kInfinity;
    for (const Move& move : moves) {
        Game next = game;
        next.ApplyMove(move);
        const int score = -Search(next, depth - 1, -beta, -alpha, ply + 1);
        best = std::max(best, score);
        alpha = std::max(alpha, score);
        if (alpha >= beta) {
            break;
        }
    }
    return best;
}

}  // namespace

int Evaluate(const Game& game) {
    int score = 0;
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            const Piece piece = game.PieceAt(row, col);
            if (piece.type == PieceType::kNone) {
                continue;
            }
            const int value =
                PieceValue(piece.type) + PositionalBonus(piece, row, col);
            score += piece.color == Color::kWhite ? value : -value;
        }
    }
    return score;
}

std::optional<Move> ChooseMove(const Game& game, Difficulty difficulty,
                               std::mt19937* generator) {
    std::vector<Move> moves = game.LegalMoves();
    if (moves.empty()) {
        return std::nullopt;
    }

    // Shuffling first means equally scored moves are picked at random, since
    // the stable sort and the strict comparison below keep the first best.
    std::shuffle(moves.begin(), moves.end(), *generator);
    if (difficulty == Difficulty::kEasy) {
        return moves.front();
    }
    OrderMoves(game, &moves);

    const int depth =
        difficulty == Difficulty::kNormal ? kNormalDepth : kHardDepth;
    Move best_move = moves.front();
    int best_score = -kInfinity;
    for (const Move& move : moves) {
        Game next = game;
        next.ApplyMove(move);
        const int score = -Search(next, depth - 1, -kInfinity, -best_score, 1);
        if (score > best_score) {
            best_score = score;
            best_move = move;
        }
    }
    return best_move;
}

}  // namespace chess