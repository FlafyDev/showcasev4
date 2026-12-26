#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

namespace showcase {

class BotPopup final : public geode::Popup {
 public:
  static BotPopup* create();

 protected:
  bool init() override;

 private:
  CCMenuItemSpriteExtra* m_trailBtn = nullptr;

  void onTrail(cocos2d::CCObject* sender);
  void onDelete(cocos2d::CCObject* sender);
};

}
