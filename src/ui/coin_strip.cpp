#include "coin_strip.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace showcase {

CCNode* coinStrip(int userCoins, bool pressed) {
  auto markers = CCNode::create();
  markers->setContentSize({32.f, 26.f});
  markers->setAnchorPoint({.5f, .5f});

  if (userCoins < 0) return markers;

  for (int index = 0; index < 3; ++index) {
    auto marker = CCSprite::createWithSpriteFrameName("usercoin_small01_001.png");
    auto active = index < std::clamp(userCoins, 0, 3);
    auto color = active ? ccColor3B{255, 255, 255} : ccColor3B{165, 165, 165};

    if (pressed) {
      color.r = static_cast<GLubyte>(color.r * .65f);
      color.g = static_cast<GLubyte>(color.g * .65f);
      color.b = static_cast<GLubyte>(color.b * .65f);
    }

    marker->setColor(color);
    marker->setOpacity(255);
    marker->setScale(.82f);
    marker->setPosition({8.f + index * 7.5f, 13.f});
    markers->addChild(marker);
  }

  return markers;
}

}
