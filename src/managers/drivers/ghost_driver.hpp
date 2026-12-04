#pragma once

#include <Geode/Geode.hpp>

#include "ui/ghost_player.hpp"
#include "ui/ghost_trail.hpp"

#include <array>
#include <optional>

namespace showcase {

class ReplaySession;

class GhostDriver {
 public:
  explicit GhostDriver(ReplaySession* session, bool enabled);
  GhostDriver(GhostDriver const&) = delete;
  GhostDriver& operator=(GhostDriver const&) = delete;

  void attach();
  void update(uint32_t tick);
  void render(float dt);

  bool enabled() const {
    return m_enabled;
  }

 private:
  void moveGhosts(size_t to, float dt);

  ReplaySession* m_session;
  bool m_enabled;
  int m_z = 0;
  std::array<std::optional<GhostPlayer>, 2> m_ghosts;
  GhostTrail* m_trail = nullptr;
  std::optional<uint32_t> m_tick;
  std::optional<size_t> m_shownFrom;
  std::optional<size_t> m_shownTo;
};

}
