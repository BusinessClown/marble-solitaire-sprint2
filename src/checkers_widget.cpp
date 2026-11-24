#include "checkers_widget.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <QColor>
#include <QDebug>
#include <QEasingCurve>
#include <QFont>
#include <QImage>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QVariantAnimation>

#include "checkers_ai.h"
#include "checkers_game.h"

namespace {

// Sprite sheet, added to the .qrc file under the prefix "/assets". It holds
// seven square frames, numbered from 0 in reading order (left to right, then
// top to bottom): a man, a king and a crown for Black, then the same three
// for Red, then the board. The grid's shape is detected from the image; see
// DetectGrid().
constexpr char kSpriteSheetPath[] = ":/assets/checkers_sprites.png";
constexpr int kBlackManFrame = 0;
constexpr int kBlackKingFrame = 1;
constexpr int kBlackCrownFrame = 2;
constexpr int kRedManFrame = 3;
constexpr int kRedKingFrame = 4;
constexpr int kRedCrownFrame = 5;
constexpr int kBoardFrame = 6;

// The board frame's 8x8 squares fill the middle three quarters of the
// frame; the rest is the wooden border. (In the art, 192 of 256 pixels.)
constexpr double kBoardPlayfieldFraction = 192.0 / 256.0;

// Smallest size at which the board still reads clearly, in pixels.
constexpr int kMinimumSide = 320;

// The computer always plays Red; the person plays Black and moves first.
constexpr checkers::Player kCpuPlayer = checkers::Player::kRed;

// Size of a piece as a fraction of its square.
constexpr double kPieceScale = 0.84;

// Extra size a piece gains at the top of a hop, as a fraction of its size.
constexpr double kHopLift = 0.18;

constexpr double kPi = 3.14159265358979323846;

// Time one hop takes, in milliseconds. A double jump takes twice as long.
constexpr int kHopDurationMs = 300;

// Pause before the computer moves, in milliseconds.
constexpr int kCpuMoveDelayMs = 500;

// Colours. These are functions rather than global QColor objects so that
// nothing runs before main().
QColor DarkSquareColor() { return QColor(139, 90, 43); }
QColor LightSquareColor() { return QColor(240, 217, 181); }
QColor SelectedColor() { return QColor(255, 220, 0, 140); }
QColor TargetColor() { return QColor(0, 200, 0, 140); }
QColor MovableColor() { return QColor(0, 170, 0); }
QColor BlackFallbackColor() { return QColor(40, 40, 40); }
QColor RedFallbackColor() { return QColor(200, 40, 40); }
QColor CrownColor() { return QColor(255, 215, 0); }
QColor PopupDimColor() { return QColor(0, 0, 0, 130); }
QColor PopupPanelColor() { return QColor(250, 245, 230); }

// How opaque the jumped piece at `index` in the path is, `progress` hops into
// the move. It is solid until the jumper reaches the middle of its hop, then
// fades out while the jumper passes over it.
double CapturedOpacity(double progress, std::size_t index) {
    const double fade = (progress - (static_cast<double>(index) + 0.5)) * 2.0;
    return 1.0 - std::clamp(fade, 0.0, 1.0);
}

double SmoothStep(double t) { return t * t * (3.0 - 2.0 * t); }

struct SpriteGrid {
    int columns;
    int rows;
};

// Works out how the seven square frames are arranged in a sheet that is
// `width` by `height` pixels: in one row, two rows of four, three rows of
// three, four rows of two, or one column. Square frames make the sheet's
// proportions give it away.
SpriteGrid DetectGrid(int width, int height) {
    constexpr SpriteGrid kLayouts[] = {{7, 1}, {4, 2}, {3, 3}, {2, 4}, {1, 7}};
    SpriteGrid best = kLayouts[0];
    int best_error = -1;
    for (const SpriteGrid& layout : kLayouts) {
        // Frames are square when width / columns == height / rows.
        const int error = std::abs(width * layout.rows - height * layout.columns);
        if (best_error < 0 || error < best_error) {
            best = layout;
            best_error = error;
        }
    }
    return best;
}

int FrameFor(checkers::Piece piece) {
    switch (piece) {
    case checkers::Piece::kBlackMan:
        return kBlackManFrame;
    case checkers::Piece::kBlackKing:
        return kBlackKingFrame;
    case checkers::Piece::kRedMan:
        return kRedManFrame;
    case checkers::Piece::kRedKing:
        return kRedKingFrame;
    case checkers::Piece::kEmpty:
        break;
    }
    return kBlackManFrame;
}

}  // namespace

