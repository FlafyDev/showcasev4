#include "managers/drivers/auto_play_driver.hpp"
#include "managers/report.hpp"

#include <algorithm>
#include <vector>

namespace showcase {

AutoPlayDriver::AutoPlayDriver(Replay const& replay) : m_replay(&replay) {}

void AutoPlayDriver::enable() {
  m_enabled = true;
  ReportManager::get().dropSegment();
}

uint32_t AutoPlayDriver::seed() const {
  return m_replay->seed;
}

std::span<Replay::InputType const> AutoPlayDriver::inputsAt(uint32_t frame) const {
  auto const& replay = *m_replay;

  auto first = std::lower_bound(replay.inputs.begin(), replay.inputs.end(), frame,
    [](auto const& input, uint32_t target) { return input.frame < target; });
  auto last = first;
  while (last != replay.inputs.end() && last->frame == frame) ++last;

  return {first, static_cast<size_t>(last - first)};
}

}
