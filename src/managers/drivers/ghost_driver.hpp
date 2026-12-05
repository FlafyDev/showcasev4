#pragma once

#include <Geode/Geode.hpp>

#include "models/replay.hpp"
#include "ui/ghost_player.hpp"
#include "ui/ghost_trail.hpp"

#include <array>
#include <optional>

namespace showcase {

class GhostDriver {
 public:
  GhostDriver(PlayLayer* playLayer, Replay const& replay, Trajectory const* trajectory);
  GhostDriver(GhostDriver const&) = delete;
  GhostDriver& operator=(GhostDriver const&) = delete;

  void attach();
  void detach();
  // How far ahead of the player each is, in ticks (0=off)
  void show(uint32_t ghostLead, uint32_t trailLead);
  void update(uint32_t tick);
  void render(float dt);

  bool enabled() const {
    return m_enabled;
  }

 private:
  void moveGhosts(size_t to, float dt);

  PlayLayer* m_playLayer;
  Replay const* m_replay;
  Trajectory const* m_trajectory;
  bool m_enabled;
  uint32_t m_ghostLead = 0;
  uint32_t m_trailLead = 0;
  int m_z = 0;
  std::array<std::optional<GhostPlayer>, 2> m_ghosts;
  GhostTrail* m_trail = nullptr;
  std::optional<uint32_t> m_tick;
  std::optional<size_t> m_ghostAt;
  std::optional<size_t> m_trailFrom;
  std::optional<size_t> m_trailTo;
};

}
