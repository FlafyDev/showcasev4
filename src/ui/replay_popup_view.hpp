#pragma once

#include <Geode/Geode.hpp>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "models/replay.hpp"

namespace showcase {

struct ReplayPopupActions {
  std::function<void(std::string)> selectView;
  std::function<void(size_t)> choose;
  std::function<void(size_t, int)> vote;
};

class ReplayPopupView final : public cocos2d::CCNode {
 public:
  static ReplayPopupView* create(cocos2d::CCSize size, ReplayPopupActions actions);

  void setActiveView(std::string const& view);
  void showStatus(std::string const& message);
  void showReplays(std::string const& levelHash, std::vector<ReplaySummary> replays,
    std::string const& selectedID);
  std::vector<ReplaySummary> const& replays() const;

 private:
  static constexpr std::array<char const*, 5> views{
    "recommended", "top", "new", "different", "mine"};

  ReplayPopupActions m_actions;
  cocos2d::CCMenu* m_tabs = nullptr;
  std::vector<cocos2d::CCMenuItemSprite*> m_tabButtons;
  std::vector<ButtonSprite*> m_tabFaces;
  std::vector<ButtonSprite*> m_tabPressedFaces;
  cocos2d::CCNode* m_replayPanel = nullptr;
  cocos2d::CCNode* m_list = nullptr;
  cocos2d::CCLabelBMFont* m_status = nullptr;
  std::vector<ReplaySummary> m_replays;
  std::optional<size_t> m_selected;

  bool init(cocos2d::CCSize size, ReplayPopupActions actions);
  cocos2d::CCNode* buildReplayPanel(cocos2d::CCSize size);
  cocos2d::CCNode* buildReplayRow(
    std::string const& levelHash, ReplaySummary const& replay, size_t index);

  void onSelectView(cocos2d::CCObject* sender);
  void onChoose(cocos2d::CCObject* sender);
  void onVote(cocos2d::CCObject* sender);
};

}
