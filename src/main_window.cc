#include "main_window.h"

#include <QAbstractAnimation>
#include <QAbstractButton>
#include <QButtonGroup>
#include <QDebug>
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSequentialAnimationGroup>
#include <QShowEvent>
#include <QSize>
#include <QStackedWidget>
#include <QString>
#include <QToolButton>
#include <QVBoxLayout>
#include <cstddef>
#include <QAbstractButton>
#include <filesystem>
#include <optional>
#include <string>
#include <QCheckBox>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStringList>

#include "checkable_combo_box.h"
#include "checkers_ai.h"
#include "checkers_widget.h"
#include "marble_board_widget.h"
#include "marble_game.h"
#include "tic_tac_toe_ai.h"
#include "tic_tac_toe_widget.h"
#include "chess_ai.h"
#include "chess_board_widget.h"

namespace {

// One selectable tile on a setup page.
struct TileOption {
    const char* icon_path;
    const char* label;
    int id;
};

// Keeps the result labels' space reserved while they are empty, so the board
// does not resize when a game ends.
constexpr int kResultLabelMinimumHeight = 30;

// Board shapes the player can choose. The icons are Qt resources; add the
// PNG files to a .qrc file with the prefix "/assets" so that they are
// compiled into the binary and work on any machine.
constexpr TileOption kBoardOptions[] = {
    {":/assets/french.png", "French", 0},
    {":/assets/jcwiegleb.png", "J.C. Wiegleb", 1},
    {":/assets/asymmetrical.png", "Asymmetrical", 2},
    {":/assets/english.png", "English", 3},
    {":/assets/diamond.png", "Diamond", 4},
    {":/assets/triangle.png", "Triangle", 5},
    };

// Where the single empty hole starts.
constexpr TileOption kStartPositionOptions[] = {
    {nullptr, "Standard", 0},
    {nullptr, "Random", 1},
    };

// How many times larger the board is than its standard form. The ids are the
// multipliers; see marble::BoardScale in marble_game.h.
constexpr TileOption kScaleOptions[] = {
    {nullptr, "Standard", 1},
    {nullptr, "2x", 2},
    {nullptr, "3x", 3},
    };

// Who the person plays against.
constexpr TileOption kChessOpponentOptions[] = {
    {nullptr, "2 Players", 0},
    {nullptr, "vs Computer", 1},
    };

// See chess::Difficulty in chess_ai.h.
constexpr TileOption kChessDifficultyOptions[] = {
    {nullptr, "Easy", 0},
    {nullptr, "Normal", 1},
    {nullptr, "Hard", 2},
    };

// See chess::Color in chess_game.h. Only used against the computer.
constexpr TileOption kChessSideOptions[] = {
    {nullptr, "White", 0},
    {nullptr, "Black", 1},
    };

// Whether the computer plays marble solitaire. The ids are the
// marble::AutoPlayMode values; see marble_game.h.
constexpr TileOption kAutoPlayOptions[] = {
    {nullptr, "Off", 0},
    {nullptr, "Random", 1},
    {nullptr, "Win", 2},
    };

// Id of the "vs CPU" tile in kOpponentOptions.
constexpr int kVsCpuId = 1;

// Who the tic-tac-toe player faces.
constexpr TileOption kOpponentOptions[] = {
    {nullptr, "2 Player", 0},
    {nullptr, "vs CPU", kVsCpuId},
    };

// How well the computer plays tic-tac-toe and checkers. The ids are the
// tictactoe::Difficulty and checkers::Difficulty values, which are the same;
// see tic_tac_toe_ai.h and checkers_ai.h.
constexpr TileOption kDifficultyOptions[] = {
    {nullptr, "Easy", 0},
    {nullptr, "Normal", 1},
    {nullptr, "Hard", 2},
    };

constexpr int kWindowWidth = 450;
constexpr int kWindowHeight = 650;
constexpr int kBoardIconSide = 128;
constexpr int kNoIcon = 0;  // Icon size for text-only tiles.

// Intro animation timings, in milliseconds.
constexpr int kIntroFadeDurationMs = 500;
constexpr int kIntroStaggerMs = 150;

// Continuous "breathing" animation on the greeting decoration.
constexpr int kGreetingPulseDurationMs = 1600;
constexpr double kGreetingPulseMinOpacity = 0.55;

constexpr char kGreetingLabelStyleSheet[] =
    "font-size: 20px; font-weight: bold; color: #2b6cb0;";
constexpr char kGreetingDecorationStyleSheet[] = "font-size: 32px;";

constexpr char kTileStyleSheet[] =
    "QToolButton { border: 2px solid transparent; border-radius: 8px;"
    " padding: 6px; }"
    "QToolButton:checked { border: 2px solid #3399ff;"
    " background:transparent; }";

// Builds one checkable tile and registers it with `group`. A null
// `option.icon_path` produces a text-only tile and `icon_side` is ignored.
QToolButton* CreateTile(const TileOption& option, int icon_side,
                        QButtonGroup* group, QWidget* parent) {
    QToolButton* button = new QToolButton(parent);
    button->setCheckable(true);
    button->setText(QString::fromUtf8(option.label));
    button->setAutoRaise(true);
    button->setStyleSheet(QString::fromUtf8(kTileStyleSheet));

    if (option.icon_path != nullptr) {
        button->setIcon(QIcon(QString::fromUtf8(option.icon_path)));
        button->setIconSize(QSize(icon_side, icon_side));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    } else {
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    }

    group->addButton(button, option.id);
    return button;
}

// Adds a caption and a row of exclusive tiles to `layout`, with the tile
// whose id is `default_id` checked. Returns the group that owns the tiles.
template <std::size_t N>
QButtonGroup* AddTileRow(QVBoxLayout* layout, QWidget* page,
                         const QString& caption,
                         const TileOption (&options)[N], int default_id) {
    QLabel* label = new QLabel(caption, page);
    label->setAlignment(Qt::AlignCenter);

    QButtonGroup* group = new QButtonGroup(page);
    group->setExclusive(true);

    QHBoxLayout* row = new QHBoxLayout;
    for (const TileOption& option : options) {
        row->addWidget(CreateTile(option, kNoIcon, group, page));
    }
    group->button(default_id)->setChecked(true);

    layout->addWidget(label);
    layout->addLayout(row);
    return group;
}

// The tiles that choose a game's opponent. The pointers are owned by the page
// they were created on.
struct OpponentControls {
    QButtonGroup* opponent_group = nullptr;
    QButtonGroup* difficulty_group = nullptr;
    QWidget* difficulty_container = nullptr;
};

// Adds the "2 Player" / "vs CPU" tiles to `layout` and, below them, the
// difficulty tiles, which are shown only while "vs CPU" is chosen.
// `cpu_note` says who plays which side.
OpponentControls AddOpponentControls(QWidget* page, QVBoxLayout* layout,
                                     const QString& cpu_note) {
    OpponentControls controls;

    QLabel* opponent_label = new QLabel(QObject::tr("Opponent:"), page);
    opponent_label->setAlignment(Qt::AlignCenter);

    controls.opponent_group = new QButtonGroup(page);
    controls.opponent_group->setExclusive(true);

    QHBoxLayout* opponent_layout = new QHBoxLayout;
    for (const TileOption& option : kOpponentOptions) {
        opponent_layout->addWidget(
            CreateTile(option, kNoIcon, controls.opponent_group, page));
    }
    controls.opponent_group->button(0)->setChecked(true);

    // Difficulty only matters against the CPU, so its controls live in a
    // container that is shown only while "vs CPU" is chosen.
    controls.difficulty_container = new QWidget(page);
    QVBoxLayout* difficulty_layout =
        new QVBoxLayout(controls.difficulty_container);
    difficulty_layout->setContentsMargins(0, 0, 0, 0);

    QLabel* note_label = new QLabel(cpu_note, controls.difficulty_container);
    note_label->setAlignment(Qt::AlignCenter);

    QLabel* difficulty_label =
        new QLabel(QObject::tr("CPU difficulty:"), controls.difficulty_container);
    difficulty_label->setAlignment(Qt::AlignCenter);

    controls.difficulty_group = new QButtonGroup(page);
    controls.difficulty_group->setExclusive(true);

    QHBoxLayout* difficulty_tiles = new QHBoxLayout;
    for (const TileOption& option : kDifficultyOptions) {
        difficulty_tiles->addWidget(CreateTile(option, kNoIcon,
                                               controls.difficulty_group,
                                               controls.difficulty_container));
    }
    controls.difficulty_group->button(1)->setChecked(true);

    difficulty_layout->addWidget(note_label);
    difficulty_layout->addWidget(difficulty_label);
    difficulty_layout->addLayout(difficulty_tiles);
    controls.difficulty_container->setVisible(false);

    QObject::connect(controls.opponent_group->button(kVsCpuId),
                     &QAbstractButton::toggled, controls.difficulty_container,
                     &QWidget::setVisible);

    layout->addWidget(opponent_label);
    layout->addLayout(opponent_layout);
    layout->addWidget(controls.difficulty_container);
    return controls;
}

// Gives `widget` its own QGraphicsOpacityEffect pinned to fully transparent.
// Called at page-construction time so nothing flashes at full opacity
// before the intro animation gets a chance to run.
void AttachHiddenOpacityEffect(QWidget* widget) {
    auto* effect = new QGraphicsOpacityEffect(widget);
    effect->setOpacity(0.0);
    widget->setGraphicsEffect(effect);
}

// Builds a fade-in animation for `widget`, delayed by `delay_ms` before it
// starts. `widget` must already carry a QGraphicsOpacityEffect, e.g. from
// AttachHiddenOpacityEffect(). The returned animation is unparented; the
// caller is expected to hand it to a QAnimationGroup, which takes
// ownership of it.
QAbstractAnimation* BuildFadeInAnimation(QWidget* widget, int delay_ms) {
    auto* effect =
        qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect());
    Q_ASSERT(effect != nullptr);

