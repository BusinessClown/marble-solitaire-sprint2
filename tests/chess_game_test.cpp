#include "chess_game.h"

#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace chess {
namespace {

Game FromFen(const std::string& fen) {
    Game game;
    EXPECT_TRUE(game.LoadFen(fen)) << fen;
    return game;
}

int CountPieces(const Game& game) {
    int count = 0;
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            if (game.PieceAt(row, col).type != PieceType::kNone) {
                ++count;
            }
        }
    }
    return count;
}

bool HasMove(const std::vector<Move>& moves, const Move& wanted) {
    for (const Move& move : moves) {
        if (move == wanted) {
            return true;
        }
    }
    return false;
}

TEST(ChessGameTest, NewGameHasThirtyTwoPiecesAndTwentyMoves) {
    const Game game;

    EXPECT_EQ(CountPieces(game), 32);
    EXPECT_EQ(game.side_to_move(), Color::kWhite);
    EXPECT_EQ(game.LegalMoves().size(), 20u);
    EXPECT_EQ(game.Status(), GameStatus::kInProgress);
    EXPECT_EQ(game.StatusText(), "White's turn");
    EXPECT_EQ(game.PieceAt(7, 4).type, PieceType::kKing);
    EXPECT_EQ(game.PieceAt(0, 3).type, PieceType::kQueen);
    EXPECT_EQ(game.PieceAt(0, 3).color, Color::kBlack);
}

TEST(ChessGameTest, PieceAtOffBoardIsEmpty) {
    const Game game;

    EXPECT_EQ(game.PieceAt(-1, 0).type, PieceType::kNone);
    EXPECT_EQ(game.PieceAt(0, Game::kBoardSize).type, PieceType::kNone);
}

TEST(ChessGameTest, StartingPawnsAndKnightsHaveTheExpectedMoves) {
    const Game game;

    EXPECT_EQ(game.LegalMovesFrom(6, 4).size(), 2u);  // e2: e3 and e4.
    EXPECT_EQ(game.LegalMovesFrom(7, 1).size(), 2u);  // b1: a3 and c3.
    EXPECT_TRUE(game.LegalMovesFrom(7, 0).empty());   // Boxed-in rook.
    EXPECT_TRUE(game.LegalMovesFrom(1, 4).empty());   // Not White's piece.
}

TEST(ChessGameTest, PlayMoveMovesThePieceAndSwitchesSide) {
    Game game;

    const std::optional<MoveResult> result =
        game.PlayMove(Move{{6, 4}, {4, 4}});

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->moved.type, PieceType::kPawn);
    EXPECT_EQ(result->captured.type, PieceType::kNone);
    EXPECT_EQ(game.PieceAt(6, 4).type, PieceType::kNone);
    EXPECT_EQ(game.PieceAt(4, 4).type, PieceType::kPawn);
    EXPECT_EQ(game.side_to_move(), Color::kBlack);
}

TEST(ChessGameTest, PlayMoveRejectsIllegalMoves) {
    Game game;

    EXPECT_FALSE(game.PlayMove(Move{{6, 4}, {3, 4}}).has_value());  // 3 squares.
    EXPECT_FALSE(game.PlayMove(Move{{7, 0}, {5, 0}}).has_value());  // Jumps.
    EXPECT_FALSE(game.PlayMove(Move{{1, 4}, {3, 4}}).has_value());  // Wrong side.
    EXPECT_FALSE(game.PlayMove(Move{{4, 4}, {3, 4}}).has_value());  // Empty.
    EXPECT_EQ(game.side_to_move(), Color::kWhite);
    EXPECT_EQ(CountPieces(game), 32);
}

TEST(ChessGameTest, CapturesAreRecordedInOrder) {
    Game game;
    ASSERT_TRUE(game.PlayMove(Move{{6, 4}, {4, 4}}).has_value());  // e4
    ASSERT_TRUE(game.PlayMove(Move{{1, 3}, {3, 3}}).has_value());  // d5

    const std::optional<MoveResult> result =
        game.PlayMove(Move{{4, 4}, {3, 3}});  // exd5

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->captured.type, PieceType::kPawn);
    EXPECT_EQ(result->captured.color, Color::kBlack);
    EXPECT_TRUE(result->captured_square == (Square{3, 3}));
    EXPECT_EQ(game.CapturedCount(Color::kBlack), 1);
    EXPECT_EQ(game.CapturedCount(Color::kWhite), 0);
    EXPECT_EQ(game.CapturedAt(Color::kBlack, 0), PieceType::kPawn);
    EXPECT_EQ(game.CapturedAt(Color::kBlack, 1), PieceType::kNone);
}

