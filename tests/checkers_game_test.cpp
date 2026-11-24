#include "checkers_game.h"

#include <array>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace checkers {
namespace {

using Rows = std::array<std::string, Game::kBoardSize>;

Game MakeGame(const Rows& rows, Player to_move = Player::kBlack) {
    Game game;
    EXPECT_TRUE(game.SetUp(rows, to_move));
    return game;
}

int CountPiece(const Game& game, Piece kind) {
    int count = 0;
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            if (game.PieceAt(row, col) == kind) {
                ++count;
            }
        }
    }
    return count;
}

// A simple step or a jump described by the squares the piece visits.
Move MakeMove(const std::vector<Position>& path) {
    Move move;
    move.path = path;
    return move;
}

bool HasCaptures(const std::vector<Move>& moves) {
    for (const Move& move : moves) {
        if (!move.captured.empty()) {
            return true;
        }
    }
    return false;
}

TEST(CheckersGameTest, NewGameHasTwelvePiecesEachOnDarkSquares) {
    const Game game;

    EXPECT_EQ(game.CountPieces(Player::kBlack), 12);
    EXPECT_EQ(game.CountPieces(Player::kRed), 12);
    EXPECT_EQ(CountPiece(game, Piece::kBlackMan), 12);
    EXPECT_EQ(CountPiece(game, Piece::kRedMan), 12);
    EXPECT_EQ(game.current_player(), Player::kBlack);
    EXPECT_EQ(game.state(), GameState::kInProgress);
    EXPECT_EQ(game.StatusText(), "Black's turn");
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            if (game.PieceAt(row, col) != Piece::kEmpty) {
                EXPECT_TRUE(Game::IsDarkSquare(row, col));
            }
        }
    }
}

TEST(CheckersGameTest, BlackStartsAtTheBottomAndRedAtTheTop) {
    const Game game;

    EXPECT_EQ(game.PieceAt(7, 0), Piece::kBlackMan);
    EXPECT_EQ(game.PieceAt(5, 6), Piece::kBlackMan);
    EXPECT_EQ(game.PieceAt(0, 1), Piece::kRedMan);
    EXPECT_EQ(game.PieceAt(2, 7), Piece::kRedMan);
    EXPECT_EQ(game.PieceAt(3, 2), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(4, 5), Piece::kEmpty);
}

TEST(CheckersGameTest, OpeningPositionHasSevenLegalMoves) {
    const Game game;

    const std::vector<Move> moves = game.LegalMoves();

    EXPECT_EQ(moves.size(), 7u);
    for (const Move& move : moves) {
        EXPECT_EQ(move.path.size(), 2u);
        EXPECT_TRUE(move.captured.empty());
    }
}

TEST(CheckersGameTest, PieceAtOffBoardIsEmpty) {
    const Game game;

    EXPECT_EQ(game.PieceAt(-1, 0), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(0, Game::kBoardSize), Piece::kEmpty);
}

TEST(CheckersGameTest, PlayMoveMovesThePieceAndPassesTheTurn) {
    Game game;

    ASSERT_TRUE(game.PlayMove(MakeMove({{5, 2}, {4, 3}})));

    EXPECT_EQ(game.PieceAt(5, 2), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(4, 3), Piece::kBlackMan);
    EXPECT_EQ(game.current_player(), Player::kRed);
    EXPECT_EQ(game.StatusText(), "Red's turn");
}

TEST(CheckersGameTest, PlayMoveRejectsIllegalMoves) {
    Game game;

    // Backward, sideways, onto an occupied square, an empty square, the wrong
    // side's piece, and a path that is too short.
    EXPECT_FALSE(game.PlayMove(MakeMove({{5, 2}, {6, 1}})));
    EXPECT_FALSE(game.PlayMove(MakeMove({{5, 2}, {5, 4}})));
    EXPECT_FALSE(game.PlayMove(MakeMove({{6, 1}, {5, 2}})));
    EXPECT_FALSE(game.PlayMove(MakeMove({{4, 3}, {3, 2}})));
    EXPECT_FALSE(game.PlayMove(MakeMove({{2, 1}, {3, 2}})));
    EXPECT_FALSE(game.PlayMove(MakeMove({{5, 2}})));

    EXPECT_EQ(game.PieceAt(5, 2), Piece::kBlackMan);
    EXPECT_EQ(game.current_player(), Player::kBlack);
}

