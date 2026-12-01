#include "marble_randomizer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace marble {
namespace {

// Shuffles tried before giving up.
constexpr int kMaxAttempts = 100;

// Returns a uniform value in [0, bound). Rejection sampling is used instead of
// std::uniform_int_distribution, whose results differ between standard
// libraries, so the same seed gives the same shuffle everywhere.
std::uint32_t BoundedRandom(std::mt19937* generator, std::uint32_t bound) {
    const std::uint64_t range =
        static_cast<std::uint64_t>(std::mt19937::max()) + 1;
    const std::uint64_t limit = range - range % bound;
    std::uint64_t value = (*generator)();
    while (value >= limit) {
        value = (*generator)();
    }
    return static_cast<std::uint32_t>(value % bound);
}

void Shuffle(std::vector<Spot>* spots, std::mt19937* generator) {
    for (std::size_t i = spots->size(); i > 1; --i) {
        const std::size_t pick =
            BoundedRandom(generator, static_cast<std::uint32_t>(i));
        std::swap((*spots)[i - 1], (*spots)[pick]);
    }
}

}  // namespace

std::optional<RandomizeResult> Randomize(Game* game, unsigned int seed) {
    std::vector<Position> board_spots;
    std::vector<Spot> contents;
    for (int row = 0; row < game->rows(); ++row) {
        for (int col = 0; col < game->cols(); ++col) {
            const Spot spot = game->SpotAt(row, col);
            if (spot != Spot::kOffBoard) {
                board_spots.push_back(Position{row, col});
                contents.push_back(spot);
            }
        }
    }

    const std::vector<std::string> before = game->LayoutRows();
    std::mt19937 generator(seed);
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        std::vector<Spot> shuffled = contents;
        Shuffle(&shuffled, &generator);

        std::vector<std::string> layout = before;
        for (std::size_t i = 0; i < board_spots.size(); ++i) {
            const Position& spot = board_spots[i];
            layout[spot.row][spot.col] =
                shuffled[i] == Spot::kMarble ? kLayoutMarble : kLayoutEmpty;
        }
        if (layout == before) {
            continue;
        }

        Game candidate = *game;
        if (!candidate.ApplyLayout(layout) || !candidate.HasMoves()) {
            continue;
        }
        game->ApplyLayout(layout);

        RandomizeResult result;
        result.seed = seed;
        result.layout = std::move(layout);
        return result;
    }
    return std::nullopt;
}

}  // namespace marble