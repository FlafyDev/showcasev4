#pragma once

#include <Geode/Geode.hpp>

#include "ui/showcase_menu.hpp"

#include <optional>

namespace showcase {

// Showcase's row at the bottom left of the pause menu
class PauseControls final : public cocos2d::CCNode {
 public:
  static void add(PauseLayer* pauseLayer, ShowcaseMenu* menu);

 private:
  bool init(cocos2d::CCPoint origin);
  void update(float) override;
  void rebuild(ShowcaseMenu& menu);

  void onToggle(cocos2d::CCObject* sender);
  void onReplay(cocos2d::CCObject* sender);

  // Left edge of the first toggle, bottom of the pause menu's box
  cocos2d::CCPoint m_origin;
  cocos2d::CCMenu* m_menu = nullptr;
  cocos2d::CCNode* m_labels = nullptr;
  std::optional<uint32_t> m_revision;
};

}