    auto* fade = new QPropertyAnimation(effect, "opacity");
    fade->setDuration(kIntroFadeDurationMs);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);

    auto* sequence = new QSequentialAnimationGroup;
    sequence->addPause(delay_ms);
    sequence->addAnimation(fade);
    return sequence;
}

std::filesystem::path MarbleRecordingDirectory() {
    const QString base =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return std::filesystem::u8path(
        QDir(base).filePath("marble_recordings").toStdString());
}
}  // namespace

MainWindow::MainWindow(QWidget* parent): QMainWindow(parent), marble_recordings_(MarbleRecordingDirectory()) {
    setWindowTitle(tr("Fun Fun Games"));
    resize(kWindowWidth, kWindowHeight);

    stacked_widget_ = new QStackedWidget(this);
    setCentralWidget(stacked_widget_);

    // The order of these calls must match the values of Page.
    stacked_widget_->addWidget(CreateMainPage());
    stacked_widget_->addWidget(CreateChooseFirstPlayerPage());
    stacked_widget_->addWidget(CreateTicTacToePage());
    stacked_widget_->addWidget(CreateMarbleBoardPage());
    stacked_widget_->addWidget(CreateMarbleGamePage());
    stacked_widget_->addWidget(CreateCheckersSetupPage());
    stacked_widget_->addWidget(CreateCheckersPage());
    stacked_widget_->addWidget(CreateChessSetupPage());
    stacked_widget_->addWidget(CreateChessGamePage());
     stacked_widget_->addWidget(CreateMarbleReplayPage());  // Page 9.

    ShowPage(Page::kMain);

    qDebug() << "MainWindow constructed. Qt version:" << qVersion();
}

