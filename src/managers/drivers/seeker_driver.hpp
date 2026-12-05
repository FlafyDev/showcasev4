#pragma once

#include <Geode/Geode.hpp>

#include "managers/drivers/auto_play_driver.hpp"

namespace showcase {

class SeekerDriver {
 public:
  SeekerDriver(PlayLayer* playLayer, AutoPlayDriver& autoPlay);
  ~SeekerDriver();
  SeekerDriver(SeekerDriver const&) = delete;
  SeekerDriver& operator=(SeekerDriver const&) = delete;

  void onPlayLayerPause(PauseLayer* pauseLayer);
  void startSeek(float targetPercent);
  void captureTarget();
  void endSeek();
  void terminateSeek();
  bool fastForwarding() const;
  bool seeking() const;
  bool targetCaptured() const;
  bool reachedSeekingTarget() const;

 private:
  PlayLayer* m_playLayer;
  AutoPlayDriver* m_autoPlay;
  friend class ProgressBarTouchLayer;

  cocos2d::CCNode* m_overlay = nullptr;
  bool m_seeking = false;
  bool m_targetCaptured = false;
  float m_targetPercent = 0.f;
};

}
