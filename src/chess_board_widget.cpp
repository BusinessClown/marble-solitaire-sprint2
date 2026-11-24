#include "chess_board_widget.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <QAction>
#include <QColor>
#include <QCursor>
#include <QEasingCurve>
#include <QFont>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QTimer>
#include <QVariant>
#include <QVariantAnimation>

namespace {

// Smallest size at which the board and both stacks still read clearly.
constexpr int kMinimumWidth = 420;
constexpr int kMinimumHeight = 320;

// Sizes in square units (1.0 is the side of one board square). Each stack of
// captured pieces sits in a strip of kTrayWidth beside the board, separated
// from it by kTrayGap. The stacks are small enough for the 15 pieces a side
// can lose to fit along the board's height.
constexpr double kTrayWidth = 0.8;
constexpr double kTrayGap = 0.2;
constexpr double kCapturedSide = 0.55;   // Size of a resting captured piece.
constexpr double kCapturedPitch = 0.5;   // Spacing along a stack.
constexpr double kPieceScale = 0.85;     // Glyph size relative to a square.

// Animation timings, in milliseconds.
constexpr int kSlideDurationMs = 300;
constexpr int kExitDurationMs = 400;
constexpr int kComputerDelayMs = 350;

// Piece glyphs are rendered once from a font at this pixel size and then
// scaled to fit. The array is indexed by chess::PieceType; the Unicode chess
// symbols are U+265A (king) to U+265F (pawn), filled style.
constexpr double kGlyphEmPixels = 100.0;
constexpr double kGlyphOutlineWidth = 3.0;  // In glyph units.
constexpr unsigned short kGlyphCodePoints[] = {
    0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A};
constexpr int kTextPresentationSelector = 0xFE0E;  // Not the emoji style.

// Colors, as 0xAARRGGBB.
constexpr QRgb kLightSquareRgb = 0xFFF0D9B5;
constexpr QRgb kDarkSquareRgb = 0xFFB58863;
constexpr QRgb kWhitePieceFillRgb = 0xFFFAFAFA;
constexpr QRgb kWhitePieceOutlineRgb = 0xFF202020;
constexpr QRgb kBlackPieceFillRgb = 0xFF2B2B2B;
constexpr QRgb kBlackPieceOutlineRgb = 0xFFE6E6E6;

struct PromotionChoice {
    const char* label;
    chess::PieceType type;
};

constexpr PromotionChoice kPromotionChoices[] = {
    {"Queen", chess::PieceType::kQueen},
    {"Rook", chess::PieceType::kRook},
    {"Bishop", chess::PieceType::kBishop},
    {"Knight", chess::PieceType::kKnight},
    };

QPointF Lerp(const QPointF& from, const QPointF& to, double t) {
    return from + (to - from) * t;
}

double Ease(double t) {
    const QEasingCurve curve(QEasingCurve::InOutQuad);
    return curve.valueForProgress(t);
}

QColor WithAlpha(QRgb rgb, int alpha) {
    QColor color(rgb);
    color.setAlpha(alpha);
    return color;
}

}  // namespace

ChessBoardWidget::ChessBoardWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(kMinimumWidth, kMinimumHeight);
    BuildGlyphPaths();

    move_animation_ = new QVariantAnimation(this);
    move_animation_->setStartValue(0.0);
    move_animation_->setEndValue(1.0);
    connect(move_animation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) {
                UpdateAnimationProgress(value.toDouble());
            });
    connect(move_animation_, &QVariantAnimation::finished, this,
            [this]() { FinishMoveAnimation(); });

    computer_timer_ = new QTimer(this);
    computer_timer_->setSingleShot(true);
    computer_timer_->setInterval(kComputerDelayMs);
    connect(computer_timer_, &QTimer::timeout, this,
            [this]() { PlayComputerMove(); });
}

void ChessBoardWidget::BuildGlyphPaths() {
    QFont font;
    font.setPixelSize(static_cast<int>(kGlyphEmPixels));
    for (std::size_t i = 1; i < glyph_paths_.size(); ++i) {
        const QString text = QString(QChar(kGlyphCodePoints[i])) +
                             QChar(kTextPresentationSelector);
        QPainterPath path;
        path.addText(0.0, 0.0, font, text);
        path.translate(-path.boundingRect().center());
        glyph_paths_[i] = path;
    }
}

