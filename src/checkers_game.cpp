#include "checkers_game.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace checkers {
namespace {

using Board = Game::Board;

// Number of rows of pieces each side starts with.
constexpr int kStartingRows = 3;

struct Offset {
    int row;
    int col;
};

// The four diagonal steps. Men may use only the two that point forward.
constexpr std::array<Offset, 4> kDiagonals = {
    {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}}};

bool IsOnBoard(int row, int col) {
    return row >= 0 && row < Game::kBoardSize && col >= 0 &&
           col < Game::kBoardSize;
}

Player OpponentOf(Player player) {
    return player == Player::kBlack ? Player::kRed : Player::kBlack;
}

// The row step that moves a man of `player` toward the far side.
int ForwardRow(Player player) { return player == Player::kBlack ? -1 : 1; }

// The row on which a man of `player` is crowned.
int KingRow(Player player) {
    return player == Player::kBlack ? 0 : Game::kBoardSize - 1;
}

Piece KingOf(Player player) {
    return player == Player::kBlack ? Piece::kBlackKing : Piece::kRedKing;
}

bool IsOwnedBy(Piece piece, Player player) {
    return piece != Piece::kEmpty && Game::OwnerOf(piece) == player;
}

bool CanTravel(Piece piece, const Offset& step) {
    return Game::IsKing(piece) || step.row == ForwardRow(Game::OwnerOf(piece));
}

bool Contains(const std::vector<Position>& positions,
              const Position& position) {
    return std::find(positions.begin(), positions.end(), position) !=
           positions.end();
}

// Extends the jump in `*partial`, whose path ends where the piece now
// stands, and appends every finished jump sequence to `*jumps`. `board` must
// have the moving piece's starting square emptied, so that it can land
// there again. Jumped pieces stay on `board` until the move ends, which is
// what stops a piece from jumping one twice or landing on one.
void CollectJumps(const Board& board, Piece piece, Move* partial,
                  std::vector<Move>* jumps) {
    const Position here = partial->path.back();
    const Player owner = Game::OwnerOf(piece);
    bool can_continue = false;

    for (const Offset& step : kDiagonals) {
        if (!CanTravel(piece, step)) {
            continue;
        }
        const Position over{here.row + step.row, here.col + step.col};
        const Position landing{here.row + 2 * step.row, here.col + 2 * step.col};
        if (!IsOnBoard(landing.row, landing.col) ||
            !IsOwnedBy(board[over.row][over.col], OpponentOf(owner)) ||
            Contains(partial->captured, over) ||
            board[landing.row][landing.col] != Piece::kEmpty) {
            continue;
        }

        can_continue = true;
        partial->path.push_back(landing);
        partial->captured.push_back(over);
        const bool is_crowned =
            !Game::IsKing(piece) && landing.row == KingRow(owner);
        if (is_crowned) {
            jumps->push_back(*partial);  // Being crowned ends the turn.
        } else {
            CollectJumps(board, piece, partial, jumps);
        }
        partial->path.pop_back();
        partial->captured.pop_back();
    }

    if (!can_continue && !partial->captured.empty()) {
        jumps->push_back(*partial);
    }
}

void CollectSteps(const Board& board, const Position& from,
                  std::vector<Move>* steps) {
    const Piece piece = board[from.row][from.col];
    for (const Offset& step : kDiagonals) {
        const Position to{from.row + step.row, from.col + step.col};
        if (CanTravel(piece, step) && IsOnBoard(to.row, to.col) &&
            board[to.row][to.col] == Piece::kEmpty) {
            steps->push_back(Move{{from, to}, {}});
        }
    }
}

// Every legal move for `player`, honouring mandatory capture.
std::vector<Move> GenerateMoves(const Board& board, Player player) {
    std::vector<Move> jumps;
    std::vector<Move> steps;
    for (int row = 0; row < Game::kBoardSize; ++row) {
        for (int col = 0; col < Game::kBoardSize; ++col) {
            const Piece piece = board[row][col];
            if (!IsOwnedBy(piece, player)) {
                continue;
            }
            const Position from{row, col};

            Board without_piece = board;
            without_piece[row][col] = Piece::kEmpty;
            Move partial;
            partial.path.push_back(from);
            CollectJumps(without_piece, piece, &partial, &jumps);

            CollectSteps(board, from, &steps);
        }
    }
    return jumps.empty() ? steps : jumps;
}

}  // namespace

Game::Game() { Reset(); }