TEST(CheckersGameTest, ResetRestoresTheStartingPosition) {
    Game game;
    ASSERT_TRUE(game.PlayMove(MakeMove({{5, 2}, {4, 3}})));

    game.Reset();

    EXPECT_EQ(game.PieceAt(5, 2), Piece::kBlackMan);
    EXPECT_EQ(game.current_player(), Player::kBlack);
    EXPECT_EQ(game.LegalMoves().size(), 7u);
}

TEST(CheckersGameTest, MenMoveOnlyForward) {
    const Game black = MakeGame({{
        "........",
        ".r......",
        "........",
        "........",
        "...b....",
        "........",
        "........",
        "........",
    }});
    const std::vector<Move> moves = black.MovesFrom(4, 3);

    ASSERT_EQ(moves.size(), 2u);
    for (const Move& move : moves) {
        EXPECT_EQ(move.path.back().row, 3);
    }
}

TEST(CheckersGameTest, RedMenMoveDownTheBoard) {
    const Game game = MakeGame(
        {{
            "........",
            "........",
            "...r....",
            "........",
            "........",
            "........",
            "......b.",
            "........",
        }},
        Player::kRed);

    const std::vector<Move> moves = game.MovesFrom(2, 3);

    ASSERT_EQ(moves.size(), 2u);
    for (const Move& move : moves) {
        EXPECT_EQ(move.path.back().row, 3);
    }
}

TEST(CheckersGameTest, KingsMoveInEveryDiagonalDirection) {
    const Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "........",
        "...B....",
        "........",
        "........",
        "........",
    }});

    EXPECT_EQ(game.MovesFrom(4, 3).size(), 4u);
}

TEST(CheckersGameTest, CapturingIsMandatory) {
    // Black can step with (6, 7) but must jump with (4, 3).
    const Game game = MakeGame({{
        "........",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        ".......b",
        "........",
    }});

    const std::vector<Move> moves = game.LegalMoves();

    ASSERT_EQ(moves.size(), 1u);
    EXPECT_EQ(moves[0].path.front(), (Position{4, 3}));
    EXPECT_EQ(moves[0].path.back(), (Position{2, 5}));
    ASSERT_EQ(moves[0].captured.size(), 1u);
    EXPECT_EQ(moves[0].captured[0], (Position{3, 4}));
}

TEST(CheckersGameTest, StepsAreRejectedWhileACaptureIsAvailable) {
    Game game = MakeGame({{
        "........",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        ".......b",
        "........",
    }});

    EXPECT_FALSE(game.PlayMove(MakeMove({{6, 7}, {5, 6}})));
    EXPECT_TRUE(game.PlayMove(MakeMove({{4, 3}, {2, 5}})));
}

TEST(CheckersGameTest, JumpRemovesTheCapturedPiece) {
    Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        "........",
        "........",
    }});

    ASSERT_TRUE(game.PlayMove(MakeMove({{4, 3}, {2, 5}})));

    EXPECT_EQ(game.PieceAt(4, 3), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(3, 4), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(2, 5), Piece::kBlackMan);
    EXPECT_EQ(game.CountPieces(Player::kRed), 1);
}

TEST(CheckersGameTest, MultiJumpMustBeCompletedAsOneMove) {
    const Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "....r...",
        "........",
        "..r.....",
        ".b......",
        "........",
    }});

    const std::vector<Move> moves = game.LegalMoves();

    ASSERT_EQ(moves.size(), 1u);
    const std::vector<Position> expected_path = {{6, 1}, {4, 3}, {2, 5}};
    const std::vector<Position> expected_captured = {{5, 2}, {3, 4}};
    EXPECT_EQ(moves[0].path, expected_path);
    EXPECT_EQ(moves[0].captured, expected_captured);
}