void ChessBoardWidget::StartGame(const ChessSettings& settings) {
    settings_ = settings;

    // Clear the flag first: stopping the animation may emit finished().
    is_animating_ = false;
    move_animation_->stop();
    computer_timer_->stop();
    slide_progress_ = 0.0;
    exit_progress_ = 0.0;

    flipped_ = settings.vs_computer &&
               settings.human_color == chess::Color::kBlack;
    game_.Reset();
    has_last_move_ = false;
    ClearSelection();
    EmitStatus();
    update();
    ScheduleComputerMove();
}

bool ChessBoardWidget::IsComputerTurn() const {
    return settings_.vs_computer &&
           game_.side_to_move() != settings_.human_color;
}

bool ChessBoardWidget::IsHumanTurn() const { return !IsComputerTurn(); }

ChessBoardWidget::Layout ChessBoardWidget::ComputeLayout() const {
    const double board_units = chess::Game::kBoardSize;
    const double tray_units = kTrayGap + kTrayWidth;
    const double total_width = board_units + 2.0 * tray_units;

    Layout layout;
    layout.square_side = std::min(width() / total_width, height() / board_units);
    const double left =
        (width() - total_width * layout.square_side) / 2.0 +
        tray_units * layout.square_side;
    const double top = (height() - board_units * layout.square_side) / 2.0;
    layout.origin = QPointF(left, top);
    return layout;
}

QRectF ChessBoardWidget::SquareRect(const Layout& layout, int row,
                                    int col) const {
    const QPointF center = SquareCenter(layout, row, col);
    const double half = layout.square_side / 2.0;
    return QRectF(center.x() - half, center.y() - half, layout.square_side,
                  layout.square_side);
}

QPointF ChessBoardWidget::SquareCenter(const Layout& layout, int row,
                                       int col) const {
    const int last = chess::Game::kBoardSize - 1;
    const int display_row = flipped_ ? last - row : row;
    const int display_col = flipped_ ? last - col : col;
    return QPointF(
        layout.origin.x() + (display_col + 0.5) * layout.square_side,
        layout.origin.y() + (display_row + 0.5) * layout.square_side);
}

QPointF ChessBoardWidget::CapturedSlotCenter(const Layout& layout,
                                             chess::Color color,
                                             int index) const {
    const double board_units = chess::Game::kBoardSize;
    const double side = layout.square_side;
    const double tray_center = kTrayGap + kTrayWidth / 2.0;
    const double x = color == chess::Color::kWhite
                         ? layout.origin.x() - tray_center * side
                         : layout.origin.x() + (board_units + tray_center) * side;

    // Each stack grows from the edge of the board nearest its owner's side.
    const bool from_bottom = (color == chess::Color::kWhite) != flipped_;
    const double offset = kCapturedSide / 2.0 + index * kCapturedPitch;
    const double y = from_bottom
                         ? layout.origin.y() + (board_units - offset) * side
                         : layout.origin.y() + offset * side;
    return QPointF(x, y);
}

bool ChessBoardWidget::FindSquareAt(const QPointF& point,
                                    chess::Square* square) const {
    const Layout layout = ComputeLayout();
    const int size = chess::Game::kBoardSize;
    const double x = (point.x() - layout.origin.x()) / layout.square_side;
    const double y = (point.y() - layout.origin.y()) / layout.square_side;
    if (x < 0.0 || y < 0.0 || x >= size || y >= size) {
        return false;
    }
    const int display_col = static_cast<int>(x);
    const int display_row = static_cast<int>(y);
    square->row = flipped_ ? size - 1 - display_row : display_row;
    square->col = flipped_ ? size - 1 - display_col : display_col;
    return true;
}

bool ChessBoardWidget::IsCaptureMove(const chess::Move& move) const {
    if (game_.PieceAt(move.to.row, move.to.col).type !=
        chess::PieceType::kNone) {
        return true;
    }
    // A pawn changing column onto an empty square captures en passant.
    return game_.PieceAt(move.from.row, move.from.col).type ==
               chess::PieceType::kPawn &&
           move.from.col != move.to.col;
}

