#ifndef MARBLE_SOLITAIRE_SRC_CHESS_BOARD_WIDGET_H_
#define MARBLE_SOLITAIRE_SRC_CHESS_BOARD_WIDGET_H_

#include <array>
#include <random>
#include <vector>

#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QWidget>

#include "chess_ai.h"
#include "chess_game.h"

class QMouseEvent;
class QPaintEvent;
class QPainter;
class QTimer;
class QVariantAnimation;

// How a new chess game is set up.
struct ChessSettings {
    bool vs_computer = false;
    chess::Difficulty difficulty = chess::Difficulty::kNormal;

    // The side the person plays against the computer. Ignored for two players.
    chess::Color human_color = chess::Color::kWhite;
};

// Draws a chess board, turns mouse clicks into moves, slides each piece to
// its destination, and moves captured pieces to a stack beside the board.
// Against the computer it also plays the computer's moves.
//
// All rules live in chess::Game and all move choosing in chess::ChooseMove();
// this class holds only the selection, animation and computer-turn state.
// Captured White pieces stack on the left of the board and captured Black
// pieces on the right. Note that paintEvent() and mousePressEvent() keep
// Qt's lowerCamelCase spelling because they override virtual functions
// declared by QWidget.
class ChessBoardWidget : public QWidget {
    Q_OBJECT

public:
    explicit ChessBoardWidget(QWidget* parent = nullptr);

    // Starts a new game, cancelling any selection, animation or pending
    // computer move.
    void StartGame(const ChessSettings& settings);

signals:
    // Emitted whenever the status text changes, for example "White's turn".
    void StatusChanged(const QString& text);

    // Emitted once when the game is won or drawn.
    void GameOver(chess::GameStatus status);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    // Where the board is drawn at the current widget size.
    struct Layout {
        double square_side = 0.0;  // Pixels.
        QPointF origin;            // Pixels; top-left corner of the board.
    };

    Layout ComputeLayout() const;
    QRectF SquareRect(const Layout& layout, int row, int col) const;
    QPointF SquareCenter(const Layout& layout, int row, int col) const;

    // Where the index-th captured piece of `color` rests beside the board.
    QPointF CapturedSlotCenter(const Layout& layout, chess::Color color,
                               int index) const;

    // Finds the board square under `point`. Returns false if there is none.
    bool FindSquareAt(const QPointF& point, chess::Square* square) const;

    bool IsHumanTurn() const;
    bool IsComputerTurn() const;
    bool IsCaptureMove(const chess::Move& move) const;

    // Returns true if the square's piece is drawn separately while a move is
    // animating.
    bool IsHiddenDuringAnimation(int row, int col) const;

    // Renders the glyph of every piece type once, so painting is cheap.
    void BuildGlyphPaths();

    void DrawBoard(QPainter* painter, const Layout& layout) const;
    void DrawHighlights(QPainter* painter, const Layout& layout) const;
    void DrawPieces(QPainter* painter, const Layout& layout) const;
    void DrawCapturedPieces(QPainter* painter, const Layout& layout) const;
    void DrawAnimatedPieces(QPainter* painter, const Layout& layout) const;
    void DrawPiece(QPainter* painter, const chess::Piece& piece,
                   const QPointF& center, double side) const;

    void SelectSquare(const chess::Square& square);
    void ClearSelection();

    // Plays the one of `candidates` the person picks. There is more than one
    // candidate only for a promotion, which asks for the new piece.
    void PlayHumanMove(const std::vector<chess::Move>& candidates);

    // Applies `move` to the game and animates it.
    void StartMoveAnimation(const chess::Move& move);
    void UpdateAnimationProgress(double value);
    void FinishMoveAnimation();

    void ScheduleComputerMove();
    void PlayComputerMove();

    void EmitStatus();

    chess::Game game_;
    ChessSettings settings_;
    std::mt19937 random_generator_{std::random_device{}()};

    // True when Black is drawn at the bottom.
    bool flipped_ = false;

    // One path per chess::PieceType, centred on the origin.
    std::array<QPainterPath, 7> glyph_paths_;

    // Selection.
    bool has_selection_ = false;
    chess::Square selected_;
    std::vector<chess::Move> selected_moves_;

    // The most recent move, highlighted on the board.
    bool has_last_move_ = false;
    chess::Move last_move_;

    // Move animation. The slide phase moves the piece (and the rook, when
    // castling); a capture then adds an exit phase in which the captured piece
    // travels to its stack.
    QVariantAnimation* move_animation_ = nullptr;
    bool is_animating_ = false;
    chess::MoveResult animated_;
    double animation_duration_ms_ = 0.0;
    double slide_progress_ = 0.0;  // 0 to 1.
    double exit_progress_ = 0.0;   // 0 to 1.

    // Gives the computer a short pause so its reply is easy to follow.
    QTimer* computer_timer_ = nullptr;
};

#endif  // MARBLE_SOLITAIRE_SRC_CHESS_BOARD_WIDGET_H_