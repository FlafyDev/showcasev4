#include "managers/drivers/ghost_driver.hpp"
#include "utils/tick.hpp"

using namespace geode::prelude;

namespace showcase {

GhostDriver::GhostDriver(PlayLayer* playLayer, Replay const& replay, Trajectory const* trajectory)
  : m_playLayer(playLayer), m_replay(&replay), m_trajectory(trajectory), m_enabled(trajectory) {}

void GhostDriver::attach() {
  auto* playLayer = m_playLayer;
  if (!m_enabled || !playLayer->m_player1->getParent()) {
    m_enabled = false;
    return;
  }

  // The replay may attach while paused, before the next tick
  m_tick = replayTick(playLayer);

  // Just below the real player
  auto* parent = playLayer->m_player1->getParent();
  m_z = playLayer->m_player1->getZOrder();
  m_ghosts[0] = GhostPlayer::create(playLayer, playLayer->m_player1, m_z - 1);

  auto twoPlayer = playLayer->m_levelSettings && playLayer->m_levelSettings->m_twoPlayerMode;
  m_trail = GhostTrail::create(*m_trajectory, *m_replay, twoPlayer);

  if (!m_ghosts[0] || !m_trail) {
    m_enabled = false;
    return;
  }

  m_trail->setID("ghost-trail"_spr);
  m_trail->setVisible(false);
  parent->addChild(m_trail, m_z - 2);
}

void GhostDriver::detach() {
  show(0, 0);
  if (m_trail) m_trail->removeFromParent();
  m_enabled = false;
}

void GhostDriver::show(uint32_t ghostLead, uint32_t trailLead) {
  if (!m_enabled) return;
  m_ghostLead = ghostLead;
  m_trailLead = trailLead;
  m_trail->setVisible(trailLead > 0);
  if (!ghostLead) {
    for (auto& player : m_ghosts) {
      if (player) player->hide();
    }
  }

  // Redraw now, since it can change while paused
  m_ghostAt.reset();
  m_trailFrom.reset();
  m_trailTo.reset();
  render(0.f);
}

void GhostDriver::update(uint32_t tick) {
  m_tick = tick;
}

void GhostDriver::render(float dt) {
  if (!m_enabled || !m_tick) return;
  auto const& trajectory = *m_trajectory;

  if (m_trailLead) {
    auto from = trajectory.indexAt(*m_tick);
    auto to = trajectory.indexAt(*m_tick + m_trailLead);
    if (from != m_trailFrom || to != m_trailTo) m_trail->show(from, to);
    m_trailFrom = from;
    m_trailTo = to;
  }

  if (m_ghostLead) {
    auto at = trajectory.indexAt(*m_tick + m_ghostLead);
    if (at != m_ghostAt) moveGhosts(at, dt);
    m_ghostAt = at;
  }
}

void GhostDriver::moveGhosts(size_t to, float dt) {
  auto const& trajectory = *m_trajectory;

  // if going back or jumping 240 ticks ahead, rebuilds the ghosts.
  auto rebuild = !m_ghostAt || to < *m_ghostAt || to - *m_ghostAt > 240;
  if (rebuild) {
    for (auto& ghost : m_ghosts) {
      if (ghost) ghost->reset();
    }
  }

  auto first = trajectory.firstTick + uint32_t(rebuild ? to / 240 * 240 : *m_ghostAt + 1);
  auto last = trajectory.firstTick + uint32_t(to);

  std::array<std::vector<VisualEvent>, 2> crossed;
  auto event = std::ranges::lower_bound(trajectory.events, first, {}, &VisualEvent::tick);
  for (; event != trajectory.events.end() && event->tick <= last; ++event) {
    crossed[event->player].push_back(*event);
  }

  auto const& sample = trajectory.samples[to];
  m_ghosts[0]->apply(sample.player1, crossed[0], dt);

  auto* playLayer = m_playLayer;
  if (sample.player2 && !m_ghosts[1]) {
    m_ghosts[1] = GhostPlayer::create(playLayer, playLayer->m_player2, m_z - 1);
  }

  if (!m_ghosts[1]) return;

  if (sample.player2) {
    m_ghosts[1]->apply(*sample.player2, crossed[1], dt);
  } else {
    m_ghosts[1]->hide();
  }
}

}