bool ChessBoardWidget::IsHiddenDuringAnimation(int row, int col) const {
    if (!is_animating_) {
        return false;
    }
    const chess::Square square{row, col};
    return square == animated_.move.to ||
           (animated_.is_castling && square == animated_.rook_to);
}

void ChessBoardWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const Layout layout = ComputeLayout();
    DrawBoard(&painter, layout);
    DrawHighlights(&painter, layout);
    DrawPieces(&painter, layout);
    DrawCapturedPieces(&painter, layout);
    DrawAnimatedPieces(&painter, layout);
}

void ChessBoardWidget::DrawBoard(QPainter* painter,
                                 const Layout& layout) const {
    const int size = chess::Game::kBoardSize;
    QFont label_font = painter->font();
    label_font.setPixelSize(
        std::max(8, static_cast<int>(layout.square_side * 0.18)));
    painter->setFont(label_font);

    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            const bool is_light = (row + col) % 2 == 0;
            const QRectF rect = SquareRect(layout, row, col);
            painter->fillRect(rect, QColor(is_light ? kLightSquareRgb
                                                    : kDarkSquareRgb));

            // Rank numbers down the left edge and file letters along the bottom,
            // in the color of the opposite kind of square.
            painter->setPen(QColor(is_light ? kDarkSquareRgb : kLightSquareRgb));
            const int display_row = flipped_ ? size - 1 - row : row;
            const int display_col = flipped_ ? size - 1 - col : col;
            if (display_col == 0) {
                painter->drawText(rect.adjusted(3, 2, 0, 0),
                                  Qt::AlignTop | Qt::AlignLeft,
                                  QString::number(size - row));
            }
            if (display_row == size - 1) {
                const QString file(QChar(static_cast<ushort>('a' + col)));
                painter->drawText(rect.adjusted(0, 0, -3, -2),
                                  Qt::AlignBottom | Qt::AlignRight, file);
            }
        }
    }
}

void ChessBoardWidget::DrawHighlights(QPainter* painter,
                                      const Layout& layout) const {
    if (has_last_move_) {
        const QColor tint = WithAlpha(0xFFFFEB3B, 110);
        painter->fillRect(SquareRect(layout, last_move_.from.row,
                                     last_move_.from.col), tint);
        painter->fillRect(SquareRect(layout, last_move_.to.row,
                                     last_move_.to.col), tint);
    }

    // Mark a king in check.
    const chess::Color side = game_.side_to_move();
    if (!is_animating_ && game_.IsInCheck(side)) {
        for (int row = 0; row < chess::Game::kBoardSize; ++row) {
            for (int col = 0; col < chess::Game::kBoardSize; ++col) {
                const chess::Piece piece = game_.PieceAt(row, col);
                if (piece.type == chess::PieceType::kKing && piece.color == side) {
                    painter->fillRect(SquareRect(layout, row, col),
                                      WithAlpha(0xFFE53935, 150));
                }
            }
        }
    }

    if (!has_selection_) {
        return;
    }
    painter->fillRect(SquareRect(layout, selected_.row, selected_.col),
                      WithAlpha(0xFF43A047, 130));

    for (const chess::Move& move : selected_moves_) {
        // A promotion appears once per piece; mark its square only once.
        if (move.promotion != chess::PieceType::kNone &&
            move.promotion != chess::PieceType::kQueen) {
            continue;
        }
        const QPointF center = SquareCenter(layout, move.to.row, move.to.col);
        const double side = layout.square_side;
        if (IsCaptureMove(move)) {
            painter->setPen(QPen(WithAlpha(0xFF43A047, 200), side * 0.08));
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(center, side * 0.42, side * 0.42);
        } else {
            painter->setPen(Qt::NoPen);
            painter->setBrush(WithAlpha(0xFF43A047, 170));
            painter->drawEllipse(center, side * 0.14, side * 0.14);
        }
    }
}

void ChessBoardWidget::DrawPieces(QPainter* painter,
                                  const Layout& layout) const {
    for (int row = 0; row < chess::Game::kBoardSize; ++row) {
        for (int col = 0; col < chess::Game::kBoardSize; ++col) {
            if (IsHiddenDuringAnimation(row, col)) {
                continue;
            }
            DrawPiece(painter, game_.PieceAt(row, col),
                      SquareCenter(layout, row, col), layout.square_side);
        }
    }
}