MainWindow::~MainWindow() = default;

QWidget* MainWindow::CreateMainPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    greeting_decoration_label_ = new QLabel(tr("🎲 🎮 ✨"), page);
    greeting_decoration_label_->setAlignment(Qt::AlignCenter);
    greeting_decoration_label_->setStyleSheet(
        QString::fromUtf8(kGreetingDecorationStyleSheet));

    greeting_label_ = new QLabel(tr("Welcome to Fun Fun Games!"), page);
    greeting_label_->setAlignment(Qt::AlignCenter);
    greeting_label_->setStyleSheet(QString::fromUtf8(kGreetingLabelStyleSheet));

    play_tic_tac_toe_button_ = new QPushButton(tr("Play Tic-Tac-Toe"), page);
    play_tic_tac_toe_button_->setStyleSheet("font-size: 14px; padding: 8px;");

    play_marble_button_ =
        new QPushButton(tr("Start Marble Solitaire Game"), page);
    play_marble_button_->setStyleSheet("font-size: 14px; padding: 8px;");

    play_checkers_button_ = new QPushButton(tr("Play Checkers"), page);
    play_checkers_button_->setStyleSheet("font-size: 14px; padding: 8px;");

    play_chess_button_ = new QPushButton(tr("Play Chess"), page);
    play_chess_button_->setStyleSheet("font-size: 14px; padding: 8px;");

    // Each of these starts fully transparent; PlayIntroAnimation() fades
    // them in once the window is first shown.
    AttachHiddenOpacityEffect(greeting_decoration_label_);
    AttachHiddenOpacityEffect(greeting_label_);
    AttachHiddenOpacityEffect(play_tic_tac_toe_button_);
    AttachHiddenOpacityEffect(play_marble_button_);
    AttachHiddenOpacityEffect(play_checkers_button_);
    AttachHiddenOpacityEffect(play_chess_button_);

    layout->addStretch();
    layout->addWidget(greeting_decoration_label_);
    layout->addWidget(greeting_label_);
    layout->addSpacing(20);
    layout->addWidget(play_tic_tac_toe_button_);
    layout->addWidget(play_marble_button_);
    layout->addWidget(play_checkers_button_);
    layout->addWidget(play_chess_button_);

    connect(play_tic_tac_toe_button_, &QPushButton::clicked, this,
            &MainWindow::ShowChooseFirstPlayerPage);
    connect(play_marble_button_, &QPushButton::clicked, this,
            &MainWindow::ShowMarbleBoardPage);
    connect(play_checkers_button_, &QPushButton::clicked, this,
            &MainWindow::ShowCheckersSetupPage);
    connect(play_chess_button_, &QPushButton::clicked, this,
            &MainWindow::ShowChessSetupPage);

    return page;
}

