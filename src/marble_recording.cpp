#include "marble_recording.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace marble {
namespace {

constexpr char kHeader[] = "marble-recording 1";
constexpr char kLayoutSeparator = '|';
constexpr char kFileExtension[] = ".marblerec";

// Smallest and largest values of the enums as stored in files.
constexpr int kFirstShape = 0;
constexpr int kLastShape = 5;
constexpr int kFirstScale = 1;
constexpr int kLastScale = 3;

// Layout rows contain no spaces, so a layout can be one token on a line.
std::string JoinLayout(const std::vector<std::string>& rows) {
    std::string joined;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (i > 0) {
            joined += kLayoutSeparator;
        }
        joined += rows[i];
    }
    return joined;
}

std::vector<std::string> SplitLayout(const std::string& packed) {
    std::vector<std::string> rows;
    std::istringstream stream(packed);
    std::string row;
    while (std::getline(stream, row, kLayoutSeparator)) {
        rows.push_back(row);
    }
    return rows;
}

bool ReadPosition(std::istringstream* fields, Position* position) {
    return static_cast<bool>(*fields >> position->row >> position->col);
}

// Rejects ids that could escape the store's directory.
bool IsSafeId(const std::string& id) {
    return !id.empty() && id.find_first_of("/\\") == std::string::npos &&
           id.find("..") == std::string::npos;
}

}  // namespace

std::string SerializeRecording(const Recording& recording) {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "started " << recording.started_at << '\n';
    out << "shape " << static_cast<int>(recording.shape) << '\n';
    out << "scale " << static_cast<int>(recording.scale) << '\n';
    out << "start_hole " << recording.start_hole.row << ' '
        << recording.start_hole.col << '\n';
    out << "layout " << JoinLayout(recording.initial_layout) << '\n';
    for (const RecordedEvent& event : recording.events) {
        if (event.type == RecordedEventType::kMove) {
            out << "move " << event.move.from.row << ' ' << event.move.from.col
                << ' ' << event.move.over.row << ' ' << event.move.over.col
                << ' ' << event.move.to.row << ' ' << event.move.to.col << '\n';
        } else {
            out << "randomize " << event.seed << ' ' << JoinLayout(event.layout)
            << '\n';
        }
    }
    return out.str();
}

std::optional<Recording> ParseRecording(const std::string& text) {
    std::istringstream stream(text);
    std::string line;
    if (!std::getline(stream, line) || line != kHeader) {
        return std::nullopt;
    }

    Recording recording;
    bool has_shape = false;
    bool has_scale = false;
    bool has_start_hole = false;
    while (std::getline(stream, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream fields(line);
        std::string key;
        fields >> key;

        if (key == "started") {
            std::getline(fields >> std::ws, recording.started_at);
        } else if (key == "shape") {
            int value = 0;
            if (!(fields >> value) || value < kFirstShape ||
                value > kLastShape) {
                return std::nullopt;
            }
            recording.shape = static_cast<BoardShape>(value);
            has_shape = true;
        } else if (key == "scale") {
            int value = 0;
            if (!(fields >> value) || value < kFirstScale ||
                value > kLastScale) {
                return std::nullopt;
            }
            recording.scale = static_cast<BoardScale>(value);
            has_scale = true;
        } else if (key == "start_hole") {
            if (!ReadPosition(&fields, &recording.start_hole)) {
                return std::nullopt;
            }
            has_start_hole = true;
        } else if (key == "layout") {
            std::string packed;
            fields >> packed;
            recording.initial_layout = SplitLayout(packed);
        } else if (key == "move") {
            RecordedEvent event;
            event.type = RecordedEventType::kMove;
            if (!ReadPosition(&fields, &event.move.from) ||
                !ReadPosition(&fields, &event.move.over) ||
                !ReadPosition(&fields, &event.move.to)) {
                return std::nullopt;
            }
            recording.events.push_back(std::move(event));
        } else if (key == "randomize") {
            RecordedEvent event;
            event.type = RecordedEventType::kRandomize;
            std::string packed;
            if (!(fields >> event.seed >> packed)) {
                return std::nullopt;
            }
            event.layout = SplitLayout(packed);
            if (event.layout.empty()) {
                return std::nullopt;
            }
            recording.events.push_back(std::move(event));
        } else {
            return std::nullopt;
        }
    }

    if (!has_shape || !has_scale || !has_start_hole ||
        recording.initial_layout.empty()) {
        return std::nullopt;
    }
    return recording;
}

RecordingStore::RecordingStore(std::filesystem::path directory)
    : directory_(std::move(directory)) {}

std::filesystem::path RecordingStore::PathFor(const std::string& id) const {
    return directory_ / (id + kFileExtension);
}

bool RecordingStore::Save(const Recording& recording) const {
    if (!IsSafeId(recording.id)) {
        return false;
    }
    std::error_code error;
    std::filesystem::create_directories(directory_, error);
    if (error) {
        return false;
    }
    std::ofstream out(PathFor(recording.id), std::ios::trunc);
    out << SerializeRecording(recording);
    return static_cast<bool>(out);
}

std::optional<Recording> RecordingStore::Load(const std::string& id) const {
    if (!IsSafeId(id)) {
        return std::nullopt;
    }
    std::ifstream in(PathFor(id));
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::optional<Recording> recording = ParseRecording(buffer.str());
    if (recording.has_value()) {
        recording->id = id;
    }
    return recording;
}

bool RecordingStore::Delete(const std::string& id) const {
    if (!IsSafeId(id)) {
        return false;
    }
    std::error_code error;
    const bool removed = std::filesystem::remove(PathFor(id), error);
    return removed && !error;
}

std::vector<std::string> RecordingStore::ListIds() const {
    std::vector<std::string> ids;
    std::error_code error;
    std::filesystem::directory_iterator end;
    for (std::filesystem::directory_iterator it(directory_, error);
         !error && it != end; it.increment(error)) {
        if (it->path().extension() == kFileExtension) {
            ids.push_back(it->path().stem().string());
        }
    }
    std::sort(ids.begin(), ids.end(), std::greater<std::string>());
    return ids;
}

}  // namespace marble