TEST(ChessGameTest, EnPassantCapturesThePassedPawn) {
    Game game = FromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");

    const std::optional<MoveResult> result = game.PlayMove(Move{{3, 4}, {2, 3}});

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->captured.type, PieceType::kPawn);
    EXPECT_TRUE(result->captured_square == (Square{3, 3}));
    EXPECT_EQ(game.PieceAt(3, 3).type, PieceType::kNone);
    EXPECT_EQ(game.PieceAt(2, 3).type, PieceType::kPawn);
    EXPECT_EQ(game.PieceAt(2, 3).color, Color::kWhite);
}

TEST(ChessGameTest, EnPassantIsOnlyAvailableImmediately) {
    Game game;
    ASSERT_TRUE(game.PlayMove(Move{{6, 4}, {4, 4}}).has_value());  // e4
    ASSERT_TRUE(game.PlayMove(Move{{1, 0}, {2, 0}}).has_value());  // a6
    ASSERT_TRUE(game.PlayMove(Move{{4, 4}, {3, 4}}).has_value());  // e5
    ASSERT_TRUE(game.PlayMove(Move{{1, 3}, {3, 3}}).has_value());  // d5
    EXPECT_TRUE(HasMove(game.LegalMoves(), Move{{3, 4}, {2, 3}}));

    ASSERT_TRUE(game.PlayMove(Move{{6, 0}, {5, 0}}).has_value());  // a3
    ASSERT_TRUE(game.PlayMove(Move{{1, 7}, {2, 7}}).has_value());  // h6

    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{3, 4}, {2, 3}}));
}

TEST(ChessGameTest, KingsideCastlingMovesTheRookToo) {
    Game game = FromFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1");

    const std::optional<MoveResult> result = game.PlayMove(Move{{7, 4}, {7, 6}});

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->is_castling);
    EXPECT_TRUE(result->rook_from == (Square{7, 7}));
    EXPECT_TRUE(result->rook_to == (Square{7, 5}));
    EXPECT_EQ(game.PieceAt(7, 6).type, PieceType::kKing);
    EXPECT_EQ(game.PieceAt(7, 5).type, PieceType::kRook);
    EXPECT_EQ(game.PieceAt(7, 7).type, PieceType::kNone);
}

TEST(ChessGameTest, QueensideCastlingMovesTheRookToo) {
    Game game = FromFen("4k3/8/8/8/8/8/8/R3K3 w Q - 0 1");

    const std::optional<MoveResult> result = game.PlayMove(Move{{7, 4}, {7, 2}});

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->is_castling);
    EXPECT_EQ(game.PieceAt(7, 2).type, PieceType::kKing);
    EXPECT_EQ(game.PieceAt(7, 3).type, PieceType::kRook);
    EXPECT_EQ(game.PieceAt(7, 0).type, PieceType::kNone);
}

TEST(ChessGameTest, CannotCastleThroughAttackedSquare) {
    const Game game = FromFen("4k3/8/8/8/8/5r2/8/4K2R w K - 0 1");

    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{7, 4}, {7, 6}}));
}

TEST(ChessGameTest, CannotCastleOutOfCheck) {
    const Game game = FromFen("4k3/8/8/8/8/8/4r3/R3K2R w KQ - 0 1");

    ASSERT_TRUE(game.IsInCheck(Color::kWhite));
    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{7, 4}, {7, 6}}));
    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{7, 4}, {7, 2}}));
}

TEST(ChessGameTest, MovingTheRookForfeitsThatCastlingRight) {
    Game game = FromFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
    ASSERT_TRUE(game.PlayMove(Move{{7, 7}, {6, 7}}).has_value());
    ASSERT_TRUE(game.PlayMove(Move{{0, 4}, {0, 3}}).has_value());
    ASSERT_TRUE(game.PlayMove(Move{{6, 7}, {7, 7}}).has_value());
    ASSERT_TRUE(game.PlayMove(Move{{0, 3}, {0, 4}}).has_value());

    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{7, 4}, {7, 6}}));
}

TEST(ChessGameTest, PawnReachingTheLastRankOffersFourPromotions) {
    Game game = FromFen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");

    EXPECT_EQ(game.LegalMovesFrom(1, 0).size(), 4u);
    EXPECT_FALSE(game.PlayMove(Move{{1, 0}, {0, 0}}).has_value());

    const std::optional<MoveResult> result =
        game.PlayMove(Move{{1, 0}, {0, 0}, PieceType::kKnight});

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->moved.type, PieceType::kPawn);
    EXPECT_EQ(game.PieceAt(0, 0).type, PieceType::kKnight);
    EXPECT_EQ(game.PieceAt(0, 0).color, Color::kWhite);
}

TEST(ChessGameTest, PinnedPieceCannotLeaveTheLine) {
    const Game game = FromFen("4r1k1/8/8/8/8/8/4B3/4K3 w - - 0 1");

    EXPECT_TRUE(game.LegalMovesFrom(6, 4).empty());
}