void ChessBoardWidget::DrawCapturedPieces(QPainter* painter,
                                          const Layout& layout) const {
    const double side = kCapturedSide * layout.square_side;
    for (const chess::Color color :
         {chess::Color::kWhite, chess::Color::kBlack}) {
        // The newest capture is still travelling while a capturing move animates.
        int resting = game_.CapturedCount(color);
        if (is_animating_ && animated_.captured.type != chess::PieceType::kNone &&
            animated_.captured.color == color) {
            --resting;
        }
        for (int i = 0; i < resting; ++i) {
            DrawPiece(painter, chess::Piece{game_.CapturedAt(color, i), color},
                      CapturedSlotCenter(layout, color, i), side);
        }
    }
}

void ChessBoardWidget::DrawAnimatedPieces(QPainter* painter,
                                          const Layout& layout) const {
    if (!is_animating_) {
        return;
    }
    const double side = layout.square_side;

    // The captured piece waits where it was while the capturer slides in, then
    // shrinks as it slides out to its stack. It is drawn first so the capturer
    // passes over it.
    if (animated_.captured.type != chess::PieceType::kNone) {
        const QPointF from = SquareCenter(layout, animated_.captured_square.row,
                                          animated_.captured_square.col);
        const int slot_index = game_.CapturedCount(animated_.captured.color) - 1;
        const QPointF slot =
            CapturedSlotCenter(layout, animated_.captured.color, slot_index);
        const double captured_side =
            side + (kCapturedSide * side - side) * exit_progress_;
        DrawPiece(painter, animated_.captured, Lerp(from, slot, exit_progress_),
                  captured_side);
    }

    if (animated_.is_castling) {
        const QPointF rook_from = SquareCenter(layout, animated_.rook_from.row,
                                               animated_.rook_from.col);
        const QPointF rook_to =
            SquareCenter(layout, animated_.rook_to.row, animated_.rook_to.col);
        DrawPiece(painter, chess::Piece{chess::PieceType::kRook,
                                        animated_.moved.color},
                  Lerp(rook_from, rook_to, slide_progress_), side);
    }

    // A promoting pawn becomes its new piece once it has landed.
    chess::Piece mover = animated_.moved;
    if (slide_progress_ >= 1.0 &&
        animated_.move.promotion != chess::PieceType::kNone) {
        mover.type = animated_.move.promotion;
    }
    const QPointF from = SquareCenter(layout, animated_.move.from.row,
                                      animated_.move.from.col);
    const QPointF to =
        SquareCenter(layout, animated_.move.to.row, animated_.move.to.col);
    DrawPiece(painter, mover, Lerp(from, to, slide_progress_), side);
}

void ChessBoardWidget::DrawPiece(QPainter* painter, const chess::Piece& piece,
                                 const QPointF& center, double side) const {
    if (piece.type == chess::PieceType::kNone) {
        return;
    }
    const bool is_white = piece.color == chess::Color::kWhite;
    const QPainterPath& path = glyph_paths_[static_cast<std::size_t>(piece.type)];
    const double scale = side * kPieceScale / kGlyphEmPixels;

    painter->save();
    painter->translate(center);
    painter->scale(scale, scale);
    painter->setPen(QPen(QColor(is_white ? kWhitePieceOutlineRgb
                                         : kBlackPieceOutlineRgb),
                         kGlyphOutlineWidth, Qt::SolidLine, Qt::RoundCap,
                         Qt::RoundJoin));
    painter->setBrush(QColor(is_white ? kWhitePieceFillRgb
                                      : kBlackPieceFillRgb));
    painter->drawPath(path);
    painter->restore();
}

