#include "chess_game.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace chess {
namespace {

// Columns involved in castling. The king always starts on column 4.
constexpr int kKingColumn = 4;
constexpr int kKingsideRookColumn = 7;
constexpr int kQueensideRookColumn = 0;
constexpr int kKingsideKingTarget = 6;
constexpr int kQueensideKingTarget = 2;
constexpr int kKingsideRookTarget = 5;
constexpr int kQueensideRookTarget = 3;
constexpr int kQueensideKnightColumn = 1;  // Must be empty to castle.

constexpr int kWhitePawnStartRow = 6;
constexpr int kBlackPawnStartRow = 1;

constexpr std::array<PieceType, Game::kBoardSize> kBackRank = {
    {PieceType::kRook, PieceType::kKnight, PieceType::kBishop,
     PieceType::kQueen, PieceType::kKing, PieceType::kBishop,
     PieceType::kKnight, PieceType::kRook}};

constexpr std::array<PieceType, 4> kPromotionTypes = {
    {PieceType::kQueen, PieceType::kRook, PieceType::kBishop,
     PieceType::kKnight}};

struct Offset {
    int row;
    int col;
};

constexpr std::array<Offset, 8> kKnightOffsets = {
    {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}}};

// Also the eight directions a queen slides in.
constexpr std::array<Offset, 8> kEightDirections = {
    {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}}};

bool IsOnBoard(int row, int col) {
    return row >= 0 && row < Game::kBoardSize && col >= 0 &&
           col < Game::kBoardSize;
}

Color Opponent(Color color) {
    return color == Color::kWhite ? Color::kBlack : Color::kWhite;
}

int ColorIndex(Color color) { return static_cast<int>(color); }

int CastlingIndex(Color color, bool kingside) {
    return ColorIndex(color) * 2 + (kingside ? 0 : 1);
}

int HomeRow(Color color) {
    return color == Color::kWhite ? Game::kBoardSize - 1 : 0;
}

// The change in row of one pawn step.
int PawnDirection(Color color) { return color == Color::kWhite ? -1 : 1; }

std::optional<Piece> PieceFromFenChar(char ch) {
    Piece piece;
    piece.color = std::isupper(static_cast<unsigned char>(ch)) != 0
                      ? Color::kWhite
                      : Color::kBlack;
    switch (std::tolower(static_cast<unsigned char>(ch))) {
    case 'p':
        piece.type = PieceType::kPawn;
        break;
    case 'n':
        piece.type = PieceType::kKnight;
        break;
    case 'b':
        piece.type = PieceType::kBishop;
        break;
    case 'r':
        piece.type = PieceType::kRook;
        break;
    case 'q':
        piece.type = PieceType::kQueen;
        break;
    case 'k':
        piece.type = PieceType::kKing;
        break;
    default:
        return std::nullopt;
    }
    return piece;
}

// Adds a move to every square in `offsets` that is on the board and not
// occupied by a piece of the mover's own color. Used by knights and kings.
void AppendStepMoves(const Game& game, const Square& from,
                     const std::array<Offset, 8>& offsets,
                     std::vector<Move>* moves) {
    const Color color = game.PieceAt(from.row, from.col).color;
    for (const Offset& offset : offsets) {
        const int row = from.row + offset.row;
        const int col = from.col + offset.col;
        if (!IsOnBoard(row, col)) {
            continue;
        }
        const Piece target = game.PieceAt(row, col);
        if (target.type == PieceType::kNone || target.color != color) {
            moves->push_back(Move{from, Square{row, col}});
        }
    }
}

// Slides along straight lines and/or diagonals until blocked. Used by
// rooks, bishops and queens.
void AppendSlidingMoves(const Game& game, const Square& from, bool orthogonal,
                        bool diagonal, std::vector<Move>* moves) {
    const Color color = game.PieceAt(from.row, from.col).color;
    for (const Offset& step : kEightDirections) {
        const bool is_diagonal = step.row != 0 && step.col != 0;
        if (is_diagonal ? !diagonal : !orthogonal) {
            continue;
        }
        int row = from.row + step.row;
        int col = from.col + step.col;
        while (IsOnBoard(row, col)) {
            const Piece target = game.PieceAt(row, col);
            if (target.type == PieceType::kNone) {
                moves->push_back(Move{from, Square{row, col}});
            } else {
                if (target.color != color) {
                    moves->push_back(Move{from, Square{row, col}});
                }
                break;
            }
            row += step.row;
            col += step.col;
        }
    }
}

