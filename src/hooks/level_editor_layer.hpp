#pragma once

#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/ui/BoxedLabel.hpp>

#include "models/bot.hpp"
#include "models/replay.hpp"
#include "ui/ghost_trail.hpp"

#include <optional>
#include <string>

namespace showcase {

class $modify(ShowcaseEditorLayer, LevelEditorLayer) {
  struct Fields {
    std::optional<BotRequestStatus> request;
    CCMenuItemSpriteExtra* botButtonUI = nullptr;
    bool buttonLoading = false;
    geode::BoxedLabel* botStatusUI = nullptr;
    std::optional<AcceptedReplay> botReplay;
    GhostTrail* botTrail = nullptr;
    cocos2d::CCRect lastBotTrailView;
    geode::async::TaskHolder<geode::Result<BotRequestStatus>> startTask;
    geode::async::TaskHolder<geode::Result<BotRequestStatus>> pollTask;
  };

  static ShowcaseEditorLayer* get();

  bool init(GJGameLevel* level, bool noUI);

  bool botRequestInProgress();
  void startBotRequest();
  void stopBotRequest();

  void createBotButton();
  void createBotStatus();
  void onBotButton(cocos2d::CCObject* sender);
  void pollBot(float);
  void handleBotRequestStatus(BotRequestStatus request);
  void finishBotRequest(std::string const& message);
  void showBotStatus(std::string const& text);
  void clearBotStatus(float);
  void updateBotButton();

  void showBotReplay(geode::ByteVector const& data);
  void clearBotReplay();
  void updateBotTrailRender(float);
};

}