CheckersWidget::CheckersWidget(QWidget* parent)
    : QWidget(parent), sprite_sheet_(QString::fromUtf8(kSpriteSheetPath)) {
    setMinimumSize(kMinimumSide, kMinimumSide);
    if (sprite_sheet_.isNull()) {
        qWarning() << "Could not load sprite sheet" << kSpriteSheetPath
                   << "- drawing placeholder discs instead.";
    } else {
        const SpriteGrid grid =
            DetectGrid(sprite_sheet_.width(), sprite_sheet_.height());
        sprite_columns_ = grid.columns;
        sprite_rows_ = grid.rows;

        // The art's dark squares are on the other diagonal from the ones the
        // rules use, so the board is mirrored left to right to put a dark square
        // in each player's bottom-left corner.
        const int frame_width = sprite_sheet_.width() / sprite_columns_;
        const int frame_height = sprite_sheet_.height() / sprite_rows_;
        const QRect board_rect((kBoardFrame % sprite_columns_) * frame_width,
                               (kBoardFrame / sprite_columns_) * frame_height,
                               frame_width, frame_height);
        board_pixmap_ = QPixmap::fromImage(
            sprite_sheet_.copy(board_rect).toImage().mirrored(true, false));
    }

    move_animation_ = new QVariantAnimation(this);
    move_animation_->setEasingCurve(QEasingCurve::Linear);
    connect(move_animation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) {
                animation_progress_ = value.toDouble();
                update();
            });
    connect(move_animation_, &QVariantAnimation::finished, this,
            [this]() { FinishMoveAnimation(); });

    cpu_timer_ = new QTimer(this);
    cpu_timer_->setSingleShot(true);
    cpu_timer_->setInterval(kCpuMoveDelayMs);
    connect(cpu_timer_, &QTimer::timeout, this, &CheckersWidget::PlayCpuMove);
}

void CheckersWidget::SetOpponent(bool vs_cpu,
                                 checkers::Difficulty difficulty) {
    vs_cpu_ = vs_cpu;
    difficulty_ = difficulty;
    cpu_timer_->stop();
}

void CheckersWidget::ResetBoard() {
    cpu_timer_->stop();
    move_animation_->stop();
    is_animating_ = false;
    animation_progress_ = 0.0;
    ClearSelection();
    is_popup_dismissed_ = false;
    game_.Reset();
    EmitStatus();
    update();
    ScheduleCpuMove();
}

CheckersWidget::Layout CheckersWidget::ComputeLayout() const {
    const double available = std::min(width(), height());
    // With the board sprite, the frame fills the widget and the squares sit
    // inside its border.
    const double playfield_side = board_pixmap_.isNull()
                                      ? available
                                      : available * kBoardPlayfieldFraction;
    const double frame_side = playfield_side / kBoardPlayfieldFraction;
    const QPointF center(width() / 2.0, height() / 2.0);

    Layout layout;
    layout.square_side = playfield_side / checkers::Game::kBoardSize;
    layout.origin = QPointF(center.x() - playfield_side / 2.0,
                            center.y() - playfield_side / 2.0);
    layout.frame = QRectF(center.x() - frame_side / 2.0,
                          center.y() - frame_side / 2.0, frame_side, frame_side);
    return layout;
}

QPointF CheckersWidget::SquareCenter(const Layout& layout,
                                     const checkers::Position& square) const {
    return QPointF(layout.origin.x() + (square.col + 0.5) * layout.square_side,
                   layout.origin.y() + (square.row + 0.5) * layout.square_side);
}

bool CheckersWidget::FindSquareAt(const QPointF& point,
                                  checkers::Position* square) const {
    const Layout layout = ComputeLayout();
    const int col = static_cast<int>(
        std::floor((point.x() - layout.origin.x()) / layout.square_side));
    const int row = static_cast<int>(
        std::floor((point.y() - layout.origin.y()) / layout.square_side));
    if (row < 0 || row >= checkers::Game::kBoardSize || col < 0 ||
        col >= checkers::Game::kBoardSize) {
        return false;
    }
    *square = checkers::Position{row, col};
    return true;
}