void AppendPawnMoves(const Game& game, const Square& from,
                     const std::optional<Square>& en_passant_target,
                     std::vector<Move>* moves) {
    const Color color = game.PieceAt(from.row, from.col).color;
    const int direction = PawnDirection(color);
    const int start_row =
        color == Color::kWhite ? kWhitePawnStartRow : kBlackPawnStartRow;
    const int promotion_row = HomeRow(Opponent(color));

    // Adds the move, or the four promotions if it reaches the last rank.
    const auto add = [&](const Square& to) {
        if (to.row == promotion_row) {
            for (const PieceType type : kPromotionTypes) {
                moves->push_back(Move{from, to, type});
            }
        } else {
            moves->push_back(Move{from, to});
        }
    };

    const int one_row = from.row + direction;
    if (IsOnBoard(one_row, from.col) &&
        game.PieceAt(one_row, from.col).type == PieceType::kNone) {
        add(Square{one_row, from.col});
        const int two_row = from.row + 2 * direction;
        if (from.row == start_row &&
            game.PieceAt(two_row, from.col).type == PieceType::kNone) {
            add(Square{two_row, from.col});
        }
    }

    for (const int delta : {-1, 1}) {
        const Square to{one_row, from.col + delta};
        if (!IsOnBoard(to.row, to.col)) {
            continue;
        }
        const Piece target = game.PieceAt(to.row, to.col);
        const bool is_capture =
            target.type != PieceType::kNone && target.color != color;
        const bool is_en_passant =
            en_passant_target.has_value() && *en_passant_target == to;
        if (is_capture || is_en_passant) {
            add(to);
        }
    }
}

}  // namespace

Game::Game() { Reset(); }

void Game::Reset() {
    for (auto& row : board_) {
        row.fill(Piece{});
    }
    for (int col = 0; col < kBoardSize; ++col) {
        board_[0][col] = Piece{kBackRank[col], Color::kBlack};
        board_[1][col] = Piece{PieceType::kPawn, Color::kBlack};
        board_[kBoardSize - 2][col] = Piece{PieceType::kPawn, Color::kWhite};
        board_[kBoardSize - 1][col] = Piece{kBackRank[col], Color::kWhite};
    }
    side_to_move_ = Color::kWhite;
    castling_rights_.fill(true);
    en_passant_target_.reset();
    halfmove_clock_ = 0;
    for (auto& list : captured_) {
        list.fill(PieceType::kNone);
    }
    captured_count_.fill(0);
}

bool Game::LoadFen(const std::string& fen) {
    std::istringstream stream(fen);
    std::string placement;
    std::string active;
    std::string castling;
    std::string en_passant;
    if (!(stream >> placement >> active >> castling >> en_passant)) {
        return false;
    }
    int halfmove_clock = 0;
    stream >> halfmove_clock;  // Optional; stays 0 if absent.

    Game game;
    for (auto& row : game.board_) {
        row.fill(Piece{});
    }
    game.castling_rights_.fill(false);

    int row = 0;
    int col = 0;
    for (const char ch : placement) {
        if (ch == '/') {
            if (col != kBoardSize) {
                return false;
            }
            ++row;
            col = 0;
            if (row >= kBoardSize) {
                return false;
            }
        } else if (ch >= '1' && ch <= '8') {
            col += ch - '0';
            if (col > kBoardSize) {
                return false;
            }
        } else {
            const std::optional<Piece> piece = PieceFromFenChar(ch);
            if (!piece.has_value() || col >= kBoardSize) {
                return false;
            }
            game.board_[row][col] = *piece;
            ++col;
        }
    }
    if (row != kBoardSize - 1 || col != kBoardSize) {
        return false;
    }

    if (active == "w") {
        game.side_to_move_ = Color::kWhite;
    } else if (active == "b") {
        game.side_to_move_ = Color::kBlack;
    } else {
        return false;
    }

    if (castling != "-") {
        for (const char ch : castling) {
            switch (ch) {
            case 'K':
                game.castling_rights_[CastlingIndex(Color::kWhite, true)] = true;
                break;
            case 'Q':
                game.castling_rights_[CastlingIndex(Color::kWhite, false)] = true;
                break;
            case 'k':
                game.castling_rights_[CastlingIndex(Color::kBlack, true)] = true;
                break;
            case 'q':
                game.castling_rights_[CastlingIndex(Color::kBlack, false)] = true;
                break;
            default:
                return false;
            }
        }
    }

    if (en_passant != "-") {
        if (en_passant.size() != 2 || en_passant[0] < 'a' || en_passant[0] > 'h' ||
            en_passant[1] < '1' || en_passant[1] > '8') {
            return false;
        }
        game.en_passant_target_ =
            Square{kBoardSize - (en_passant[1] - '0'), en_passant[0] - 'a'};
    }

    game.halfmove_clock_ = std::max(0, halfmove_clock);
    *this = game;
    return true;
}

