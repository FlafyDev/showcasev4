#pragma once

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "managers/drivers/auto_play_driver.hpp"
#include "managers/drivers/ghost_driver.hpp"
#include "managers/drivers/seeker_driver.hpp"
#include "models/replay.hpp"
#include "ui/showcase_menu.hpp"

#include <memory>
#include <optional>

namespace showcase {

// Handles recording, reporting and the attached replay's drivers (only for supported levels)
class $modify(ShowcasePlayLayer, PlayLayer) {
  struct Fields {
    std::unique_ptr<ShowcaseMenu> menu;
    std::optional<AcceptedReplay> replay;
    std::optional<AutoPlayDriver> autoPlay;
    std::optional<GhostDriver> ghost;
    std::optional<SeekerDriver> seeker;
    bool started = false;
    bool autoPlayPending = false;
  };

  static ShowcasePlayLayer* current();

  ShowcaseMenu* menu();
  void attachReplay(AcceptedReplay replay);
  // How far ahead of the player the ghost and the trail's end are, in ticks (0=off)
  void showGhost(uint32_t ghostLead, uint32_t trailLead);
  void setAutoPlay(bool enabled);
  bool autoPlaying();
  bool shouldRecord();
  bool shouldReport();

  bool init(GJGameLevel* level, bool dontCreateObjects);
  void setupHasCompleted();
  void onEnterTransitionDidFinish();
  void togglePracticeMode(bool enabled);
  void destroyPlayer(PlayerObject* player, GameObject* object);
  void resetLevel();
  void levelComplete();
  void resume();
  void resumeAndRestart(bool fromStart);
  void onQuit();

  void detachReplay();
  void loadBotReplay();
  void startPendingAutoPlay();
};

}