void ChessBoardWidget::mousePressEvent(QMouseEvent* event) {
    if (is_animating_ || !IsHumanTurn() || game_.IsOver() ||
        event->button() != Qt::LeftButton) {
        return;
    }

    chess::Square clicked;
    if (!FindSquareAt(QPointF(event->pos()), &clicked)) {
        ClearSelection();
        return;
    }

    // Clicking a destination plays that move.
    std::vector<chess::Move> candidates;
    for (const chess::Move& move : selected_moves_) {
        if (move.to == clicked) {
            candidates.push_back(move);
        }
    }
    if (!candidates.empty()) {
        PlayHumanMove(candidates);
        return;
    }

    // Clicking one of the mover's pieces selects it; clicking the selected
    // piece again, or anything else, clears the selection.
    const chess::Piece piece = game_.PieceAt(clicked.row, clicked.col);
    const bool is_own_piece = piece.type != chess::PieceType::kNone &&
                              piece.color == game_.side_to_move();
    const bool is_selected = has_selection_ && clicked == selected_;
    if (is_own_piece && !is_selected) {
        SelectSquare(clicked);
    } else {
        ClearSelection();
    }
}

void ChessBoardWidget::SelectSquare(const chess::Square& square) {
    selected_ = square;
    selected_moves_ = game_.LegalMovesFrom(square.row, square.col);
    has_selection_ = true;
    update();
}

void ChessBoardWidget::ClearSelection() {
    has_selection_ = false;
    selected_moves_.clear();
    update();
}

void ChessBoardWidget::PlayHumanMove(
    const std::vector<chess::Move>& candidates) {
    if (candidates.size() == 1) {
        StartMoveAnimation(candidates.front());
        return;
    }

    // More than one candidate means a promotion: ask which piece to become.
    QMenu menu(this);
    std::vector<QAction*> actions;
    for (const PromotionChoice& choice : kPromotionChoices) {
        actions.push_back(menu.addAction(tr(choice.label)));
    }
    const QAction* chosen = menu.exec(QCursor::pos());
    for (std::size_t i = 0; i < actions.size(); ++i) {
        if (actions[i] != chosen) {
            continue;
        }
        for (const chess::Move& move : candidates) {
            if (move.promotion == kPromotionChoices[i].type) {
                StartMoveAnimation(move);
                return;
            }
        }
    }
    // The menu was dismissed; keep the selection so the person can try again.
}

void ChessBoardWidget::StartMoveAnimation(const chess::Move& move) {
    const std::optional<chess::MoveResult> result = game_.PlayMove(move);
    if (!result.has_value()) {
        ClearSelection();
        return;
    }

    // The game already holds the new position, which is what is drawn under
    // the moving pieces; see IsHiddenDuringAnimation().
    animated_ = *result;
    last_move_ = move;
    has_last_move_ = true;
    ClearSelection();

    const bool has_capture = result->captured.type != chess::PieceType::kNone;
    animation_duration_ms_ =
        kSlideDurationMs + (has_capture ? kExitDurationMs : 0);
    is_animating_ = true;
    slide_progress_ = 0.0;
    exit_progress_ = 0.0;
    move_animation_->setDuration(static_cast<int>(animation_duration_ms_));
    move_animation_->start();
    update();
}

void ChessBoardWidget::UpdateAnimationProgress(double value) {
    const double elapsed_ms = value * animation_duration_ms_;
    slide_progress_ =
        Ease(std::clamp(elapsed_ms / kSlideDurationMs, 0.0, 1.0));
    exit_progress_ = Ease(
        std::clamp((elapsed_ms - kSlideDurationMs) / kExitDurationMs, 0.0, 1.0));
    update();
}

void ChessBoardWidget::FinishMoveAnimation() {
    if (!is_animating_) {
        return;  // The animation was stopped by StartGame().
    }
    is_animating_ = false;
    slide_progress_ = 0.0;
    exit_progress_ = 0.0;
    update();

    EmitStatus();
    if (game_.IsOver()) {
        emit GameOver(game_.Status());
        return;
    }
    ScheduleComputerMove();
}

void ChessBoardWidget::ScheduleComputerMove() {
    if (!IsComputerTurn() || game_.IsOver()) {
        return;
    }
    emit StatusChanged(tr("Computer is thinking..."));
    computer_timer_->start();
}

void ChessBoardWidget::PlayComputerMove() {
    if (is_animating_ || !IsComputerTurn() || game_.IsOver()) {
        return;
    }
    const std::optional<chess::Move> move =
        chess::ChooseMove(game_, settings_.difficulty, &random_generator_);
    if (move.has_value()) {
        StartMoveAnimation(*move);
    }
}

void ChessBoardWidget::EmitStatus() {
    emit StatusChanged(QString::fromStdString(game_.StatusText()));
}