void CheckersWidget::DrawBoard(QPainter* painter, const Layout& layout) const {
    if (!board_pixmap_.isNull()) {
        painter->drawPixmap(layout.frame, board_pixmap_, board_pixmap_.rect());
        return;
    }

    // Placeholder so the game is playable even without the sprite sheet.
    painter->setPen(Qt::NoPen);
    for (int row = 0; row < checkers::Game::kBoardSize; ++row) {
        for (int col = 0; col < checkers::Game::kBoardSize; ++col) {
            painter->setBrush(checkers::Game::IsDarkSquare(row, col)
                              ? DarkSquareColor()
                              : LightSquareColor());
            painter->drawRect(QRectF(layout.origin.x() + col * layout.square_side,
                                     layout.origin.y() + row * layout.square_side,
                                     layout.square_side, layout.square_side));
        }
    }
}

void CheckersWidget::DrawHighlights(QPainter* painter,
                                    const Layout& layout) const {
    // Nothing to highlight while pieces are moving or it is not the person's
    // turn.
    if (is_animating_ || game_.is_over() || IsCpuTurn()) {
        return;
    }

    const double side = layout.square_side;
    const auto square_rect = [&layout, side](const checkers::Position& square) {
        return QRectF(layout.origin.x() + square.col * side,
                      layout.origin.y() + square.row * side, side, side);
    };

    if (has_selection_) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(SelectedColor());
        painter->drawRect(square_rect(selected_));
        painter->setBrush(TargetColor());
        for (const checkers::Move& move : selected_moves_) {
            painter->drawRect(square_rect(move.path.back()));
        }
        return;
    }

    // Outline the pieces that can move, which is only those allowed by the
    // mandatory-capture rule.
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(MovableColor(), 3));
    for (const checkers::Move& move : game_.LegalMoves()) {
        painter->drawRect(square_rect(move.path.front()).adjusted(2, 2, -2, -2));
    }
}

void CheckersWidget::DrawFrame(QPainter* painter, int frame,
                               const QRectF& target) const {
    const int frame_width = sprite_sheet_.width() / sprite_columns_;
    const int frame_height = sprite_sheet_.height() / sprite_rows_;
    const QRectF source((frame % sprite_columns_) * frame_width,
                        (frame / sprite_columns_) * frame_height, frame_width,
                        frame_height);
    painter->drawPixmap(target, sprite_sheet_, source);
}

void CheckersWidget::DrawPiece(QPainter* painter, checkers::Piece piece,
                               const QPointF& center, double side,
                               double opacity) const {
    const QRectF target(center.x() - side / 2.0, center.y() - side / 2.0, side,
                        side);

    painter->save();
    painter->setOpacity(opacity);

    if (!sprite_sheet_.isNull()) {
        // The sheet has separate frames for men and kings.
        DrawFrame(painter, FrameFor(piece), target);
    } else {
        // Placeholder so the game is playable even without the sprite sheet.
        const bool is_black =
            checkers::Game::OwnerOf(piece) == checkers::Player::kBlack;
        painter->setPen(QPen(Qt::black, 2));
        painter->setBrush(is_black ? BlackFallbackColor() : RedFallbackColor());
        painter->drawEllipse(target);
        if (checkers::Game::IsKing(piece)) {
            // A gold ring marks a king.
            painter->setPen(QPen(CrownColor(), std::max(2.0, side * 0.08)));
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(target.adjusted(side * 0.2, side * 0.2,
                                                 -side * 0.2, -side * 0.2));
        }
    }
    painter->restore();
}

void CheckersWidget::DrawCrown(QPainter* painter, checkers::Player player,
                               const QRectF& target) const {
    if (!sprite_sheet_.isNull()) {
        DrawFrame(painter, player == checkers::Player::kBlack ? kBlackCrownFrame
                                                              : kRedCrownFrame,
                  target);
        return;
    }

    // Placeholder crown.
    const double x = target.x();
    const double y = target.y();
    const double w = target.width();
    const double h = target.height();
    const QPolygonF crown({QPointF(x + 0.1 * w, y + 0.8 * h),
                           QPointF(x + 0.1 * w, y + 0.3 * h),
                           QPointF(x + 0.3 * w, y + 0.55 * h),
                           QPointF(x + 0.5 * w, y + 0.2 * h),
                           QPointF(x + 0.7 * w, y + 0.55 * h),
                           QPointF(x + 0.9 * w, y + 0.3 * h),
                           QPointF(x + 0.9 * w, y + 0.8 * h)});
    painter->save();
    painter->setPen(QPen(Qt::black, 2));
    painter->setBrush(CrownColor());
    painter->drawPolygon(crown);
    painter->restore();
}

