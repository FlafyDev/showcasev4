#pragma once

#include <Geode/Geode.hpp>

#include "models/level.hpp"
#include "models/replay.hpp"

#include <optional>

namespace showcase {

struct ShowcasePlayLayer;

// What the pause menu shows for the level being played
class ShowcaseMenu {
 public:
  ShowcaseMenu(ShowcasePlayLayer* level, LevelIdentity identity);
  ShowcaseMenu(ShowcasePlayLayer* level, AcceptedReplay botReplay);
  ShowcaseMenu(ShowcaseMenu const&) = delete;
  ShowcaseMenu& operator=(ShowcaseMenu const&) = delete;

  static ShowcaseMenu* get();

  // Changes whenever anything the pause menu shows changes
  uint32_t revision() const {
    return m_revision;
  }
  void changed() {
    ++m_revision;
  }
  LevelIdentity const& identity() const {
    return m_identity;
  }
  ReplaySummary const* selected() const {
    return m_selected ? &*m_selected : nullptr;
  }

  // Downloads the replay and attaches it, replacing the current one
  void select(ReplaySummary const& replay);
  void refresh();
  void setAutoPlay(bool enabled);
  void cycleGhostLead();
  void cycleTrailLead();

 private:
  void attach(AcceptedReplay replay);
  void showGhost();

  ShowcasePlayLayer* m_level;
  LevelIdentity m_identity;
  std::optional<ReplaySummary> m_selected;
  uint32_t m_revision = 0;
  geode::async::TaskHolder<geode::Result<ReplayViews>> m_listRequest;
  geode::async::TaskHolder<geode::Result<AcceptedReplay>> m_replayRequest;
};

}