QWidget* MainWindow::CreateChooseFirstPlayerPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Who goes first?"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");

    choose_x_button_ = new QPushButton(tr("X goes first"), page);
    choose_o_button_ = new QPushButton(tr("O goes first"), page);
    choose_x_button_->setStyleSheet("font-size: 16px; padding: 12px;");
    choose_o_button_->setStyleSheet("font-size: 16px; padding: 12px;");

    // The stretches above and below centre the content vertically.
    layout->addStretch();
    layout->addWidget(title);
    layout->addSpacing(20);
    const OpponentControls controls = AddOpponentControls(
        page, layout, tr("You play X. The CPU plays O."));
    opponent_group_ = controls.opponent_group;
    difficulty_group_ = controls.difficulty_group;
    difficulty_container_ = controls.difficulty_container;
    layout->addSpacing(20);
    layout->addWidget(choose_x_button_);
    layout->addWidget(choose_o_button_);
    layout->addStretch();

    connect(choose_x_button_, &QPushButton::clicked, this,
            &MainWindow::StartGameWithX);
    connect(choose_o_button_, &QPushButton::clicked, this,
            &MainWindow::StartGameWithO);

    return page;
}

QWidget* MainWindow::CreateTicTacToePage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Tic-Tac-Toe"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");

    tic_tac_toe_ = new TicTacToeWidget(page);

    game_status_label_ = new QLabel(tr("X's turn"), page);
    game_status_label_->setAlignment(Qt::AlignCenter);
    game_status_label_->setStyleSheet(
        "font-size: 16px; font-weight: bold; padding: 6px;");

    game_back_button_ = new QPushButton(tr("Back"), page);
    game_reset_button_ = new QPushButton(tr("Reset Board"), page);

    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(game_back_button_);
    button_layout->addWidget(game_reset_button_);

    layout->addWidget(title);
    layout->addWidget(tic_tac_toe_);
    layout->addWidget(game_status_label_);
    layout->addLayout(button_layout);

    connect(game_back_button_, &QPushButton::clicked, this,
            &MainWindow::ShowMainPage);

    // A mid-game reset always gives the first move back to X. The opponent
    // choice is kept.
    connect(game_reset_button_, &QPushButton::clicked, this,
            [this]() { tic_tac_toe_->ResetBoard(true); });

    connect(tic_tac_toe_, &TicTacToeWidget::StatusChanged, game_status_label_,
            &QLabel::setText);

    return page;
}

QWidget* MainWindow::CreateMarbleBoardPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Board and Position Selection"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");

    QLabel* board_label = new QLabel(tr("Choose a board:"), page);
    board_label->setAlignment(Qt::AlignCenter);

    board_group_ = new QButtonGroup(page);
    board_group_->setExclusive(true);

    QHBoxLayout* board_layout = new QHBoxLayout;
    for (const TileOption& option : kBoardOptions) {
        board_layout->addWidget(
            CreateTile(option, kBoardIconSide, board_group_, page));
    }
    board_group_->button(0)->setChecked(true);

    QLabel* start_label = new QLabel(tr("Starting position:"), page);
    start_label->setAlignment(Qt::AlignCenter);

    start_position_group_ = new QButtonGroup(page);
    start_position_group_->setExclusive(true);

    QHBoxLayout* start_layout = new QHBoxLayout;
    for (const TileOption& option : kStartPositionOptions) {
        start_layout->addWidget(
            CreateTile(option, kNoIcon, start_position_group_, page));
    }
    start_position_group_->button(0)->setChecked(true);

    QLabel* scale_label = new QLabel(tr("Board size:"), page);
    scale_label->setAlignment(Qt::AlignCenter);

    scale_group_ = new QButtonGroup(page);
    scale_group_->setExclusive(true);

    QHBoxLayout* scale_layout = new QHBoxLayout;
    for (const TileOption& option : kScaleOptions) {
        scale_layout->addWidget(CreateTile(option, kNoIcon, scale_group_, page));
    }
    scale_group_->button(1)->setChecked(true);

    QLabel* auto_play_label = new QLabel(tr("Auto play:"), page);
    auto_play_label->setAlignment(Qt::AlignCenter);

    auto_play_group_ = new QButtonGroup(page);
    auto_play_group_->setExclusive(true);

    QHBoxLayout* auto_play_layout = new QHBoxLayout;
    for (const TileOption& option : kAutoPlayOptions) {
        auto_play_layout->addWidget(
            CreateTile(option, kNoIcon, auto_play_group_, page));
    }
    auto_play_group_->button(0)->setChecked(true);

    marble_record_checkbox_ = new QCheckBox(tr("Record this game"), page);
    marble_replay_button_ = new QPushButton(tr("Replay Recorded Games"), page);

    marble_back_button_ = new QPushButton(tr("Back"), page);
    marble_start_button_ = new QPushButton(tr("Start Game"), page);

    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(marble_back_button_);
    button_layout->addWidget(marble_start_button_);

    layout->addWidget(title);
    layout->addSpacing(10);
    layout->addWidget(board_label);
    layout->addLayout(board_layout);
    layout->addSpacing(20);
    layout->addWidget(start_label);
    layout->addLayout(start_layout);
    layout->addSpacing(20);
    layout->addWidget(scale_label);
    layout->addLayout(scale_layout);
    layout->addSpacing(20);
    layout->addWidget(auto_play_label);
    layout->addLayout(auto_play_layout);
    layout->addSpacing(10);
    layout->addWidget(marble_record_checkbox_);
    layout->addWidget(marble_replay_button_);
    layout->addLayout(button_layout);
    layout->addStretch();

    connect(marble_back_button_, &QPushButton::clicked, this,
            &MainWindow::ShowMainPage);
    connect(marble_start_button_, &QPushButton::clicked, this,
            &MainWindow::StartMarbleGame);
    connect(marble_replay_button_, &QPushButton::clicked, this,
            &MainWindow::ShowMarbleReplayPage);

    return page;
}