TEST(CheckersGameTest, MultiJumpCapturesEveryJumpedPiece) {
    Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "....r...",
        "........",
        "..r.....",
        ".b......",
        "........",
    }});

    ASSERT_TRUE(game.PlayMove(MakeMove({{6, 1}, {4, 3}, {2, 5}})));

    EXPECT_EQ(game.PieceAt(2, 5), Piece::kBlackMan);
    EXPECT_EQ(game.PieceAt(5, 2), Piece::kEmpty);
    EXPECT_EQ(game.PieceAt(3, 4), Piece::kEmpty);
    EXPECT_EQ(game.CountPieces(Player::kRed), 1);
}

TEST(CheckersGameTest, ASingleJumpIsRejectedWhenTheJumpCanContinue) {
    Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "....r...",
        "........",
        "..r.....",
        ".b......",
        "........",
    }});

    EXPECT_FALSE(game.PlayMove(MakeMove({{6, 1}, {4, 3}})));
}

TEST(CheckersGameTest, ManReachingTheLastRowIsCrowned) {
    Game game = MakeGame({{
        "........",
        "..b.....",
        "........",
        "........",
        "........",
        "........",
        "........",
        "r.......",
    }});

    ASSERT_TRUE(game.PlayMove(MakeMove({{1, 2}, {0, 1}})));

    EXPECT_EQ(game.PieceAt(0, 1), Piece::kBlackKing);
}

TEST(CheckersGameTest, RedManIsCrownedOnTheBottomRow) {
    Game game = MakeGame(
        {{
            "b.......",
            "........",
            "........",
            "........",
            "........",
            "........",
            ".r......",
            "........",
        }},
        Player::kRed);

    ASSERT_TRUE(game.PlayMove(MakeMove({{6, 1}, {7, 2}})));

    EXPECT_EQ(game.PieceAt(7, 2), Piece::kRedKing);
}

TEST(CheckersGameTest, CrowningEndsAJumpEvenIfAKingCouldJumpOn) {
    // Landing on (0, 3) crowns the man; a king there could jump back over
    // (1, 2), but the turn ends instead.
    const Game game = MakeGame({{
        "........",
        "..r.r...",
        ".....b..",
        "........",
        "........",
        "........",
        "........",
        "........",
    }});

    const std::vector<Move> moves = game.LegalMoves();

    ASSERT_EQ(moves.size(), 1u);
    EXPECT_EQ(moves[0].path.size(), 2u);
    EXPECT_EQ(moves[0].path.back(), (Position{0, 3}));
}

TEST(CheckersGameTest, MenCannotCaptureBackward) {
    const Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "........",
        "...b....",
        "....r...",
        "........",
        "........",
    }});

    const std::vector<Move> moves = game.LegalMoves();

    EXPECT_FALSE(HasCaptures(moves));
    EXPECT_EQ(moves.size(), 2u);
}

TEST(CheckersGameTest, KingsCanCaptureBackward) {
    const Game game = MakeGame({{
        ".r......",
        "........",
        "........",
        "........",
        "...B....",
        "....r...",
        "........",
        "........",
    }});

    const std::vector<Move> moves = game.LegalMoves();

    ASSERT_EQ(moves.size(), 1u);
    EXPECT_EQ(moves[0].path.back(), (Position{6, 5}));
}

TEST(CheckersGameTest, CapturingTheLastPieceWinsTheGame) {
    Game game = MakeGame({{
        "........",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        "........",
        "........",
    }});

    ASSERT_TRUE(game.PlayMove(MakeMove({{4, 3}, {2, 5}})));

    EXPECT_EQ(game.state(), GameState::kBlackWins);
    EXPECT_TRUE(game.is_over());
    EXPECT_EQ(game.StatusText(), "Black wins!");
    EXPECT_TRUE(game.LegalMoves().empty());
}

