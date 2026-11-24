#ifndef MARBLE_SOLITAIRE_SRC_CHECKERS_GAME_H_
#define MARBLE_SOLITAIRE_SRC_CHECKERS_GAME_H_

#include <array>
#include <string>
#include <vector>

namespace checkers {

// The two sides. Black starts at the bottom of the board (high row numbers),
// moves toward row 0, and moves first. Red starts at the top.
enum class Player { kBlack, kRed };

// Contents of one square. The small underlying type keeps copies of Game
// cheap, which matters to the computer player's search.
enum class Piece : unsigned char {
    kEmpty,
    kBlackMan,
    kBlackKing,
    kRedMan,
    kRedKing,
};

// Overall progress of a game.
enum class GameState { kInProgress, kBlackWins, kRedWins, kDraw };

// A board coordinate. Row 0 is the top of the board.
struct Position {
    int row = 0;
    int col = 0;
};

inline bool operator==(const Position& a, const Position& b) {
    return a.row == b.row && a.col == b.col;
}

// One complete turn by one piece, which may be several jumps in a row.
//
// `path` starts at the square the piece leaves and lists every square it
// lands on, so a simple step has two entries and a double jump has three.
// `captured` lists the squares of the jumped pieces, in jump order, and is
// empty for a simple step.
struct Move {
    std::vector<Position> path;
    std::vector<Position> captured;
};

// Rules engine for American checkers (English draughts): 8x8 board, pieces
// on the dark squares, men move and capture diagonally forward, kings in
// every diagonal direction, one square at a time. Capturing is mandatory and
// a jump must be continued while the same piece can keep jumping. A man that
// reaches the far row is crowned and its turn ends.
//
// A player with no legal move loses. A game with kDrawPlyLimit turns in a
// row that neither captured nor moved a man is a draw.
//
// This class holds no UI state and depends only on the standard library, so
// it can be unit tested directly. It is not thread-safe.
class Game {
public:
    static constexpr int kBoardSize = 8;

    // Turns without a capture or a man moving after which the game is drawn.
    static constexpr int kDrawPlyLimit = 80;

    using Board = std::array<std::array<Piece, kBoardSize>, kBoardSize>;

    // Starts a new game.
    Game();

    // Sets up the starting position: 12 pieces each, Black to move.
    void Reset();

    // Replaces the position with the one drawn in `rows`, for tests and custom
    // positions. Each row is kBoardSize characters: '.' empty, 'b' black man,
    // 'B' black king, 'r' red man, 'R' red king. Pieces may only stand on dark
    // squares. Returns false and changes nothing if `rows` is malformed.
    bool SetUp(const std::array<std::string, kBoardSize>& rows,
               Player to_move);

    // Returns the piece on a square. Returns Piece::kEmpty for coordinates off
    // the board.
    Piece PieceAt(int row, int col) const;

    // The player to move. Meaningful only while the game is in progress.
    Player current_player() const { return current_player_; }

    GameState state() const { return state_; }

    bool is_over() const { return state_ != GameState::kInProgress; }

    // Every legal move for the player to move. If any move captures, only
    // capturing moves are returned. Empty once the game is over.
    std::vector<Move> LegalMoves() const;

    // The legal moves of the piece on (row, col).
    std::vector<Move> MovesFrom(int row, int col) const;

    // Plays `move`, which must have the same path as a legal move. Returns
    // false and changes nothing if it is not legal.
    bool PlayMove(const Move& move);

    // Number of pieces, men and kings, that `player` has on the board.
    int CountPieces(Player player) const;

    // Human-readable description of the game, for example "Black's turn",
    // "Red wins!" or "It's a draw!".
    std::string StatusText() const;

    // Pieces stand only on dark squares, those where row + col is odd.
    static bool IsDarkSquare(int row, int col);

    // Which side a piece belongs to. `piece` must not be Piece::kEmpty.
    static Player OwnerOf(Piece piece);

    static bool IsKing(Piece piece);

private:
    // Recomputes state_ after a move or a set-up.
    void UpdateState();

    Board board_;
    Player current_player_ = Player::kBlack;
    GameState state_ = GameState::kInProgress;
    int plies_without_progress_ = 0;
};

}  // namespace checkers

#endif  // MARBLE_SOLITAIRE_SRC_CHECKERS_GAME_H_