TEST(ChessGameTest, KingCannotStepIntoCheck) {
    const Game game = FromFen("4k3/8/8/8/8/8/8/r3K3 w - - 0 1");

    ASSERT_EQ(game.Status(), GameStatus::kCheck);
    EXPECT_EQ(game.StatusText(), "White is in check");
    EXPECT_FALSE(HasMove(game.LegalMoves(), Move{{7, 4}, {7, 3}}));
    EXPECT_TRUE(HasMove(game.LegalMoves(), Move{{7, 4}, {6, 4}}));
}

TEST(ChessGameTest, FoolsMateIsCheckmate) {
    Game game;
    ASSERT_TRUE(game.PlayMove(Move{{6, 5}, {5, 5}}).has_value());  // f3
    ASSERT_TRUE(game.PlayMove(Move{{1, 4}, {3, 4}}).has_value());  // e5
    ASSERT_TRUE(game.PlayMove(Move{{6, 6}, {4, 6}}).has_value());  // g4
    ASSERT_TRUE(game.PlayMove(Move{{0, 3}, {4, 7}}).has_value());  // Qh4#

    EXPECT_EQ(game.Status(), GameStatus::kCheckmateBlackWins);
    EXPECT_TRUE(game.IsOver());
    EXPECT_EQ(game.StatusText(), "Checkmate! Black wins!");
    EXPECT_TRUE(game.LegalMoves().empty());
}

TEST(ChessGameTest, StalemateIsADraw) {
    const Game game = FromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");

    EXPECT_FALSE(game.IsInCheck(Color::kBlack));
    EXPECT_EQ(game.Status(), GameStatus::kStalemate);
    EXPECT_TRUE(game.IsOver());
}

TEST(ChessGameTest, BareKingsAreADraw) {
    const Game game = FromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");

    EXPECT_EQ(game.Status(), GameStatus::kDrawInsufficientMaterial);
}

TEST(ChessGameTest, SingleMinorPieceCannotMate) {
    EXPECT_EQ(FromFen("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1").Status(),
              GameStatus::kDrawInsufficientMaterial);
    EXPECT_EQ(FromFen("4k3/8/8/8/8/8/8/1N2K3 w - - 0 1").Status(),
              GameStatus::kDrawInsufficientMaterial);
}

TEST(ChessGameTest, BishopsOnTheSameColorCannotMate) {
    EXPECT_EQ(FromFen("4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1").Status(),
              GameStatus::kDrawInsufficientMaterial);
    EXPECT_EQ(FromFen("2b1k3/8/8/8/8/8/8/2B1K3 w - - 0 1").Status(),
              GameStatus::kInProgress);
}

TEST(ChessGameTest, RookIsEnoughMaterial) {
    EXPECT_EQ(FromFen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1").Status(),
              GameStatus::kInProgress);
}

TEST(ChessGameTest, FiftyMoveRuleEndsTheGame) {
    const Game game = FromFen("4k3/8/8/8/8/8/8/R3K3 w - - 100 80");

    EXPECT_EQ(game.Status(), GameStatus::kDrawFiftyMoveRule);
    EXPECT_TRUE(game.IsOver());
}

TEST(ChessGameTest, LoadFenRejectsMalformedInputAndChangesNothing) {
    Game game;
    ASSERT_TRUE(game.PlayMove(Move{{6, 4}, {4, 4}}).has_value());

    EXPECT_FALSE(game.LoadFen(""));
    EXPECT_FALSE(game.LoadFen("8/8/8/8/8/8/8 w - -"));         // Seven rows.
    EXPECT_FALSE(game.LoadFen("9/8/8/8/8/8/8/8 w - -"));       // Nine columns.
    EXPECT_FALSE(game.LoadFen("4x3/8/8/8/8/8/8/8 w - -"));     // Unknown piece.
    EXPECT_FALSE(game.LoadFen("8/8/8/8/8/8/8/8 z - -"));       // Bad side.
    EXPECT_FALSE(game.LoadFen("8/8/8/8/8/8/8/8 w - e9"));      // Bad square.
    EXPECT_EQ(game.side_to_move(), Color::kBlack);
    EXPECT_EQ(game.PieceAt(4, 4).type, PieceType::kPawn);
}

TEST(ChessGameTest, ResetRestoresTheStartingPosition) {
    Game game;
    ASSERT_TRUE(game.PlayMove(Move{{6, 4}, {4, 4}}).has_value());
    ASSERT_TRUE(game.PlayMove(Move{{1, 3}, {3, 3}}).has_value());
    ASSERT_TRUE(game.PlayMove(Move{{4, 4}, {3, 3}}).has_value());

    game.Reset();

    EXPECT_EQ(CountPieces(game), 32);
    EXPECT_EQ(game.CapturedCount(Color::kBlack), 0);
    EXPECT_EQ(game.side_to_move(), Color::kWhite);
    EXPECT_EQ(game.LegalMoves().size(), 20u);
}

}  // namespace
}  // namespace chess