TEST(CheckersGameTest, PlayerWithNoLegalMoveLoses) {
    // The red man at (6, 1) is blocked by black men that it cannot jump.
    const Game game = MakeGame(
        {{
            "........",
            "........",
            "........",
            "........",
            "........",
            "........",
            ".r......",
            "b.b.....",
        }},
        Player::kRed);

    EXPECT_EQ(game.state(), GameState::kBlackWins);
    EXPECT_EQ(game.StatusText(), "Black wins!");
}

TEST(CheckersGameTest, MovesAreRejectedOnceTheGameIsOver) {
    Game game = MakeGame({{
        "........",
        "........",
        "........",
        "....r...",
        "...b....",
        "........",
        "........",
        "........",
    }});
    ASSERT_TRUE(game.PlayMove(MakeMove({{4, 3}, {2, 5}})));
    ASSERT_TRUE(game.is_over());

    EXPECT_FALSE(game.PlayMove(MakeMove({{2, 5}, {1, 4}})));
}

TEST(CheckersGameTest, GameWithoutProgressIsDrawn) {
    // Two kings far apart shuffle back and forth; nothing is ever captured.
    Game game = MakeGame({{
        ".......R",
        "........",
        "........",
        "........",
        "........",
        "........",
        "........",
        "B.......",
    }});
    const Move black_out = MakeMove({{7, 0}, {6, 1}});
    const Move black_back = MakeMove({{6, 1}, {7, 0}});
    const Move red_out = MakeMove({{0, 7}, {1, 6}});
    const Move red_back = MakeMove({{1, 6}, {0, 7}});

    for (int cycle = 0; cycle < Game::kDrawPlyLimit / 4; ++cycle) {
        EXPECT_EQ(game.state(), GameState::kInProgress);
        ASSERT_TRUE(game.PlayMove(black_out));
        ASSERT_TRUE(game.PlayMove(red_out));
        ASSERT_TRUE(game.PlayMove(black_back));
        ASSERT_TRUE(game.PlayMove(red_back));
    }

    EXPECT_EQ(game.state(), GameState::kDraw);
    EXPECT_EQ(game.StatusText(), "It's a draw!");
}

TEST(CheckersGameTest, SetUpRejectsMalformedPositions) {
    Game game;

    Rows short_row = {{"........", "........", "........", "........",
                       "........", "........", "........", "......."}};
    EXPECT_FALSE(game.SetUp(short_row, Player::kBlack));

    Rows bad_character = {{"........", "........", "........", "........",
                           "........", "........", "........", "...x...."}};
    EXPECT_FALSE(game.SetUp(bad_character, Player::kBlack));

    // (0, 0) is a light square.
    Rows light_square = {{"b.......", "........", "........", "........",
                          "........", "........", "........", "........"}};
    EXPECT_FALSE(game.SetUp(light_square, Player::kBlack));

    // A failed set-up leaves the game as it was.
    EXPECT_EQ(game.CountPieces(Player::kBlack), 12);
}

TEST(CheckersGameTest, RandomPlayoutsAlwaysFinishWithConsistentPieces) {
    std::mt19937 generator(2026);  // Fixed seed keeps the test repeatable.
    for (int playout = 0; playout < 20; ++playout) {
        SCOPED_TRACE(playout);
        Game game;
        int plies = 0;
        while (!game.is_over() && plies < 2000) {
            const std::vector<Move> moves = game.LegalMoves();
            ASSERT_FALSE(moves.empty());
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            ASSERT_TRUE(game.PlayMove(moves[pick(generator)]));
            ++plies;

            EXPECT_LE(game.CountPieces(Player::kBlack), 12);
            EXPECT_LE(game.CountPieces(Player::kRed), 12);
        }

        EXPECT_TRUE(game.is_over());
        EXPECT_TRUE(game.LegalMoves().empty());
    }
}

}  // namespace
}  // namespace checkers