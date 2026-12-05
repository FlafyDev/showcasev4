#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include "models/level.hpp"
#include "models/replay.hpp"
#include "ui/replay_popup_view.hpp"

#include <optional>

namespace showcase {

class ReplayPopup final : public geode::Popup {
 public:
  static ReplayPopup* create(LevelIdentity identity, std::string selectedID);

 protected:
  bool init(LevelIdentity identity, std::string selectedID);

 private:
  LevelIdentity m_identity;
  std::string m_selectedID;
  ReplayPopupView* m_view = nullptr;
  std::optional<ReplayViews> m_replayViews;
  std::string m_activeView = "recommended";
  geode::async::TaskHolder<geode::Result<ReplayViews>> m_listRequest;
  geode::async::TaskHolder<geode::Result<>> m_voteRequest;

  void selectView(std::string view);
  void fetchViews();
  void chooseReplay(size_t index);
  void voteReplay(size_t index, int vote);
};

}