QWidget* MainWindow::CreateMarbleGamePage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Marble Solitaire"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");

    marble_board_ = new MarbleBoardWidget(page);

    marble_board_->SetRecordingStore(&marble_recordings_);
    marble_randomize_button_ = new QPushButton(tr("Randomize"), page);

    marble_game_back_button_ = new QPushButton(tr("Back"), page);

    marble_result_headline_label_ = new QLabel(page);
    marble_result_headline_label_->setAlignment(Qt::AlignCenter);
    marble_result_headline_label_->setStyleSheet(
        "font-size: 20px; font-weight: bold;");
    marble_result_headline_label_->setMinimumHeight(kResultLabelMinimumHeight);

    marble_result_detail_label_ = new QLabel(page);
    marble_result_detail_label_->setAlignment(Qt::AlignCenter);
    marble_result_detail_label_->setStyleSheet("font-size: 14px;");
    marble_result_detail_label_->setMinimumHeight(kResultLabelMinimumHeight);



    layout->addWidget(title);
    layout->addWidget(marble_board_, 1);
    layout->addWidget(marble_randomize_button_);
    layout->addWidget(marble_result_headline_label_);
    layout->addWidget(marble_result_detail_label_);
    layout->addWidget(marble_game_back_button_);


    // Back returns to the setup page so a different board can be chosen.
    connect(marble_game_back_button_, &QPushButton::clicked, this,
            &MainWindow::LeaveMarbleGame);

    connect(marble_board_, &MarbleBoardWidget::GameOver, this,
            &MainWindow::ShowMarbleResult);

    connect(marble_randomize_button_, &QPushButton::clicked, marble_board_,
            &MarbleBoardWidget::RandomizeBoard);

    connect(marble_board_, &MarbleBoardWidget::ReplayProgress, this,
            &MainWindow::ShowReplayProgress);

    return page;
}

QWidget* MainWindow::CreateCheckersSetupPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Checkers"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");

    checkers_setup_back_button_ = new QPushButton(tr("Back"), page);
    checkers_start_button_ = new QPushButton(tr("Start Game"), page);

    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(checkers_setup_back_button_);
    button_layout->addWidget(checkers_start_button_);

    layout->addStretch();
    layout->addWidget(title);
    layout->addSpacing(20);
    const OpponentControls controls = AddOpponentControls(
        page, layout, tr("You play Black and move first. The CPU plays Red."));
    checkers_opponent_group_ = controls.opponent_group;
    checkers_difficulty_group_ = controls.difficulty_group;
    checkers_difficulty_container_ = controls.difficulty_container;
    layout->addSpacing(20);
    layout->addLayout(button_layout);
    layout->addStretch();

    connect(checkers_setup_back_button_, &QPushButton::clicked, this,
            &MainWindow::ShowMainPage);
    connect(checkers_start_button_, &QPushButton::clicked, this,
            &MainWindow::StartCheckersGame);

    return page;
}

QWidget* MainWindow::CreateCheckersPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Checkers"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");

    checkers_ = new CheckersWidget(page);

    checkers_status_label_ = new QLabel(tr("Black's turn"), page);
    checkers_status_label_->setAlignment(Qt::AlignCenter);
    checkers_status_label_->setStyleSheet(
        "font-size: 16px; font-weight: bold; padding: 6px;");

    checkers_back_button_ = new QPushButton(tr("Back"), page);
    checkers_reset_button_ = new QPushButton(tr("Reset Board"), page);

    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(checkers_back_button_);
    button_layout->addWidget(checkers_reset_button_);

    layout->addWidget(title);
    layout->addWidget(checkers_, 1);
    layout->addWidget(checkers_status_label_);
    layout->addLayout(button_layout);

    // Back returns to the setup page so the opponent can be changed.
    connect(checkers_back_button_, &QPushButton::clicked, this,
            &MainWindow::ShowCheckersSetupPage);

    // A reset keeps the opponent choice.
    connect(checkers_reset_button_, &QPushButton::clicked, this,
            [this]() { checkers_->ResetBoard(); });

    connect(checkers_, &CheckersWidget::StatusChanged, checkers_status_label_,
            &QLabel::setText);

    return page;
}

void MainWindow::StartCheckersGame() {
    // The difficulty group ids are the enum values; see checkers_ai.h.
    const bool vs_cpu = checkers_opponent_group_->checkedId() == kVsCpuId;
    checkers_->SetOpponent(vs_cpu,
                           static_cast<checkers::Difficulty>(
                               checkers_difficulty_group_->checkedId()));
    checkers_->ResetBoard();
    ShowPage(Page::kCheckers);
}