Piece Game::PieceAt(int row, int col) const {
    if (!IsOnBoard(row, col)) {
        return Piece{};
    }
    return board_[row][col];
}

bool Game::IsSquareAttacked(int row, int col, Color by) const {
    // A pawn attacks the two squares diagonally ahead of it, so an attacking
    // pawn sits one step "behind" the target from its own point of view.
    const int pawn_row = row - PawnDirection(by);
    for (const int delta : {-1, 1}) {
        const Piece piece = PieceAt(pawn_row, col + delta);
        if (piece.type == PieceType::kPawn && piece.color == by) {
            return true;
        }
    }

    for (const Offset& offset : kKnightOffsets) {
        const Piece piece = PieceAt(row + offset.row, col + offset.col);
        if (piece.type == PieceType::kKnight && piece.color == by) {
            return true;
        }
    }

    for (const Offset& step : kEightDirections) {
        const Piece adjacent = PieceAt(row + step.row, col + step.col);
        if (adjacent.type == PieceType::kKing && adjacent.color == by) {
            return true;
        }

        const bool is_diagonal = step.row != 0 && step.col != 0;
        const PieceType slider =
            is_diagonal ? PieceType::kBishop : PieceType::kRook;
        int r = row + step.row;
        int c = col + step.col;
        while (IsOnBoard(r, c)) {
            const Piece piece = board_[r][c];
            if (piece.type != PieceType::kNone) {
                if (piece.color == by &&
                    (piece.type == slider || piece.type == PieceType::kQueen)) {
                    return true;
                }
                break;
            }
            r += step.row;
            c += step.col;
        }
    }
    return false;
}

bool Game::IsInCheck(Color color) const {
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const Piece piece = board_[row][col];
            if (piece.type == PieceType::kKing && piece.color == color) {
                return IsSquareAttacked(row, col, Opponent(color));
            }
        }
    }
    return false;
}

void Game::AppendCastlingMoves(const Square& from,
                               std::vector<Move>* moves) const {
    const Color color = board_[from.row][from.col].color;
    const int home = HomeRow(color);
    const Color enemy = Opponent(color);
    if (from.row != home || from.col != kKingColumn ||
        IsSquareAttacked(home, kKingColumn, enemy)) {
        return;
    }

    const auto is_empty = [this, home](int col) {
        return board_[home][col].type == PieceType::kNone;
    };
    const auto is_safe = [this, home, enemy](int col) {
        return !IsSquareAttacked(home, col, enemy);
    };
    const auto has_rook = [this, home, color](int col) {
        const Piece piece = board_[home][col];
        return piece.type == PieceType::kRook && piece.color == color;
    };

    if (castling_rights_[CastlingIndex(color, true)] &&
        has_rook(kKingsideRookColumn) && is_empty(kKingsideRookTarget) &&
        is_empty(kKingsideKingTarget) && is_safe(kKingsideRookTarget) &&
        is_safe(kKingsideKingTarget)) {
        moves->push_back(Move{from, Square{home, kKingsideKingTarget}});
    }
    if (castling_rights_[CastlingIndex(color, false)] &&
        has_rook(kQueensideRookColumn) && is_empty(kQueensideKnightColumn) &&
        is_empty(kQueensideKingTarget) && is_empty(kQueensideRookTarget) &&
        is_safe(kQueensideKingTarget) && is_safe(kQueensideRookTarget)) {
        moves->push_back(Move{from, Square{home, kQueensideKingTarget}});
    }
}

