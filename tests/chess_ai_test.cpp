#include "chess_ai.h"

#include <optional>
#include <random>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace chess {
namespace {

constexpr Difficulty kAllDifficulties[] = {
    Difficulty::kEasy, Difficulty::kNormal, Difficulty::kHard};

Game FromFen(const std::string& fen) {
    Game game;
    EXPECT_TRUE(game.LoadFen(fen)) << fen;
    return game;
}

TEST(ChessAiTest, StartingPositionIsEvenlyEvaluated) {
    EXPECT_EQ(Evaluate(Game()), 0);
}

TEST(ChessAiTest, ExtraMaterialFavorsItsOwner) {
    EXPECT_GT(Evaluate(FromFen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1")), 800);
    EXPECT_LT(Evaluate(FromFen("3qk3/8/8/8/8/8/8/4K3 w - - 0 1")), -800);
}

TEST(ChessAiTest, EveryDifficultyReturnsALegalMove) {
    std::mt19937 generator(7);  // Fixed seed keeps the test repeatable.
    for (const Difficulty difficulty : kAllDifficulties) {
        SCOPED_TRACE(static_cast<int>(difficulty));
        Game game;
        for (int turn = 0; turn < 6; ++turn) {
            const std::optional<Move> move = ChooseMove(game, difficulty, &generator);
            ASSERT_TRUE(move.has_value());
            ASSERT_TRUE(game.PlayMove(*move).has_value());
        }
    }
}

TEST(ChessAiTest, ReturnsNothingWhenThereIsNoLegalMove) {
    std::mt19937 generator(1);
    const Game stalemate = FromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");

    for (const Difficulty difficulty : kAllDifficulties) {
        EXPECT_FALSE(ChooseMove(stalemate, difficulty, &generator).has_value());
    }
}

TEST(ChessAiTest, NormalAndHardFindMateInOne) {
    std::mt19937 generator(3);
    const Game game = FromFen("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");  // Ra8#.

    for (const Difficulty difficulty :
         {Difficulty::kNormal, Difficulty::kHard}) {
        const std::optional<Move> move = ChooseMove(game, difficulty, &generator);
        ASSERT_TRUE(move.has_value());
        EXPECT_TRUE(move->from == (Square{7, 0}));
        EXPECT_TRUE(move->to == (Square{0, 0}));
    }
}

TEST(ChessAiTest, NormalAndHardTakeAnUndefendedQueen) {
    std::mt19937 generator(5);
    const Game game = FromFen("4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1");

    for (const Difficulty difficulty :
         {Difficulty::kNormal, Difficulty::kHard}) {
        const std::optional<Move> move = ChooseMove(game, difficulty, &generator);
        ASSERT_TRUE(move.has_value());
        EXPECT_TRUE(move->from == (Square{7, 3}));
        EXPECT_TRUE(move->to == (Square{3, 3}));
    }
}

TEST(ChessAiTest, HardDoesNotHangItsQueen) {
    // The queen on d1 can take the pawn on d5, but the rook on d8 would then
    // take the queen. A three-half-move search sees that.
    std::mt19937 generator(9);
    const Game game = FromFen("3r2k1/8/8/3p4/8/8/8/3Q2K1 w - - 0 1");

    const std::optional<Move> move =
        ChooseMove(game, Difficulty::kHard, &generator);

    ASSERT_TRUE(move.has_value());
    EXPECT_FALSE(move->to == (Square{3, 3}));
}

}  // namespace
}  // namespace chess