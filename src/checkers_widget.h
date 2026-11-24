#ifndef MARBLE_SOLITAIRE_SRC_CHECKERS_WIDGET_H_
#define MARBLE_SOLITAIRE_SRC_CHECKERS_WIDGET_H_

#include <random>
#include <vector>

#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QWidget>

#include "checkers_ai.h"
#include "checkers_game.h"

class QMouseEvent;
class QPaintEvent;
class QPainter;
class QTimer;
class QVariantAnimation;

// Draws a checkers board with pieces taken from a sprite sheet, lets the
// player select and move pieces, animates every move, and can play Red
// against the person at a chosen difficulty.
//
// All rules live in checkers::Game and all computer play in
// checkers::ChooseMove(); this class holds only the selection, animation and
// timing state, and reports the game's status through StatusChanged(). Note
// that paintEvent() and mousePressEvent() keep Qt's lowerCamelCase spelling
// because they override virtual functions declared by QWidget.
class CheckersWidget : public QWidget {
    Q_OBJECT

public:
    explicit CheckersWidget(QWidget* parent = nullptr);

    // Chooses who the person plays against. With `vs_cpu` set, the computer
    // plays Red at `difficulty` and the person plays Black. Takes effect at the
    // next ResetBoard().
    void SetOpponent(bool vs_cpu, checkers::Difficulty difficulty);

    // Cancels any animation and starts a new game with Black to move.
    void ResetBoard();

signals:
    // Emitted whenever the status text changes, for example "Black's turn",
    // "Red wins!" or "It's a draw!".
    void StatusChanged(const QString& text);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    // Where the board is drawn at the current widget size.
    struct Layout {
        double square_side = 0.0;  // Pixels.
        QPointF origin;            // Pixels; top-left corner of the 8x8 squares.
        QRectF frame;              // Pixels; where the board's frame is drawn.
    };

    Layout ComputeLayout() const;
    QPointF SquareCenter(const Layout& layout, const checkers::Position& square)
        const;

    // Finds the board square under `point`. Returns false if there is none.
    bool FindSquareAt(const QPointF& point, checkers::Position* square) const;

    void DrawBoard(QPainter* painter, const Layout& layout) const;
    void DrawHighlights(QPainter* painter, const Layout& layout) const;

    // Draws frame `frame` of the sprite sheet into `target`. The sheet must
    // have loaded.
    void DrawFrame(QPainter* painter, int frame, const QRectF& target) const;

    // Draws one piece, `side` pixels across, at the given opacity (0 to 1).
    void DrawPiece(QPainter* painter, checkers::Piece piece,
                   const QPointF& center, double side, double opacity) const;

    // Draws `player`'s crown into `target`.
    void DrawCrown(QPainter* painter, checkers::Player player,
                   const QRectF& target) const;

    // Draws the end-of-game pop-up over the board.
    void DrawGamePopup(QPainter* painter, const Layout& layout) const;

    // Returns true while the end-of-game pop-up is showing.
    bool IsPopupVisible() const;

    // Draws the piece that is travelling, on top of everything else.
    void DrawMovingPiece(QPainter* painter, const Layout& layout) const;

    void SelectPiece(const checkers::Position& square,
                     std::vector<checkers::Move> moves);
    void ClearSelection();

    // Returns the selected piece's move that ends on `square`, or nullptr.
    const checkers::Move* FindSelectedMoveTo(
        const checkers::Position& square) const;

    // Applies `move` to the game and animates it.
    void StartMoveAnimation(checkers::Move move);
    void FinishMoveAnimation();

    // Emits StatusChanged() with the game's current status text.
    void EmitStatus();

    // Returns true while the computer is the player to move.
    bool IsCpuTurn() const;

    // Starts the short pause before the computer moves, if it is its turn.
    void ScheduleCpuMove();

    // Makes the computer's move.
    void PlayCpuMove();

    checkers::Game game_;

    // The board as it was before the move being animated. It is drawn while
    // the animation runs, because game_ already holds the finished move.
    checkers::Game board_before_move_;

    // The sprite sheet holds seven square frames, laid out in a grid whose shape
    // is worked out from the image's proportions. board_pixmap_ is the board
    // frame cut out of it and mirrored; it is null if the sheet did not load.
    QPixmap sprite_sheet_;
    QPixmap board_pixmap_;
    int sprite_columns_ = 1;
    int sprite_rows_ = 1;

    // The pop-up shows when a game ends, until the person clicks it away.
    bool is_popup_dismissed_ = false;

    // Selection.
    bool has_selection_ = false;
    checkers::Position selected_;
    std::vector<checkers::Move> selected_moves_;

    // Move animation. Progress counts hops: 0 to 1 is the first hop of the
    // path, 1 to 2 the second, and so on.
    QVariantAnimation* move_animation_ = nullptr;
    bool is_animating_ = false;
    checkers::Move animated_move_;
    double animation_progress_ = 0.0;

    // Computer opponent.
    bool vs_cpu_ = false;
    checkers::Difficulty difficulty_ = checkers::Difficulty::kNormal;
    QTimer* cpu_timer_ = nullptr;
    std::mt19937 random_engine_{std::random_device{}()};
};

#endif  // MARBLE_SOLITAIRE_SRC_CHECKERS_WIDGET_H_