void Game::AppendPseudoLegalMoves(int row, int col,
                                  std::vector<Move>* moves) const {
    const Piece piece = board_[row][col];
    const Square from{row, col};
    switch (piece.type) {
    case PieceType::kPawn:
        AppendPawnMoves(*this, from, en_passant_target_, moves);
        break;
    case PieceType::kKnight:
        AppendStepMoves(*this, from, kKnightOffsets, moves);
        break;
    case PieceType::kBishop:
        AppendSlidingMoves(*this, from, false, true, moves);
        break;
    case PieceType::kRook:
        AppendSlidingMoves(*this, from, true, false, moves);
        break;
    case PieceType::kQueen:
        AppendSlidingMoves(*this, from, true, true, moves);
        break;
    case PieceType::kKing:
        AppendStepMoves(*this, from, kEightDirections, moves);
        AppendCastlingMoves(from, moves);
        break;
    case PieceType::kNone:
        break;
    }
}

void Game::AppendLegalMoves(int row, int col,
                            std::vector<Move>* moves) const {
    std::vector<Move> candidates;
    AppendPseudoLegalMoves(row, col, &candidates);

    // A move is legal if it does not leave the mover's own king attacked.
    const Color mover = board_[row][col].color;
    for (const Move& move : candidates) {
        Game next = *this;
        next.ApplyMove(move);
        if (!next.IsInCheck(mover)) {
            moves->push_back(move);
        }
    }
}

std::vector<Move> Game::LegalMoves() const {
    std::vector<Move> moves;
    moves.reserve(48);
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const Piece piece = board_[row][col];
            if (piece.type != PieceType::kNone && piece.color == side_to_move_) {
                AppendLegalMoves(row, col, &moves);
            }
        }
    }
    return moves;
}

std::vector<Move> Game::LegalMovesFrom(int row, int col) const {
    std::vector<Move> moves;
    const Piece piece = PieceAt(row, col);
    if (piece.type != PieceType::kNone && piece.color == side_to_move_) {
        AppendLegalMoves(row, col, &moves);
    }
    return moves;
}

std::optional<MoveResult> Game::PlayMove(const Move& move) {
    const std::vector<Move> legal_moves =
        LegalMovesFrom(move.from.row, move.from.col);
    if (std::find(legal_moves.begin(), legal_moves.end(), move) ==
        legal_moves.end()) {
        return std::nullopt;
    }
    return ApplyMove(move);
}

void Game::ClearCastlingRightsFor(const Square& square) {
    for (const Color color : {Color::kWhite, Color::kBlack}) {
        if (square.row != HomeRow(color)) {
            continue;
        }
        if (square.col == kKingColumn) {
            castling_rights_[CastlingIndex(color, true)] = false;
            castling_rights_[CastlingIndex(color, false)] = false;
        } else if (square.col == kKingsideRookColumn) {
            castling_rights_[CastlingIndex(color, true)] = false;
        } else if (square.col == kQueensideRookColumn) {
            castling_rights_[CastlingIndex(color, false)] = false;
        }
    }
}

MoveResult Game::ApplyMove(const Move& move) {
    MoveResult result;
    result.move = move;

    const Piece piece = board_[move.from.row][move.from.col];
    result.moved = piece;

    // A pawn that changes column onto an empty square is capturing en passant;
    // the captured pawn is beside the mover, not on the destination.
    Square captured_square = move.to;
    Piece captured = board_[move.to.row][move.to.col];
    const bool is_en_passant = piece.type == PieceType::kPawn &&
                               move.from.col != move.to.col &&
                               captured.type == PieceType::kNone;
    if (is_en_passant) {
        captured_square = Square{move.from.row, move.to.col};
        captured = board_[captured_square.row][captured_square.col];
    }
    result.captured = captured;
    result.captured_square = captured_square;

    if (captured.type != PieceType::kNone) {
        const int index = ColorIndex(captured.color);
        if (captured_count_[index] < kMaxCaptured) {
            captured_[index][captured_count_[index]] = captured.type;
            ++captured_count_[index];
        }
        board_[captured_square.row][captured_square.col] = Piece{};
    }

    board_[move.from.row][move.from.col] = Piece{};
    Piece placed = piece;
    if (move.promotion != PieceType::kNone) {
        placed.type = move.promotion;
    }
    board_[move.to.row][move.to.col] = placed;

    // A king that moves two columns is castling; bring the rook across too.
    if (piece.type == PieceType::kKing &&
        std::abs(move.to.col - move.from.col) == 2) {
        const bool kingside = move.to.col > move.from.col;
        result.is_castling = true;
        result.rook_from = Square{
            move.from.row, kingside ? kKingsideRookColumn : kQueensideRookColumn};
        result.rook_to = Square{
            move.from.row, kingside ? kKingsideRookTarget : kQueensideRookTarget};
        board_[result.rook_to.row][result.rook_to.col] =
            board_[result.rook_from.row][result.rook_from.col];
        board_[result.rook_from.row][result.rook_from.col] = Piece{};
    }

    ClearCastlingRightsFor(move.from);
    ClearCastlingRightsFor(move.to);

    en_passant_target_.reset();
    if (piece.type == PieceType::kPawn &&
        std::abs(move.to.row - move.from.row) == 2) {
        en_passant_target_ =
            Square{(move.from.row + move.to.row) / 2, move.from.col};
    }

    const bool resets_clock =
        piece.type == PieceType::kPawn || captured.type != PieceType::kNone;
    halfmove_clock_ = resets_clock ? 0 : halfmove_clock_ + 1;
    side_to_move_ = Opponent(side_to_move_);
    return result;
}