bool CheckersWidget::IsPopupVisible() const {
    return game_.is_over() && !is_animating_ && !is_popup_dismissed_;
}

void CheckersWidget::DrawGamePopup(QPainter* painter,
                                   const Layout& layout) const {
    const double board_side = layout.square_side * checkers::Game::kBoardSize;
    const QRectF board(layout.origin, QSizeF(board_side, board_side));
    painter->fillRect(board, PopupDimColor());

    const QSizeF panel_size(board_side * 0.7, board_side * 0.55);
    const QRectF panel(board.center().x() - panel_size.width() / 2.0,
                       board.center().y() - panel_size.height() / 2.0,
                       panel_size.width(), panel_size.height());
    painter->setPen(QPen(Qt::black, 2));
    painter->setBrush(PopupPanelColor());
    painter->drawRoundedRect(panel, 16, 16);

    // A win shows the winner's crown; a draw has nothing to crown.
    const bool has_winner = game_.state() == checkers::GameState::kBlackWins ||
                            game_.state() == checkers::GameState::kRedWins;
    double text_top = panel.top() + panel.height() * 0.15;
    if (has_winner) {
        const double crown_side = panel.height() * 0.5;
        const checkers::Player winner =
            game_.state() == checkers::GameState::kBlackWins
                ? checkers::Player::kBlack
                : checkers::Player::kRed;
        DrawCrown(painter, winner,
                  QRectF(panel.center().x() - crown_side / 2.0,
                         panel.top() + panel.height() * 0.08, crown_side,
                         crown_side));
        text_top = panel.top() + panel.height() * 0.6;
    }

    painter->setPen(Qt::black);
    QFont title_font = painter->font();
    title_font.setBold(true);
    title_font.setPixelSize(
        std::max(12, static_cast<int>(panel.height() * 0.14)));
    painter->setFont(title_font);
    painter->drawText(QRectF(panel.left(), text_top, panel.width(),
                             panel.height() * 0.2),
                      Qt::AlignCenter,
                      QString::fromStdString(game_.StatusText()));

    QFont hint_font = painter->font();
    hint_font.setBold(false);
    hint_font.setPixelSize(std::max(9, static_cast<int>(panel.height() * 0.07)));
    painter->setFont(hint_font);
    painter->drawText(QRectF(panel.left(), panel.bottom() - panel.height() * 0.17,
                             panel.width(), panel.height() * 0.12),
                      Qt::AlignCenter, tr("Click to close"));
}

void CheckersWidget::DrawMovingPiece(QPainter* painter,
                                     const Layout& layout) const {
    const std::vector<checkers::Position>& path = animated_move_.path;
    const int hops = static_cast<int>(path.size()) - 1;
    const int hop = std::min(static_cast<int>(animation_progress_), hops - 1);
    const double fraction = animation_progress_ - hop;
    const double eased = SmoothStep(std::clamp(fraction, 0.0, 1.0));

    const QPointF from = SquareCenter(layout, path[hop]);
    const QPointF to = SquareCenter(layout, path[hop + 1]);
    const QPointF center = from + (to - from) * eased;

    // The piece swells at the top of each hop, which reads as a jump.
    const double lift = 1.0 + kHopLift * std::sin(kPi * fraction);
    const checkers::Piece piece =
        board_before_move_.PieceAt(path.front().row, path.front().col);
    DrawPiece(painter, piece, center,
              layout.square_side * kPieceScale * lift, 1.0);
}

void CheckersWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    const Layout layout = ComputeLayout();
    DrawBoard(&painter, layout);
    DrawHighlights(&painter, layout);

    // While a move animates, show the board as it was before the move: the
    // mover is drawn separately, and jumped pieces fade out as it passes.
    const checkers::Game& shown = is_animating_ ? board_before_move_ : game_;
    const double side = layout.square_side * kPieceScale;
    for (int row = 0; row < checkers::Game::kBoardSize; ++row) {
        for (int col = 0; col < checkers::Game::kBoardSize; ++col) {
            const checkers::Piece piece = shown.PieceAt(row, col);
            if (piece == checkers::Piece::kEmpty) {
                continue;
            }

            const checkers::Position square{row, col};
            double opacity = 1.0;
            if (is_animating_) {
                if (square == animated_move_.path.front()) {
                    continue;  // Drawn by DrawMovingPiece().
                }
                const std::vector<checkers::Position>& captured =
                    animated_move_.captured;
                const auto jumped =
                    std::find(captured.begin(), captured.end(), square);
                if (jumped != captured.end()) {
                    opacity = CapturedOpacity(
                        animation_progress_,
                        static_cast<std::size_t>(jumped - captured.begin()));
                }
            }
            DrawPiece(&painter, piece, SquareCenter(layout, square), side, opacity);
        }
    }

    if (is_animating_) {
        DrawMovingPiece(&painter, layout);
    }
    if (IsPopupVisible()) {
        DrawGamePopup(&painter, layout);
    }
}

void CheckersWidget::mousePressEvent(QMouseEvent* event) {
    if (IsPopupVisible()) {
        is_popup_dismissed_ = true;  // The click only closes the pop-up.
        update();
        return;
    }
    if (is_animating_ || game_.is_over() || IsCpuTurn() ||
        event->button() != Qt::LeftButton) {
        return;
    }

    checkers::Position clicked;
    if (!FindSquareAt(QPointF(event->pos()), &clicked)) {
        ClearSelection();
        return;
    }

    // Clicking a destination of the selected piece plays that move.
    const checkers::Move* move = FindSelectedMoveTo(clicked);
    if (move != nullptr) {
        StartMoveAnimation(*move);
        return;
    }

    // Clicking a movable piece selects it; clicking the selected piece again
    // (or anything else) clears the selection.
    const bool is_selected = has_selection_ && clicked == selected_;
    std::vector<checkers::Move> moves =
        game_.MovesFrom(clicked.row, clicked.col);
    if (!is_selected && !moves.empty()) {
        SelectPiece(clicked, std::move(moves));
    } else {
        ClearSelection();
    }
}

void CheckersWidget::SelectPiece(const checkers::Position& square,
                                 std::vector<checkers::Move> moves) {
    selected_ = square;
    selected_moves_ = std::move(moves);
    has_selection_ = true;
    update();
}

void CheckersWidget::ClearSelection() {
    has_selection_ = false;
    selected_moves_.clear();
    update();
}

const checkers::Move* CheckersWidget::FindSelectedMoveTo(
    const checkers::Position& square) const {
    if (!has_selection_) {
        return nullptr;
    }
    for (const checkers::Move& move : selected_moves_) {
        if (move.path.back() == square) {
            return &move;
        }
    }
    return nullptr;
}

void CheckersWidget::StartMoveAnimation(checkers::Move move) {
    const checkers::Game before_move = game_;
    if (!game_.PlayMove(move)) {
        ClearSelection();
        return;
    }

    // The game now holds the finished move; the widget keeps drawing the old
    // board until the animation ends.
    board_before_move_ = before_move;
    animated_move_ = std::move(move);
    ClearSelection();
    is_animating_ = true;
    animation_progress_ = 0.0;

    const int hops = static_cast<int>(animated_move_.path.size()) - 1;
    move_animation_->setStartValue(0.0);
    move_animation_->setEndValue(static_cast<double>(hops));
    move_animation_->setDuration(hops * kHopDurationMs);
    move_animation_->start();
    update();
}

void CheckersWidget::FinishMoveAnimation() {
    is_animating_ = false;
    animation_progress_ = 0.0;
    EmitStatus();
    update();
    ScheduleCpuMove();
}

void CheckersWidget::EmitStatus() {
    emit StatusChanged(QString::fromStdString(game_.StatusText()));
}

bool CheckersWidget::IsCpuTurn() const {
    return vs_cpu_ && !game_.is_over() && game_.current_player() == kCpuPlayer;
}

void CheckersWidget::ScheduleCpuMove() {
    if (IsCpuTurn()) {
        cpu_timer_->start();
    }
}

void CheckersWidget::PlayCpuMove() {
    if (!IsCpuTurn() || is_animating_) {
        return;
    }

    const std::optional<checkers::Move> move =
        checkers::ChooseMove(game_, difficulty_, &random_engine_);
    if (!move.has_value()) {
        return;
    }
    StartMoveAnimation(*move);
}