#include "showcase_menu.hpp"

#include "hooks/play_layer.hpp"
#include "managers/client.hpp"
#include "managers/preferences.hpp"

#include <algorithm>
#include <initializer_list>

using namespace geode::prelude;

namespace showcase {

namespace {
ReplaySummary const* findReplay(ReplayViews const& views, std::string const& id) {
  for (auto const* list :
    {&views.recommended, &views.top, &views.newReplays, &views.different, &views.mine}) {
    auto replay = std::ranges::find(*list, id, &ReplaySummary::id);
    if (replay != list->end()) return &*replay;
  }

  return nullptr;
}

uint32_t nextLead(std::initializer_list<uint32_t> steps, uint32_t current) {
  auto step = std::ranges::find(steps, current);
  return step == steps.end() || step + 1 == steps.end() ? 0 : *(step + 1);
}
}

ShowcaseMenu::ShowcaseMenu(ShowcasePlayLayer* level, LevelIdentity identity)
  : m_level(level), m_identity(std::move(identity)) {
  refresh();
}

ShowcaseMenu::ShowcaseMenu(ShowcasePlayLayer* level, AcceptedReplay botReplay)
  : m_level(level), m_selected(ReplaySummary{.hasTrajectory = true}) {
  attach(std::move(botReplay));
}

ShowcaseMenu* ShowcaseMenu::get() {
  auto* level = ShowcasePlayLayer::current();
  return level ? level->menu() : nullptr;
}

void ShowcaseMenu::refresh() {
  m_listRequest.spawn("Showcase replay list", Client::get().listReplays(m_identity.hash),
    [this](Result<ReplayViews> result) {
      if (result.isErr()) {
        log::warn(
          "Replay list for level content {} failed: {}", m_identity.hash, result.unwrapErr());
        return;
      }

      auto views = std::move(result).unwrap();

      // Already selected, only its counts may have changed (if can't find, we keep the old info)
      if (m_selected) {
        if (auto const* replay = findReplay(views, m_selected->id)) m_selected = *replay;
        ++m_revision;
        return;
      }

      auto chosen = preferences::chosenReplay(m_identity.hash);
      auto const* replay = chosen ? findReplay(views, *chosen) : nullptr;
      if (!replay && !views.recommended.empty()) replay = &views.recommended.front();
      if (replay) select(*replay);
    });
}

void ShowcaseMenu::select(ReplaySummary const& replay) {
  if (m_selected && m_selected->id == replay.id) return;
  m_selected = replay;
  ++m_revision;

  m_replayRequest.spawn("Showcase replay download",
    Client::get().replay(m_identity.hash, replay.id),
    [this, id = replay.id](Result<AcceptedReplay> result) {
      if (result.isErr()) {
        log::warn("Replay {} for level content {} download failed: {}", id, m_identity.hash,
          result.unwrapErr());
        Notification::create("Failed to download replay", NotificationIcon::Error)->show();
        // So choosing it again retries
        m_selected.reset();
        ++m_revision;
        return;
      }

      attach(std::move(result).unwrap());
    });
}

void ShowcaseMenu::attach(AcceptedReplay replay) {
  m_level->attachReplay(std::move(replay));
  showGhost();
  // A new replay plays from the beginning
  if (preferences::autoPlay()) m_level->setAutoPlay(true);
  ++m_revision;
}

void ShowcaseMenu::setAutoPlay(bool enabled) {
  preferences::setAutoPlay(enabled);
  m_level->setAutoPlay(enabled);
  ++m_revision;
}

void ShowcaseMenu::cycleGhostLead() {
  preferences::setGhostLead(nextLead({0, 120, 168, 240}, preferences::ghostLead()));
  showGhost();
  ++m_revision;
}

void ShowcaseMenu::cycleTrailLead() {
  preferences::setTrailLead(nextLead({0, 120, 168, 240, 480}, preferences::trailLead()));
  showGhost();
  ++m_revision;
}

void ShowcaseMenu::showGhost() {
  m_level->showGhost(preferences::ghostLead(), preferences::trailLead());
}

}