void MainWindow::StartMarbleGame() {
    is_marble_replay_ = false;
    marble_randomize_button_->setVisible(true);
    marble_board_->SetRecordingEnabled(marble_record_checkbox_->isChecked());
    marble_result_headline_label_->clear();
    marble_result_detail_label_->clear();

    // The button group ids are the enum values; see marble_game.h.
    marble_board_->StartGame(
        static_cast<marble::BoardShape>(board_group_->checkedId()),
        static_cast<marble::StartPosition>(start_position_group_->checkedId()),
        static_cast<marble::BoardScale>(scale_group_->checkedId()),
        static_cast<marble::AutoPlayMode>(auto_play_group_->checkedId()));
    ShowPage(Page::kMarbleGame);
}

void MainWindow::ShowMarbleResult(marble::Outcome outcome) {
    QString headline;
    QString detail;
    switch (outcome) {
    case marble::Outcome::kPerfectGame:
        headline = tr("Perfect Game");
        detail = tr("You are an absolute Genius");
        break;
    case marble::Outcome::kWin:
        headline = tr("You Won");
        detail = tr("You sure are Brilliant");
        break;
    case marble::Outcome::kTwoLeft:
        headline = tr("Close But No Cigar");
        detail = tr("You're pretty smart");
        break;
    case marble::Outcome::kThreeLeft:
        headline = tr("Almost Had it");
        detail = tr("You gonna give up here?");
        break;
    case marble::Outcome::kFourLeft:
        headline = tr("Were you even trying?");
        detail = tr("Come on try next time");
        break;
    case marble::Outcome::kFiveOrMoreLeft:
        headline = tr("Is your name Jack?");
        detail = tr("Why because your @$$ at this!");
        break;
    }
    marble_result_headline_label_->setText(headline);
    marble_result_detail_label_->setText(detail);
}

void MainWindow::ShowPage(Page page) {
    stacked_widget_->setCurrentIndex(static_cast<int>(page));
    qDebug() << "Switched to page" << static_cast<int>(page);
}

void MainWindow::ShowMainPage() { ShowPage(Page::kMain); }

void MainWindow::ShowChooseFirstPlayerPage() {
    ShowPage(Page::kChooseFirstPlayer);
}

void MainWindow::ShowMarbleBoardPage() { ShowPage(Page::kMarbleBoard); }

void MainWindow::ShowCheckersSetupPage() { ShowPage(Page::kCheckersSetup); }

void MainWindow::StartGameWithX() { StartTicTacToe(true); }

void MainWindow::StartGameWithO() { StartTicTacToe(false); }

void MainWindow::StartTicTacToe(bool x_goes_first) {
    // The difficulty group ids are the enum values; see tic_tac_toe_ai.h.
    const bool vs_cpu = opponent_group_->checkedId() == kVsCpuId;
    tic_tac_toe_->SetOpponent(
        vs_cpu,
        static_cast<tictactoe::Difficulty>(difficulty_group_->checkedId()));
    tic_tac_toe_->ResetBoard(x_goes_first);
    ShowPage(Page::kTicTacToe);
}

void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    if (!has_played_intro_animation_) {
        has_played_intro_animation_ = true;
        PlayIntroAnimation();
    }
}

void MainWindow::PlayIntroAnimation() {
    // Each widget fades in kIntroStaggerMs after the one before it, so the
    // page builds itself up piece by piece instead of popping in all at
    // once.
    auto* group = new QParallelAnimationGroup(this);
    group->addAnimation(BuildFadeInAnimation(greeting_decoration_label_, 0));
    group->addAnimation(BuildFadeInAnimation(greeting_label_, kIntroStaggerMs));
    group->addAnimation(
        BuildFadeInAnimation(play_tic_tac_toe_button_, kIntroStaggerMs * 2));
    group->addAnimation(
        BuildFadeInAnimation(play_marble_button_, kIntroStaggerMs * 3));
    group->addAnimation(
        BuildFadeInAnimation(play_checkers_button_, kIntroStaggerMs * 4));
    group->addAnimation(
        BuildFadeInAnimation(play_chess_button_, kIntroStaggerMs * 4));

    // Once every widget has finished fading in, start the decoration's
    // continuous pulse.
    connect(group, &QParallelAnimationGroup::finished, this,
            &MainWindow::StartGreetingPulse);

    group->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::StartGreetingPulse() {
    auto* effect = qobject_cast<QGraphicsOpacityEffect*>(
        greeting_decoration_label_->graphicsEffect());
    if (effect == nullptr) {
        return;
    }

    auto* pulse = new QPropertyAnimation(effect, "opacity", this);
    pulse->setDuration(kGreetingPulseDurationMs);
    pulse->setStartValue(1.0);
    pulse->setKeyValueAt(0.5, kGreetingPulseMinOpacity);
    pulse->setEndValue(1.0);
    pulse->setEasingCurve(QEasingCurve::InOutSine);
    pulse->setLoopCount(-1);  // Repeats for as long as the window is open.
    pulse->start(QAbstractAnimation::DeleteWhenStopped);
}

QWidget* MainWindow::CreateChessSetupPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Chess Setup"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");
    layout->addStretch();
    layout->addWidget(title);
    layout->addSpacing(10);

    chess_opponent_group_ =
        AddTileRow(layout, page, tr("Opponent:"), kChessOpponentOptions, 0);
    layout->addSpacing(20);
    chess_difficulty_group_ = AddTileRow(
        layout, page, tr("Computer difficulty:"), kChessDifficultyOptions, 1);
    layout->addSpacing(20);
    chess_side_group_ =
        AddTileRow(layout, page, tr("You play:"), kChessSideOptions, 0);
    layout->addSpacing(20);

    QPushButton* back_button = new QPushButton(tr("Back"), page);
    QPushButton* start_button = new QPushButton(tr("Start Game"), page);
    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(back_button);
    button_layout->addWidget(start_button);
    layout->addLayout(button_layout);
    layout->addStretch();

    connect(back_button, &QPushButton::clicked, this,
            &MainWindow::ShowMainPage);
    connect(start_button, &QPushButton::clicked, this,
            &MainWindow::StartChessGame);

    // Difficulty and side only matter against the computer.
    connect(chess_opponent_group_->button(1), &QAbstractButton::toggled, this,
            &MainWindow::SetChessComputerOptionsEnabled);
    SetChessComputerOptionsEnabled(false);

    return page;
}

