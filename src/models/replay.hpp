#pragma once

#include <gdr/gdr.hpp>

#include "models/trajectory.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace showcase {

using Replay = gdr::Replay<>;

// An accepted replay as the server sends it, with its trajectory when it has one.
struct AcceptedReplay {
  Replay replay;
  std::optional<Trajectory> trajectory;
};

struct ReplaySummary {
  std::string id;
  int64_t score = 0;
  int64_t upvotes = 0;
  int64_t downvotes = 0;
  int userCoins = -1;
  std::string createdAt;
  bool hasTrajectory = false;
};

struct ReplayViews {
  std::vector<ReplaySummary> recommended;
  std::vector<ReplaySummary> newReplays;
  std::vector<ReplaySummary> top;
  std::vector<ReplaySummary> different;
  std::vector<ReplaySummary> mine;
};

}