bool Game::HasInsufficientMaterial() const {
    int knights = 0;
    int bishops = 0;
    bool has_light_bishop = false;
    bool has_dark_bishop = false;
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            switch (board_[row][col].type) {
            case PieceType::kPawn:
            case PieceType::kRook:
            case PieceType::kQueen:
                return false;
            case PieceType::kKnight:
                ++knights;
                break;
            case PieceType::kBishop:
                ++bishops;
                if ((row + col) % 2 == 0) {
                    has_light_bishop = true;
                } else {
                    has_dark_bishop = true;
                }
                break;
            case PieceType::kKing:
            case PieceType::kNone:
                break;
            }
        }
    }
    // King against king, or one minor piece. Otherwise only bishops that all
    // stand on one square color cannot deliver mate either.
    if (knights + bishops <= 1) {
        return true;
    }
    return knights == 0 && !(has_light_bishop && has_dark_bishop);
}

GameStatus Game::Status() const {
    const bool in_check = IsInCheck(side_to_move_);
    if (LegalMoves().empty()) {
        if (!in_check) {
            return GameStatus::kStalemate;
        }
        return side_to_move_ == Color::kWhite ? GameStatus::kCheckmateBlackWins
                                              : GameStatus::kCheckmateWhiteWins;
    }
    if (HasInsufficientMaterial()) {
        return GameStatus::kDrawInsufficientMaterial;
    }
    if (halfmove_clock_ >= 100) {
        return GameStatus::kDrawFiftyMoveRule;
    }
    return in_check ? GameStatus::kCheck : GameStatus::kInProgress;
}

bool Game::IsOver() const {
    switch (Status()) {
    case GameStatus::kInProgress:
    case GameStatus::kCheck:
        return false;
    case GameStatus::kCheckmateWhiteWins:
    case GameStatus::kCheckmateBlackWins:
    case GameStatus::kStalemate:
    case GameStatus::kDrawInsufficientMaterial:
    case GameStatus::kDrawFiftyMoveRule:
        return true;
    }
    return false;
}

std::string Game::StatusText() const {
    const std::string side =
        side_to_move_ == Color::kWhite ? "White" : "Black";
    switch (Status()) {
    case GameStatus::kInProgress:
        return side + "'s turn";
    case GameStatus::kCheck:
        return side + " is in check";
    case GameStatus::kCheckmateWhiteWins:
        return "Checkmate! White wins!";
    case GameStatus::kCheckmateBlackWins:
        return "Checkmate! Black wins!";
    case GameStatus::kStalemate:
        return "Stalemate - it's a draw!";
    case GameStatus::kDrawInsufficientMaterial:
        return "Draw - not enough pieces to checkmate";
    case GameStatus::kDrawFiftyMoveRule:
        return "Draw - fifty-move rule";
    }
    return side + "'s turn";
}

int Game::CapturedCount(Color color) const {
    return captured_count_[ColorIndex(color)];
}

PieceType Game::CapturedAt(Color color, int index) const {
    if (index < 0 || index >= CapturedCount(color)) {
        return PieceType::kNone;
    }
    return captured_[ColorIndex(color)][index];
}

}  // namespace chess