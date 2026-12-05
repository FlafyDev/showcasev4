#include "replay_popup.hpp"

#include "managers/auth.hpp"
#include "managers/client.hpp"
#include "ui/showcase_menu.hpp"
#include "managers/preferences.hpp"

using namespace geode::prelude;

namespace showcase {

ReplayPopup* ReplayPopup::create(LevelIdentity identity, std::string selectedID) {
  auto result = new ReplayPopup;
  if (result->init(std::move(identity), std::move(selectedID))) {
    result->autorelease();
    return result;
  }
  delete result;
  return nullptr;
}

bool ReplayPopup::init(LevelIdentity identity, std::string selectedID) {
  if (!Popup::init(440.f, 224.f)) return false;

  m_identity = std::move(identity);
  m_selectedID = std::move(selectedID);

  setTitle("Showcase", "goldFont.fnt", .7f, 12.f);

  m_view = ReplayPopupView::create({440.f - 50.f, 224.f - 56.f},
    {
      .selectView = [this](std::string view) { selectView(std::move(view)); },
      .choose = [this](size_t index) { chooseReplay(index); },
      .vote = [this](size_t index, int vote) { voteReplay(index, vote); },
    });
  m_mainLayer->addChildAtPosition(m_view, Anchor::Center, {0.f, -8.f});

  fetchViews();
  selectView("recommended");

  return true;
}

void ReplayPopup::selectView(std::string view) {
  m_activeView = std::move(view);
  m_view->setActiveView(m_activeView);

  if (m_activeView == "mine" && !AuthManager::get().accountID()) {
    m_view->showStatus("No account logged in");
    return;
  }

  if (m_replayViews) {
    auto const* replays = &m_replayViews->recommended;
    if (m_activeView == "new")
      replays = &m_replayViews->newReplays;
    else if (m_activeView == "top")
      replays = &m_replayViews->top;
    else if (m_activeView == "different")
      replays = &m_replayViews->different;
    else if (m_activeView == "mine")
      replays = &m_replayViews->mine;
    m_view->showReplays(m_identity.hash, *replays, m_selectedID);
    return;
  }

  m_view->showStatus("Finding replays...");
}

void ReplayPopup::fetchViews() {
  m_listRequest.spawn("Showcase replay lists", Client::get().listReplays(m_identity.hash),
    [this](Result<ReplayViews> result) {
      if (result.isErr()) {
        Notification::create("Failed to fetch replays", NotificationIcon::Error)->show();
        return;
      }
      m_replayViews = std::move(result).unwrap();
      selectView(m_activeView);
    });
}

void ReplayPopup::chooseReplay(size_t index) {
  if (index >= m_view->replays().size()) return;
  auto const& replay = m_view->replays()[index];
  preferences::setChosenReplay(m_identity.hash, replay.id);
  if (auto* menu = ShowcaseMenu::get()) menu->select(replay);
  onClose(nullptr);
}

void ReplayPopup::voteReplay(size_t index, int vote) {
  if (index >= m_view->replays().size()) return;

  auto replayID = m_view->replays()[index].id;
  m_voteRequest.spawn("Showcase replay vote", Client::get().vote(m_identity.hash, replayID, vote),
    [this](Result<> result) {
      if (result.isErr()) {
        Notification::create("Vote failed", NotificationIcon::Error)->show();
        return;
      }
      fetchViews();
      // The pause menu shows the selected replay's votes
      if (auto* menu = ShowcaseMenu::get()) menu->refresh();
    });
}

}
