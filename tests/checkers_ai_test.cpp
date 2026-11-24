#include "checkers_ai.h"

#include <algorithm>
#include <array>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "checkers_game.h"

namespace checkers {
namespace {

constexpr Difficulty kAllDifficulties[] = {
    Difficulty::kEasy,
    Difficulty::kNormal,
    Difficulty::kHard,
};

using Rows = std::array<std::string, Game::kBoardSize>;

bool IsLegal(const Game& game, const Move& move) {
    const std::vector<Move> legal = game.LegalMoves();
    return std::any_of(legal.begin(), legal.end(), [&move](const Move& other) {
        return other.path == move.path;
    });
}

// Plays a full game with each side driven by the AI at the given difficulty
// and returns how it ended. Gives up after `max_plies` turns.
GameState PlayOut(Difficulty black_level, Difficulty red_level,
                  std::mt19937* generator, int max_plies) {
    Game game;
    for (int ply = 0; ply < max_plies && !game.is_over(); ++ply) {
        const Difficulty level =
            game.current_player() == Player::kBlack ? black_level : red_level;
        const std::optional<Move> move = ChooseMove(game, level, generator);
        if (!move.has_value() || !game.PlayMove(*move)) {
            ADD_FAILURE() << "AI produced no legal move";
            break;
        }
    }
    return game.state();
}

TEST(CheckersAiTest, EveryDifficultyReturnsALegalMove) {
    std::mt19937 generator(1);
    const Game game;
    for (Difficulty level : kAllDifficulties) {
        SCOPED_TRACE(static_cast<int>(level));

        const std::optional<Move> move = ChooseMove(game, level, &generator);

        ASSERT_TRUE(move.has_value());
        EXPECT_TRUE(IsLegal(game, *move));
    }
}

TEST(CheckersAiTest, ReturnsNothingOnceTheGameIsOver) {
    std::mt19937 generator(1);
    Game game;
    const Rows rows = {{
        "........",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        "........",
        "........",
    }};
    ASSERT_TRUE(game.SetUp(rows, Player::kBlack));
    Move capture;
    capture.path = {{4, 3}, {2, 5}};
    ASSERT_TRUE(game.PlayMove(capture));
    ASSERT_TRUE(game.is_over());

    for (Difficulty level : kAllDifficulties) {
        SCOPED_TRACE(static_cast<int>(level));
        EXPECT_FALSE(ChooseMove(game, level, &generator).has_value());
    }
}

TEST(CheckersAiTest, TakesTheOnlyLegalMove) {
    std::mt19937 generator(1);
    Game game;
    const Rows rows = {{
        ".r......",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        "........",
        "........",
    }};
    ASSERT_TRUE(game.SetUp(rows, Player::kBlack));

    for (Difficulty level : kAllDifficulties) {
        SCOPED_TRACE(static_cast<int>(level));

        const std::optional<Move> move = ChooseMove(game, level, &generator);

        ASSERT_TRUE(move.has_value());
        EXPECT_EQ(move->path.back(), (Position{2, 5}));
    }
}

TEST(CheckersAiTest, EasyPlaysAVarietyOfOpeningMoves) {
    std::mt19937 generator(7);
    const Game game;
    std::set<std::pair<int, int>> destinations;

    for (int i = 0; i < 300; ++i) {
        const std::optional<Move> move =
            ChooseMove(game, Difficulty::kEasy, &generator);
        ASSERT_TRUE(move.has_value());
        destinations.insert({move->path.back().row, move->path.back().col});
    }

    EXPECT_GT(destinations.size(), 2u);
}

TEST(CheckersAiTest, NormalAndHardDoNotHangTheirLastPiece) {
    // Stepping to (3, 2) lets the red man at (2, 3) jump the only black piece;
    // stepping to (3, 0) is safe.
    const Rows rows = {{
        "........",
        "........",
        "...r....",
        "........",
        ".b......",
        "........",
        "........",
        "........",
    }};
    std::mt19937 generator(3);
    for (Difficulty level : {Difficulty::kNormal, Difficulty::kHard}) {
        for (int attempt = 0; attempt < 5; ++attempt) {
            SCOPED_TRACE(static_cast<int>(level) * 10 + attempt);
            Game game;
            ASSERT_TRUE(game.SetUp(rows, Player::kBlack));

            const std::optional<Move> move = ChooseMove(game, level, &generator);

            ASSERT_TRUE(move.has_value());
            EXPECT_EQ(move->path.back(), (Position{3, 0}));
        }
    }
}

TEST(CheckersAiTest, NormalDoesNotLoseToEasy) {
    std::mt19937 generator(11);
    for (int i = 0; i < 3; ++i) {
        SCOPED_TRACE(i);
        EXPECT_NE(PlayOut(Difficulty::kNormal, Difficulty::kEasy, &generator, 400),
                  GameState::kRedWins);
        EXPECT_NE(PlayOut(Difficulty::kEasy, Difficulty::kNormal, &generator, 400),
                  GameState::kBlackWins);
    }
}

TEST(CheckersAiTest, HardDoesNotLoseToEasy) {
    std::mt19937 generator(13);
    EXPECT_NE(PlayOut(Difficulty::kHard, Difficulty::kEasy, &generator, 400),
              GameState::kRedWins);
    EXPECT_NE(PlayOut(Difficulty::kEasy, Difficulty::kHard, &generator, 400),
              GameState::kBlackWins);
}

}  // namespace
}  // namespace checkers