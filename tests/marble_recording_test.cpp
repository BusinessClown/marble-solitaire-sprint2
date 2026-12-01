#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "marble_game.h"
#include "marble_randomizer.h"
#include "marble_recording.h"

namespace marble {
namespace {

Game MakeEnglishGame() {
    Game game;
    game.Reset(BoardShape::kEnglish, StartPosition::kStandard,
               BoardScale::kStandard);
    return game;
}

Recording MakeSampleRecording() {
    const Game game = MakeEnglishGame();

    Recording recording;
    recording.id = "2026-01-02_03-04-05-006";
    recording.started_at = "2026-01-02 03:04:05";
    recording.shape = BoardShape::kEnglish;
    recording.scale = BoardScale::kStandard;
    recording.start_hole = game.start_hole();
    recording.initial_layout = game.LayoutRows();

    RecordedEvent jump;
    jump.type = RecordedEventType::kMove;
    jump.move = Move{Position{1, 3}, Position{2, 3}, Position{3, 3}};
    recording.events.push_back(jump);

    RecordedEvent shuffle;
    shuffle.type = RecordedEventType::kRandomize;
    shuffle.seed = 4000000000u;
    shuffle.layout = game.LayoutRows();
    recording.events.push_back(shuffle);
    return recording;
}

void ExpectSameRecording(const Recording& actual, const Recording& expected) {
    EXPECT_EQ(actual.id, expected.id);
    EXPECT_EQ(actual.started_at, expected.started_at);
    EXPECT_EQ(actual.shape, expected.shape);
    EXPECT_EQ(actual.scale, expected.scale);
    EXPECT_TRUE(actual.start_hole == expected.start_hole);
    EXPECT_EQ(actual.initial_layout, expected.initial_layout);
    ASSERT_EQ(actual.events.size(), expected.events.size());
    for (std::size_t i = 0; i < expected.events.size(); ++i) {
        SCOPED_TRACE(i);
        const RecordedEvent& a = actual.events[i];
        const RecordedEvent& e = expected.events[i];
        ASSERT_EQ(a.type, e.type);
        if (e.type == RecordedEventType::kMove) {
            EXPECT_TRUE(a.move.from == e.move.from);
            EXPECT_TRUE(a.move.over == e.move.over);
            EXPECT_TRUE(a.move.to == e.move.to);
        } else {
            EXPECT_EQ(a.seed, e.seed);
            EXPECT_EQ(a.layout, e.layout);
        }
    }
}

TEST(MarbleLayoutTest, LayoutRoundTripsThroughApplyLayout) {
    Game game = MakeEnglishGame();
    ASSERT_TRUE(
        game.PlayMove(Move{Position{1, 3}, Position{2, 3}, Position{3, 3}}));
    const std::vector<std::string> layout = game.LayoutRows();

    Game fresh = MakeEnglishGame();
    ASSERT_TRUE(fresh.ApplyLayout(layout));

    EXPECT_EQ(fresh.LayoutRows(), layout);
    EXPECT_EQ(fresh.MarblesLeft(), 31);
}

TEST(MarbleLayoutTest, ApplyLayoutRejectsMismatchedBoardsAndChangesNothing) {
    Game game = MakeEnglishGame();
    const std::vector<std::string> before = game.LayoutRows();

    std::vector<std::string> too_few_rows = before;
    too_few_rows.pop_back();
    EXPECT_FALSE(game.ApplyLayout(too_few_rows));

    std::vector<std::string> marble_off_board = before;
    marble_off_board[0][0] = kLayoutMarble;
    EXPECT_FALSE(game.ApplyLayout(marble_off_board));

    std::vector<std::string> hole_missing = before;
    hole_missing[3][3] = kLayoutOffBoard;
    EXPECT_FALSE(game.ApplyLayout(hole_missing));

    EXPECT_EQ(game.LayoutRows(), before);
}

TEST(MarbleRandomizerTest, KeepsCountsShapeAndStartHole) {
    Game game = MakeEnglishGame();
    const std::vector<std::string> before = game.LayoutRows();
    const Position start_hole = game.start_hole();

    const std::optional<RandomizeResult> result = Randomize(&game, 42);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->seed, 42u);
    EXPECT_EQ(game.LayoutRows(), result->layout);
    EXPECT_NE(result->layout, before);
    EXPECT_EQ(game.MarblesLeft(), 32);
    EXPECT_TRUE(game.HasMoves());
    EXPECT_TRUE(game.start_hole() == start_hole);
    for (std::size_t row = 0; row < before.size(); ++row) {
        for (std::size_t col = 0; col < before[row].size(); ++col) {
            EXPECT_EQ(before[row][col] == kLayoutOffBoard,
                      result->layout[row][col] == kLayoutOffBoard);
        }
    }
}

TEST(MarbleRandomizerTest, SameSeedGivesSameLayout) {
    Game first = MakeEnglishGame();
    Game second = MakeEnglishGame();

    const std::optional<RandomizeResult> a = Randomize(&first, 123);
    const std::optional<RandomizeResult> b = Randomize(&second, 123);

    ASSERT_TRUE(a.has_value());
    ASSERT_TRUE(b.has_value());
    EXPECT_EQ(a->layout, b->layout);
}

TEST(MarbleRandomizerTest, ReturnsNothingWhenNoShuffleCanMove) {
    Game game = MakeEnglishGame();
    std::vector<std::string> layout = game.LayoutRows();
    for (std::string& row : layout) {
        std::replace(row.begin(), row.end(), kLayoutMarble, kLayoutEmpty);
    }
    layout[3][3] = kLayoutMarble;
    ASSERT_TRUE(game.ApplyLayout(layout));

    EXPECT_FALSE(Randomize(&game, 1).has_value());
    EXPECT_EQ(game.LayoutRows(), layout);
}

TEST(MarbleRecordingTest, SerializeThenParseGivesTheSameRecording) {
    const Recording recording = MakeSampleRecording();

    const std::optional<Recording> parsed =
        ParseRecording(SerializeRecording(recording));

    ASSERT_TRUE(parsed.has_value());
    // The id is the file name, not part of the text.
    Recording expected = recording;
    expected.id.clear();
    ExpectSameRecording(*parsed, expected);
}

TEST(MarbleRecordingTest, ParseRejectsMalformedText) {
    const std::string good = SerializeRecording(MakeSampleRecording());

    EXPECT_FALSE(ParseRecording("").has_value());
    EXPECT_FALSE(ParseRecording("hello").has_value());
    EXPECT_FALSE(ParseRecording("marble-recording 1\n").has_value());
    EXPECT_FALSE(ParseRecording(good + "bogus 1 2 3\n").has_value());
    EXPECT_FALSE(ParseRecording(good + "move 1 2 3\n").has_value());

    std::string bad_shape = good;
    bad_shape.replace(bad_shape.find("shape 3"), 7, "shape 9");
    EXPECT_FALSE(ParseRecording(bad_shape).has_value());
}

TEST(MarbleRecordingStoreTest, SavesListsLoadsAndDeletes) {
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / "marble_recording_store_test";
    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
    const RecordingStore store(directory);

    Recording older = MakeSampleRecording();
    older.id = "2026-01-01_a";
    Recording newer = MakeSampleRecording();
    newer.id = "2026-01-02_a";
    ASSERT_TRUE(store.Save(older));
    ASSERT_TRUE(store.Save(newer));

    const std::vector<std::string> ids = store.ListIds();
    ASSERT_EQ(ids.size(), 2u);
    EXPECT_EQ(ids[0], "2026-01-02_a");  // Newest first.
    EXPECT_EQ(ids[1], "2026-01-01_a");

    const std::optional<Recording> loaded = store.Load("2026-01-01_a");
    ASSERT_TRUE(loaded.has_value());
    ExpectSameRecording(*loaded, older);

    EXPECT_TRUE(store.Delete("2026-01-01_a"));
    EXPECT_FALSE(store.Delete("2026-01-01_a"));
    EXPECT_FALSE(store.Load("2026-01-01_a").has_value());
    EXPECT_EQ(store.ListIds().size(), 1u);

    std::filesystem::remove_all(directory, ignored);
}

TEST(MarbleRecordingStoreTest, RejectsIdsThatEscapeTheDirectory) {
    const RecordingStore store(std::filesystem::temp_directory_path() /
                               "marble_recording_store_unsafe_test");
    Recording recording = MakeSampleRecording();

    recording.id = "../escape";
    EXPECT_FALSE(store.Save(recording));
    EXPECT_FALSE(store.Load("..").has_value());
    EXPECT_FALSE(store.Load("a/b").has_value());
    EXPECT_FALSE(store.Delete("..\\x"));
}

}  // namespace
}  // namespace marble