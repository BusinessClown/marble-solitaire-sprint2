#ifndef MARBLE_SOLITAIRE_SRC_MAIN_WINDOW_H_
#define MARBLE_SOLITAIRE_SRC_MAIN_WINDOW_H_

#include <QMainWindow>

#include "marble_recording.h"
#include "marble_game.h"
#include "chess_game.h"


class ChessBoardWidget;          // With the other forward declarations.
class QButtonGroup;
class QLabel;
class QPushButton;
class QShowEvent;
class QStackedWidget;
class QWidget;
class CheckersWidget;
class MarbleBoardWidget;
class TicTacToeWidget;
class QCheckBox;
class CheckableComboBox;

// Top-level application window.
//
// The window owns a QStackedWidget holding one page per screen; see Page for
// the order in which they are added. Every child widget is parented, so Qt
// destroys them along with the window and no manual cleanup is needed.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    // Plays the one-time intro animation the first time the window becomes
    // visible. Qt can call showEvent() again later (e.g. after minimizing),
    // so has_played_intro_animation_ guards against replaying it.
    void showEvent(QShowEvent* event) override;

private:
    // Index of each page inside stacked_widget_, in the order the pages are
    // added by the constructor.
    enum class Page {
        kMain = 0,
        kChooseFirstPlayer = 1,
        kTicTacToe = 2,
        kMarbleBoard = 3,
        kMarbleGame = 4,
        kCheckersSetup = 5,
        kCheckers = 6,
        kChessSetup = 7,
        kChessGame = 8,
        kMarbleReplay = 9,
    };

private slots:
    // Navigation.
    void ShowMainPage();
    void ShowChooseFirstPlayerPage();
    void ShowMarbleBoardPage();
    void ShowCheckersSetupPage();

    // "Who goes first?" page.
    void StartGameWithX();
    void StartGameWithO();

    // Marble Solitaire
    void StartMarbleGame();
    void ShowMarbleResult(marble::Outcome outcome);
    void ShowMarbleReplayPage();
    void StartMarbleReplay();
    void DeleteCheckedRecordings();
    void LeaveMarbleGame();
    void ShowReplayProgress(int step, int total, const QString& description);

    // Checkers setup page.
    void StartCheckersGame();

    // Chess.
    void ShowChessSetupPage();
    void StartChessGame();
    void ShowChessResult(chess::GameStatus status);
    void SetChessComputerOptionsEnabled(bool enabled);

private:
    // Page builders. Each is called once from the constructor and returns a
    // widget that the stacked widget takes ownership of.
    QWidget* CreateMainPage();
    QWidget* CreateChooseFirstPlayerPage();
    QWidget* CreateTicTacToePage();
    QWidget* CreateMarbleBoardPage();
    QWidget* CreateMarbleGamePage();
    QWidget* CreateCheckersSetupPage();
    QWidget* CreateCheckersPage();
    QWidget* CreateChessSetupPage();
    QWidget* CreateChessGamePage();
    QWidget* CreateMarbleReplayPage();

    void RefreshMarbleRecordings();

    // Shows one page and logs the transition.
    void ShowPage(Page page);

    // Applies the opponent and difficulty choices, then starts a tic-tac-toe
    // game.
    void StartTicTacToe(bool x_goes_first);

    // Fades in the greeting, decoration and both buttons on the main page in
    // a staggered sequence. Called once from showEvent().
    void PlayIntroAnimation();

    // Starts the looping "breathing" opacity animation on
    // greeting_decoration_label_. Called once the intro animation finishes.
    void StartGreetingPulse();

    QStackedWidget* stacked_widget_ = nullptr;

    // Main page.
    QLabel* greeting_label_ = nullptr;
    QLabel* greeting_decoration_label_ = nullptr;
    QPushButton* play_tic_tac_toe_button_ = nullptr;
    QPushButton* play_marble_button_ = nullptr;
    QPushButton* play_checkers_button_ = nullptr;
    QPushButton* play_chess_button_ = nullptr;

    // True once PlayIntroAnimation() has run, so showEvent() does not
    // replay it on subsequent show events.
    bool has_played_intro_animation_ = false;

    // "Who goes first?" page.
    QPushButton* choose_x_button_ = nullptr;
    QPushButton* choose_o_button_ = nullptr;
    QButtonGroup* opponent_group_ = nullptr;
    QButtonGroup* difficulty_group_ = nullptr;
    QWidget* difficulty_container_ = nullptr;  // Shown only when vs CPU.

    // Tic-tac-toe page.
    TicTacToeWidget* tic_tac_toe_ = nullptr;
    QLabel* game_status_label_ = nullptr;
    QPushButton* game_back_button_ = nullptr;
    QPushButton* game_reset_button_ = nullptr;

    // Marble solitaire setup page.
    QButtonGroup* board_group_ = nullptr;
    QButtonGroup* start_position_group_ = nullptr;
    QButtonGroup* scale_group_ = nullptr;
    QButtonGroup* auto_play_group_ = nullptr;
    QPushButton* marble_back_button_ = nullptr;
    QPushButton* marble_start_button_ = nullptr;

    // Marble solitaire game page.
    MarbleBoardWidget* marble_board_ = nullptr;
    QPushButton* marble_game_back_button_ = nullptr;
    QLabel* marble_result_headline_label_ = nullptr;
    QLabel* marble_result_detail_label_ = nullptr;

    // Marble solitaire recording and replay.
    marble::RecordingStore marble_recordings_;
    QCheckBox* marble_record_checkbox_ = nullptr;
    QPushButton* marble_replay_button_ = nullptr;
    QPushButton* marble_randomize_button_ = nullptr;
    CheckableComboBox* marble_recording_combo_ = nullptr;
    QPushButton* marble_replay_start_button_ = nullptr;
    QPushButton* marble_replay_delete_button_ = nullptr;
    QLabel* marble_replay_message_label_ = nullptr;
    bool is_marble_replay_ = false;  // The game page is showing a replay.

    // Checkers setup page.
    QButtonGroup* checkers_opponent_group_ = nullptr;
    QButtonGroup* checkers_difficulty_group_ = nullptr;
    QWidget* checkers_difficulty_container_ = nullptr;  // Shown only when vs CPU.
    QPushButton* checkers_setup_back_button_ = nullptr;
    QPushButton* checkers_start_button_ = nullptr;

    // Checkers game page.
    CheckersWidget* checkers_ = nullptr;
    QLabel* checkers_status_label_ = nullptr;
    QPushButton* checkers_back_button_ = nullptr;
    QPushButton* checkers_reset_button_ = nullptr;

    // Chess setup page.
    QButtonGroup* chess_opponent_group_ = nullptr;
    QButtonGroup* chess_difficulty_group_ = nullptr;
    QButtonGroup* chess_side_group_ = nullptr;

    // Chess game page.
    ChessBoardWidget* chess_board_ = nullptr;
    QLabel* chess_status_label_ = nullptr;
    QLabel* chess_result_headline_label_ = nullptr;
    QLabel* chess_result_detail_label_ = nullptr;

};

#endif  // MARBLE_SOLITAIRE_SRC_MAIN_WINDOW_H_