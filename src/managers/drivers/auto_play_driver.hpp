#pragma once

#include <Geode/Geode.hpp>
#include <models/replay.hpp>

#include <cstdint>
#include <span>

namespace showcase {

class AutoPlayDriver {
 public:
  explicit AutoPlayDriver(Replay const& replay);
  AutoPlayDriver(AutoPlayDriver const&) = delete;
  AutoPlayDriver& operator=(AutoPlayDriver const&) = delete;

  uint32_t seed() const;
  std::span<Replay::InputType const> inputsAt(uint32_t frame) const;

  bool enabled() const {
    return m_enabled;
  };
  // this drops the open segment if there is one because we should never report an auto-played segments
  void enable();
  void disable() {
    m_enabled = false;
  };

 private:
  Replay const* m_replay;
  bool m_enabled = false;
};

}