void Game::Reset() {
    for (auto& row : board_) {
        row.fill(Piece::kEmpty);
    }
    for (int row = 0; row < kStartingRows; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            if (IsDarkSquare(row, col)) {
                board_[row][col] = Piece::kRedMan;
                board_[kBoardSize - 1 - row][kBoardSize - 1 - col] = Piece::kBlackMan;
            }
        }
    }
    current_player_ = Player::kBlack;
    state_ = GameState::kInProgress;
    plies_without_progress_ = 0;
}

bool Game::SetUp(const std::array<std::string, kBoardSize>& rows,
                 Player to_move) {
    Board board;
    for (int row = 0; row < kBoardSize; ++row) {
        if (rows[row].size() != static_cast<std::size_t>(kBoardSize)) {
            return false;
        }
        for (int col = 0; col < kBoardSize; ++col) {
            Piece piece = Piece::kEmpty;
            switch (rows[row][col]) {
            case '.':
                break;
            case 'b':
                piece = Piece::kBlackMan;
                break;
            case 'B':
                piece = Piece::kBlackKing;
                break;
            case 'r':
                piece = Piece::kRedMan;
                break;
            case 'R':
                piece = Piece::kRedKing;
                break;
            default:
                return false;
            }
            if (piece != Piece::kEmpty && !IsDarkSquare(row, col)) {
                return false;
            }
            board[row][col] = piece;
        }
    }

    board_ = board;
    current_player_ = to_move;
    plies_without_progress_ = 0;
    UpdateState();
    return true;
}

Piece Game::PieceAt(int row, int col) const {
    if (!IsOnBoard(row, col)) {
        return Piece::kEmpty;
    }
    return board_[row][col];
}

std::vector<Move> Game::LegalMoves() const {
    if (is_over()) {
        return {};
    }
    return GenerateMoves(board_, current_player_);
}

std::vector<Move> Game::MovesFrom(int row, int col) const {
    std::vector<Move> moves;
    for (Move& move : LegalMoves()) {
        if (move.path.front() == Position{row, col}) {
            moves.push_back(std::move(move));
        }
    }
    return moves;
}

bool Game::PlayMove(const Move& move) {
    const std::vector<Move> legal_moves = LegalMoves();
    const auto match = std::find_if(
        legal_moves.begin(), legal_moves.end(), [&move](const Move& legal) {
            return legal.path == move.path;
        });
    if (match == legal_moves.end()) {
        return false;
    }

    // Use the generated move, which always has `captured` filled in.
    const Position from = match->path.front();
    const Position to = match->path.back();
    Piece piece = board_[from.row][from.col];
    const bool is_man = !IsKing(piece);

    board_[from.row][from.col] = Piece::kEmpty;
    for (const Position& captured : match->captured) {
        board_[captured.row][captured.col] = Piece::kEmpty;
    }
    if (is_man && to.row == KingRow(current_player_)) {
        piece = KingOf(current_player_);
    }
    board_[to.row][to.col] = piece;

    if (is_man || !match->captured.empty()) {
        plies_without_progress_ = 0;
    } else {
        ++plies_without_progress_;
    }
    current_player_ = OpponentOf(current_player_);
    UpdateState();
    return true;
}

int Game::CountPieces(Player player) const {
    int count = 0;
    for (const auto& row : board_) {
        for (const Piece piece : row) {
            if (IsOwnedBy(piece, player)) {
                ++count;
            }
        }
    }
    return count;
}

std::string Game::StatusText() const {
    switch (state_) {
    case GameState::kBlackWins:
        return "Black wins!";
    case GameState::kRedWins:
        return "Red wins!";
    case GameState::kDraw:
        return "It's a draw!";
    case GameState::kInProgress:
        break;
    }
    return current_player_ == Player::kBlack ? "Black's turn" : "Red's turn";
}

bool Game::IsDarkSquare(int row, int col) { return (row + col) % 2 == 1; }

Player Game::OwnerOf(Piece piece) {
    return piece == Piece::kBlackMan || piece == Piece::kBlackKing
               ? Player::kBlack
               : Player::kRed;
}

bool Game::IsKing(Piece piece) {
    return piece == Piece::kBlackKing || piece == Piece::kRedKing;
}

void Game::UpdateState() {
    if (GenerateMoves(board_, current_player_).empty()) {
        state_ = current_player_ == Player::kBlack ? GameState::kRedWins
                                                   : GameState::kBlackWins;
    } else if (plies_without_progress_ >= kDrawPlyLimit) {
        state_ = GameState::kDraw;
    } else {
        state_ = GameState::kInProgress;
    }
}

}  // namespace checkers