QWidget* MainWindow::CreateChessGamePage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Chess"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 20px; font-weight: bold;");

    chess_board_ = new ChessBoardWidget(page);

    chess_status_label_ = new QLabel(tr("White's turn"), page);
    chess_status_label_->setAlignment(Qt::AlignCenter);
    chess_status_label_->setStyleSheet(
        "font-size: 16px; font-weight: bold; padding: 6px;");

    chess_result_headline_label_ = new QLabel(page);
    chess_result_headline_label_->setAlignment(Qt::AlignCenter);
    chess_result_headline_label_->setStyleSheet(
        "font-size: 20px; font-weight: bold;");
    chess_result_headline_label_->setMinimumHeight(kResultLabelMinimumHeight);

    chess_result_detail_label_ = new QLabel(page);
    chess_result_detail_label_->setAlignment(Qt::AlignCenter);
    chess_result_detail_label_->setStyleSheet("font-size: 14px;");
    chess_result_detail_label_->setMinimumHeight(kResultLabelMinimumHeight);

    QPushButton* back_button = new QPushButton(tr("Back"), page);
    QPushButton* new_game_button = new QPushButton(tr("New Game"), page);
    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(back_button);
    button_layout->addWidget(new_game_button);

    layout->addWidget(title);
    layout->addWidget(chess_board_, 1);
    layout->addWidget(chess_status_label_);
    layout->addWidget(chess_result_headline_label_);
    layout->addWidget(chess_result_detail_label_);
    layout->addLayout(button_layout);

    // Back returns to the setup page; New Game replays the same setup.
    connect(back_button, &QPushButton::clicked, this,
            &MainWindow::ShowChessSetupPage);
    connect(new_game_button, &QPushButton::clicked, this,
            &MainWindow::StartChessGame);
    connect(chess_board_, &ChessBoardWidget::StatusChanged,
            chess_status_label_, &QLabel::setText);
    connect(chess_board_, &ChessBoardWidget::GameOver, this,
            &MainWindow::ShowChessResult);

    return page;
}

void MainWindow::SetChessComputerOptionsEnabled(bool enabled) {
    for (QAbstractButton* button : chess_difficulty_group_->buttons()) {
        button->setEnabled(enabled);
    }
    for (QAbstractButton* button : chess_side_group_->buttons()) {
        button->setEnabled(enabled);
    }
}

void MainWindow::StartChessGame() {
    chess_result_headline_label_->clear();
    chess_result_detail_label_->clear();

    // The button group ids are the enum values; see chess_ai.h and
    // chess_game.h.
    ChessSettings settings;
    settings.vs_computer = chess_opponent_group_->checkedId() == 1;
    settings.difficulty =
        static_cast<chess::Difficulty>(chess_difficulty_group_->checkedId());
    settings.human_color =
        static_cast<chess::Color>(chess_side_group_->checkedId());
    chess_board_->StartGame(settings);
    ShowPage(Page::kChessGame);
}

void MainWindow::ShowChessResult(chess::GameStatus status) {
    QString headline;
    QString detail;
    switch (status) {
    case chess::GameStatus::kCheckmateWhiteWins:
        headline = tr("Checkmate!");
        detail = tr("White wins");
        break;
    case chess::GameStatus::kCheckmateBlackWins:
        headline = tr("Checkmate!");
        detail = tr("Black wins");
        break;
    case chess::GameStatus::kStalemate:
        headline = tr("Stalemate");
        detail = tr("The player to move has no legal move: a draw");
        break;
    case chess::GameStatus::kDrawInsufficientMaterial:
        headline = tr("Draw");
        detail = tr("Neither side has enough pieces to checkmate");
        break;
    case chess::GameStatus::kDrawFiftyMoveRule:
        headline = tr("Draw");
        detail = tr("Fifty moves without a capture or pawn move");
        break;
    case chess::GameStatus::kInProgress:
    case chess::GameStatus::kCheck:
        return;
    }
    chess_result_headline_label_->setText(headline);
    chess_result_detail_label_->setText(detail);
}

