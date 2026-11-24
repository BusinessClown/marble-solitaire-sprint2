#ifndef MARBLE_SOLITAIRE_SRC_CHESS_GAME_H_
#define MARBLE_SOLITAIRE_SRC_CHESS_GAME_H_

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace chess {

// The two sides. White starts on row 7 of the board and moves toward row 0.
enum class Color { kWhite = 0, kBlack = 1 };

// The values index tables in the widget, so keep kNone first.
enum class PieceType {
    kNone = 0,
    kPawn = 1,
    kKnight = 2,
    kBishop = 3,
    kRook = 4,
    kQueen = 5,
    kKing = 6,
};

// A piece on the board. A default-constructed Piece is an empty square.
struct Piece {
    PieceType type = PieceType::kNone;
    Color color = Color::kWhite;
};

// A board coordinate. Row 0 is rank 8 (Black's back rank) and column 0 is
// the a-file, so (7, 4) is White's king at the start of a game.
struct Square {
    int row = 0;
    int col = 0;
};

inline bool operator==(const Square& a, const Square& b) {
    return a.row == b.row && a.col == b.col;
}

inline bool operator!=(const Square& a, const Square& b) { return !(a == b); }

// One move. `promotion` is kNone unless a pawn reaches the last rank, in
// which case it is the piece the pawn becomes.
struct Move {
    Square from;
    Square to;
    PieceType promotion = PieceType::kNone;
};

inline bool operator==(const Move& a, const Move& b) {
    return a.from == b.from && a.to == b.to && a.promotion == b.promotion;
}

// Everything a UI needs to animate a move that has just been played.
struct MoveResult {
    Move move;
    Piece moved;             // The piece that moved, before any promotion.
    Piece captured;          // Type is kNone if nothing was captured.
    Square captured_square;  // Differs from move.to for en passant.
    bool is_castling = false;
    Square rook_from;  // Valid only when is_castling is true.
    Square rook_to;    // Valid only when is_castling is true.
};

// Overall progress of a game.
enum class GameStatus {
    kInProgress,
    kCheck,
    kCheckmateWhiteWins,
    kCheckmateBlackWins,
    kStalemate,
    kDrawInsufficientMaterial,
    kDrawFiftyMoveRule,
};

// Rules engine for chess: legal move generation (including castling, en
// passant and promotion), check, checkmate and the draw rules listed in
// GameStatus. Threefold repetition is not detected.
//
// This class holds no UI state and depends only on the standard library, so
// it can be unit tested directly. It is cheap to copy, which the computer
// player relies on when it searches. It is not thread-safe.
class Game {
public:
    static constexpr int kBoardSize = 8;

    // The most pieces one side can lose; the king is never captured.
    static constexpr int kMaxCaptured = 15;

    // Starts a new game from the standard starting position.
    Game();

    // Returns to the standard starting position.
    void Reset();

    // Loads a position written in Forsyth-Edwards Notation. The halfmove clock
    // is optional and the fullmove number is ignored. Returns false and changes
    // nothing if `fen` is malformed.
    bool LoadFen(const std::string& fen);

    // Returns the piece on a square. Returns an empty Piece for coordinates
    // that are off the board.
    Piece PieceAt(int row, int col) const;

    Color side_to_move() const { return side_to_move_; }

    // Every legal move for the side to move. A pawn move that reaches the last
    // rank appears four times, once per promotion piece.
    std::vector<Move> LegalMoves() const;

    // The legal moves of the piece at (row, col). Empty if the square holds no
    // piece of the side to move.
    std::vector<Move> LegalMovesFrom(int row, int col) const;

    // Plays `move` if it is legal and returns what happened. Returns
    // std::nullopt and changes nothing otherwise.
    std::optional<MoveResult> PlayMove(const Move& move);

    // Plays `move` without checking it. `move` must come from LegalMoves().
    // This exists so the computer player can search without paying for a
    // legality check at every step.
    MoveResult ApplyMove(const Move& move);

    // Returns true if the king of `color` is attacked.
    bool IsInCheck(Color color) const;

    GameStatus Status() const;

    // Returns true once the game has been won or drawn.
    bool IsOver() const;

    // Human-readable description of Status(), for example "White's turn" or
    // "Checkmate! Black wins!".
    std::string StatusText() const;

    // Pieces of `color` that have been captured, oldest first.
    int CapturedCount(Color color) const;
    PieceType CapturedAt(Color color, int index) const;

private:
    void AppendLegalMoves(int row, int col, std::vector<Move>* moves) const;
    void AppendPseudoLegalMoves(int row, int col,
                                std::vector<Move>* moves) const;
    void AppendCastlingMoves(const Square& from,
                             std::vector<Move>* moves) const;

    // Returns true if a piece of color `by` attacks the square.
    bool IsSquareAttacked(int row, int col, Color by) const;

    bool HasInsufficientMaterial() const;

    // Forgets the castling rights that depend on the piece on `square`. Called
    // for both ends of every move.
    void ClearCastlingRightsFor(const Square& square);

    std::array<std::array<Piece, kBoardSize>, kBoardSize> board_;
    Color side_to_move_ = Color::kWhite;

    // Indexed by color * 2, plus 0 for kingside and 1 for queenside.
    std::array<bool, 4> castling_rights_;

    // The square a pawn just skipped over with a two-square advance.
    std::optional<Square> en_passant_target_;

    // Moves since the last capture or pawn move, counted in half moves.
    int halfmove_clock_ = 0;

    // Captured pieces, indexed by the color of the captured piece.
    std::array<std::array<PieceType, kMaxCaptured>, 2> captured_;
    std::array<int, 2> captured_count_;
};

}  // namespace chess

#endif  // MARBLE_SOLITAIRE_SRC_CHESS_GAME_H_