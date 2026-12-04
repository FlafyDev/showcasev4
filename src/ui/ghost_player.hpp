#pragma once

#include <Geode/Geode.hpp>

#include "models/trajectory.hpp"

#include <optional>
#include <span>

namespace showcase {

class GhostPlayer {
 public:
  static std::optional<GhostPlayer> create(PlayLayer* playLayer, PlayerObject* localPlayer, int z);

  void apply(PlayerState const& state, std::span<VisualEvent const> events, float dt);
  void reset();
  void hide();

 private:
  explicit GhostPlayer(PlayerObject* player) : m_player(player) {}
  void setMode(GameMode mode);
  void setTrailActive(bool active, PlayerState const& state);

  PlayerObject* m_player;
  std::optional<GameMode> m_mode;
  std::optional<bool> m_mini;
  std::optional<bool> m_regularTrailVisible;  // Hidden while spider
  Locomotion m_locomotion = Locomotion::None;
  bool m_trailActive = false;
  bool m_trailBroken = false;  // For example, by a teleport
};

}
