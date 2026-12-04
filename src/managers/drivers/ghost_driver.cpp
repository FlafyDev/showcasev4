#include "managers/drivers/ghost_driver.hpp"
#include "managers/session.hpp"

using namespace geode::prelude;

namespace showcase {

namespace {
constexpr uint32_t kLeadTicks = 120;
}

GhostDriver::GhostDriver(ReplaySession* session, bool enabled)
  : m_session(session), m_enabled(enabled && session->m_trajectory) {}

void GhostDriver::attach() {
  auto* playLayer = m_session->m_playLayer;
  if (!m_enabled || !playLayer->m_player1->getParent()) {
    m_enabled = false;
    return;
  }

  // Just below the real player
  auto* parent = playLayer->m_player1->getParent();
  m_z = playLayer->m_player1->getZOrder();
  m_ghosts[0] = GhostPlayer::create(playLayer, playLayer->m_player1, m_z - 1);

  auto twoPlayer = playLayer->m_levelSettings && playLayer->m_levelSettings->m_twoPlayerMode;
  m_trail = GhostTrail::create(*m_session->m_trajectory, m_session->m_replay, twoPlayer);

  if (!m_ghosts[0] || !m_trail) {
    m_enabled = false;
    return;
  }

  m_trail->setID("ghost-trail"_spr);
  parent->addChild(m_trail, m_z - 2);
}

void GhostDriver::update(uint32_t tick) {
  m_tick = tick;
}

void GhostDriver::render(float dt) {
  if (!m_enabled || !m_tick) return;
  auto const& trajectory = *m_session->m_trajectory;

  auto from = trajectory.indexAt(*m_tick);
  auto to = trajectory.indexAt(*m_tick + kLeadTicks);

  if (from != m_shownFrom || to != m_shownTo) m_trail->show(from, to);
  if (to != m_shownTo) moveGhosts(to, dt);

  m_shownFrom = from;
  m_shownTo = to;
}

void GhostDriver::moveGhosts(size_t to, float dt) {
  auto const& trajectory = *m_session->m_trajectory;

  // if going back or jumping 240 ticks ahead, rebuilds the ghosts.
  auto rebuild = !m_shownTo || to < *m_shownTo || to - *m_shownTo > 240;
  if (rebuild) {
    for (auto& ghost : m_ghosts) {
      if (ghost) ghost->reset();
    }
  }

  auto first = trajectory.firstTick + uint32_t(rebuild ? to / 240 * 240 : *m_shownTo + 1);
  auto last = trajectory.firstTick + uint32_t(to);

  std::array<std::vector<VisualEvent>, 2> crossed;
  auto event = std::ranges::lower_bound(trajectory.events, first, {}, &VisualEvent::tick);
  for (; event != trajectory.events.end() && event->tick <= last; ++event) {
    crossed[event->player].push_back(*event);
  }

  auto const& sample = trajectory.samples[to];
  m_ghosts[0]->apply(sample.player1, crossed[0], dt);

  auto* playLayer = m_session->m_playLayer;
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
