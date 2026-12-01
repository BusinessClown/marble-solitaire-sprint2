#ifndef MARBLE_SOLITAIRE_SRC_MARBLE_RECORDING_H_
#define MARBLE_SOLITAIRE_SRC_MARBLE_RECORDING_H_

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "marble_game.h"

namespace marble {

enum class RecordedEventType { kMove, kRandomize };

// One thing that happened in a recorded game.
struct RecordedEvent {
    RecordedEventType type = RecordedEventType::kMove;

    // Used when type is kMove.
    Move move;

    // Used when type is kRandomize: the seed of the shuffle and the exact
    // board it produced (see RandomizeResult).
    unsigned int seed = 0;
    std::vector<std::string> layout;
};

// A whole game: the board it started on, then every move and randomization in
// the order they happened.
struct Recording {
    // Unique and safe to use as a file name; it starts with a timestamp so
    // that sorting ids sorts by time.
    std::string id;

    // Human-readable start time, shown in the replay list.
    std::string started_at;

    BoardShape shape = BoardShape::kEnglish;
    BoardScale scale = BoardScale::kStandard;
    Position start_hole;

    // The board before the first event, in the format of Game::LayoutRows().
    std::vector<std::string> initial_layout;

    std::vector<RecordedEvent> events;
};

// Converts a recording to and from its text form: a header line followed by
// one "key value..." line per field or event. ParseRecording() returns
// std::nullopt if `text` is not a complete, well-formed recording. It does not
// check that the moves are legal.
std::string SerializeRecording(const Recording& recording);
std::optional<Recording> ParseRecording(const std::string& text);

// Keeps one file per recording in a directory. Nothing here throws; every
// operation reports failure through its return value. Ids that could name a
// file outside the directory are rejected.
class RecordingStore {
public:
    explicit RecordingStore(std::filesystem::path directory);

    // Writes (or overwrites) the recording's file, creating the directory if
    // needed.
    bool Save(const Recording& recording) const;

    // Returns std::nullopt if there is no such recording or it is malformed.
    std::optional<Recording> Load(const std::string& id) const;

    // Returns true if the recording's file existed and was removed.
    bool Delete(const std::string& id) const;

    // Ids of all recordings, newest first.
    std::vector<std::string> ListIds() const;

private:
    std::filesystem::path PathFor(const std::string& id) const;

    std::filesystem::path directory_;
};

}  // namespace marble

#endif  // MARBLE_SOLITAIRE_SRC_MARBLE_RECORDING_H_