QWidget* MainWindow::CreateMarbleReplayPage() {
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);

    QLabel* title = new QLabel(tr("Recorded Games"), page);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: bold;");

    QLabel* hint = new QLabel(
        tr("Pick a game to replay. Tick the box beside any games you want to "
           "delete."),
        page);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);

    marble_recording_combo_ = new CheckableComboBox(page);

    marble_replay_message_label_ = new QLabel(page);
    marble_replay_message_label_->setAlignment(Qt::AlignCenter);
    marble_replay_message_label_->setWordWrap(true);

    marble_replay_start_button_ = new QPushButton(tr("Replay Selected"), page);
    marble_replay_delete_button_ = new QPushButton(tr("Delete Checked"), page);
    QPushButton* back_button = new QPushButton(tr("Back"), page);

    QHBoxLayout* button_layout = new QHBoxLayout;
    button_layout->addWidget(back_button);
    button_layout->addWidget(marble_replay_delete_button_);
    button_layout->addWidget(marble_replay_start_button_);

    layout->addStretch();
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addSpacing(10);
    layout->addWidget(marble_recording_combo_);
    layout->addWidget(marble_replay_message_label_);
    layout->addSpacing(10);
    layout->addLayout(button_layout);
    layout->addStretch();

    connect(back_button, &QPushButton::clicked, this,
            &MainWindow::ShowMarbleBoardPage);
    connect(marble_replay_start_button_, &QPushButton::clicked, this,
            &MainWindow::StartMarbleReplay);
    connect(marble_replay_delete_button_, &QPushButton::clicked, this,
            &MainWindow::DeleteCheckedRecordings);

    return page;
}

void MainWindow::RefreshMarbleRecordings() {
    marble_recording_combo_->clear();
    for (const std::string& id : marble_recordings_.ListIds()) {
        const std::optional<marble::Recording> recording =
            marble_recordings_.Load(id);
        if (!recording.has_value()) {
            continue;
        }
        // The tile ids in kBoardOptions are the BoardShape values.
        const QString shape = QString::fromUtf8(
            kBoardOptions[static_cast<int>(recording->shape)].label);
        const QString text =
            tr("%1 - %2 (%3 steps)")
                .arg(QString::fromStdString(recording->started_at), shape)
                .arg(static_cast<int>(recording->events.size()));
        marble_recording_combo_->AddCheckableItem(text,
                                                  QString::fromStdString(id));
    }

    const bool has_recordings = marble_recording_combo_->count() > 0;
    marble_recording_combo_->setEnabled(has_recordings);
    marble_replay_start_button_->setEnabled(has_recordings);
    marble_replay_delete_button_->setEnabled(has_recordings);
    marble_replay_message_label_->setText(
        has_recordings ? QString()
                       : tr("No recorded games yet. Tick \"Record this game\" "
                            "before starting one."));
}

void MainWindow::ShowMarbleReplayPage() {
    RefreshMarbleRecordings();
    ShowPage(Page::kMarbleReplay);
}

void MainWindow::StartMarbleReplay() {
    const std::string id = marble_recording_combo_->CurrentId().toStdString();
    const std::optional<marble::Recording> recording =
        marble_recordings_.Load(id);
    if (!recording.has_value()) {
        marble_replay_message_label_->setText(
            tr("That recording could not be opened."));
        return;
    }
    marble_result_headline_label_->clear();
    marble_result_detail_label_->clear();
    is_marble_replay_ = true;
    marble_randomize_button_->setVisible(false);
    marble_board_->StartReplay(*recording);
    ShowPage(Page::kMarbleGame);
}

void MainWindow::DeleteCheckedRecordings() {
    const QStringList ids = marble_recording_combo_->CheckedIds();
    if (ids.isEmpty()) {
        marble_replay_message_label_->setText(
            tr("Tick the box beside a game to delete it."));
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Delete Recordings"),
        tr("Delete %n recorded game(s)?", nullptr, ids.size()));
    if (answer != QMessageBox::Yes) {
        return;
    }
    for (const QString& id : ids) {
        marble_recordings_.Delete(id.toStdString());
    }
    RefreshMarbleRecordings();
}

void MainWindow::LeaveMarbleGame() {
    if (is_marble_replay_) {
        ShowMarbleReplayPage();
    } else {
        ShowMarbleBoardPage();
    }
}

void MainWindow::ShowReplayProgress(int step, int total,
                                    const QString& description) {
    marble_result_headline_label_->setText(
        tr("Step %1 of %2").arg(step).arg(total));
    marble_result_detail_label_->setText(description);
}

void MainWindow::ShowChessSetupPage() { ShowPage(Page::kChessSetup); }