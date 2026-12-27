#pragma once

#include <Geode/Geode.hpp>

#include "models/replay.hpp"
#include "models/trajectory.hpp"

#include <array>
#include <optional>
#include <vector>

namespace showcase {

class GhostTrail : public cocos2d::CCNode {
 public:
  // `twoPlayer` - means the level is 2 players (there are 2 jump buttons that do different things, not just any dual)
  static GhostTrail* create(Trajectory const& trajectory, Replay const& replay, bool twoPlayer);

  void show(
    size_t from, size_t to, std::optional<cocos2d::CCRect> view = std::nullopt, size_t step = 1);

 private:
  bool init(Trajectory const& trajectory, Replay const& replay, bool twoPlayer);
  bool createTexture();

  Trajectory const* m_trajectory = nullptr;
  // Jump held per player and sample
  std::array<std::vector<bool>, 2> m_holding;
  cocos2d::CCRenderTexture* m_texture = nullptr;
  geode::Ref<cocos2d::CCDrawNode> m_shape;
};

}
