#include "ui/ghost_player.hpp"

using namespace geode::prelude;

namespace showcase {

namespace {
constexpr GLubyte kGhostOpacity = 128;

// BEFORE USING ensure that the action actually handles m_gameLayer being null
template <class Action>
void withoutLevelEvents(PlayerObject* player, Action action) {
  auto* gameLayer = std::exchange(player->m_gameLayer, nullptr);
  action();
  player->m_gameLayer = gameLayer;
}

void setOpacityTree(CCNode* node, GLubyte opacity) {
  if (auto* rgba = typeinfo_cast<CCRGBAProtocol*>(node)) rgba->setOpacity(opacity);
  for (auto* child : CCArrayExt<CCNode*>(node->getChildren())) setOpacityTree(child, opacity);
}
}

// Inspired by AttemptPlaybackMod's ghost code
std::optional<GhostPlayer> GhostPlayer::create(
  PlayLayer* playLayer, PlayerObject* localPlayer, int z) {
  if (!localPlayer || !localPlayer->getParent()) return std::nullopt;

  auto* manager = GameManager::sharedState();
  auto* player = PlayerObject::create(manager->getPlayerFrame(), manager->getPlayerShip(),
    playLayer, playLayer->m_objectLayer, false);
  if (!player) return std::nullopt;

  player->setID("ghost"_spr);
  player->disablePlayerControls();
  player->setVisible(false);
  player->m_playEffects = true;
  player->setColor(localPlayer->getColor());
  player->setSecondColor(localPlayer->getSecondColor());
  localPlayer->getParent()->addChild(player, z);

  // Draw the wave trail with the local player's.
  auto* trail = player->m_waveTrail;
  auto* localTrail = localPlayer->m_waveTrail;
  if (trail && localTrail && localTrail->getParent() &&
      trail->getParent() != localTrail->getParent()) {
    trail->retain();
    trail->removeFromParentAndCleanup(false);
    localTrail->getParent()->addChild(trail);
    trail->release();
    trail->setPosition({0.f, 0.f});
    trail->setAnchorPoint({0.f, 0.f});
    trail->setScale(1.f);
    trail->setRotation(0.f);
  }
  if (trail && localTrail) trail->setColor(localTrail->getColor());

  setOpacityTree(player, kGhostOpacity);
  return GhostPlayer(player);
}

void GhostPlayer::setMode(GameMode mode) {
  if (m_mode == mode) return;
  auto* manager = GameManager::sharedState();

  m_player->toggleFlyMode(false, true);
  m_player->toggleBirdMode(false, true);
  m_player->toggleRollMode(false, true);
  m_player->toggleDartMode(false, true);
  m_player->toggleRobotMode(false, true);
  m_player->toggleSpiderMode(false, true);
  m_player->toggleSwingMode(false, true);

  switch (mode) {
    case GameMode::Cube:
      m_player->updatePlayerFrame(manager->getPlayerFrame());
      break;
    case GameMode::Ship:
      m_player->toggleFlyMode(true, true);
      m_player->updatePlayerShipFrame(manager->getPlayerShip());
      m_player->updatePlayerFrame(manager->getPlayerFrame());
      break;
    case GameMode::Ball:
      m_player->toggleRollMode(true, true);
      m_player->updatePlayerRollFrame(manager->getPlayerBall());
      break;
    case GameMode::Ufo:
      m_player->toggleBirdMode(true, true);
      m_player->updatePlayerBirdFrame(manager->getPlayerBird());
      m_player->updatePlayerFrame(manager->getPlayerFrame());
      break;
    case GameMode::Wave:
      m_player->toggleDartMode(true, true);
      m_player->updatePlayerDartFrame(manager->getPlayerDart());
      break;
    case GameMode::Robot:
      m_player->toggleRobotMode(true, true);
      m_player->updatePlayerRobotFrame(manager->getPlayerRobot());
      break;
    case GameMode::Spider:
      m_player->toggleSpiderMode(true, true);
      m_player->updatePlayerSpiderFrame(manager->getPlayerSpider());
      break;
    case GameMode::Swing:
      m_player->toggleSwingMode(true, true);
      m_player->updatePlayerSwingFrame(manager->getPlayerSwing());
      break;
  }

  // Spiders don't leave the regular trail.
  if (auto* trail = m_player->m_regularTrail) {
    if (mode == GameMode::Spider) {
      m_regularTrailVisible = trail->isVisible();
      trail->setVisible(false);
    } else if (m_regularTrailVisible) {
      trail->setVisible(*m_regularTrailVisible);
      m_regularTrailVisible.reset();
    }
  }

  m_mode = mode;
  m_locomotion = Locomotion::None;
  setOpacityTree(m_player, kGhostOpacity);
}

void GhostPlayer::setTrailActive(bool active, PlayerState const& state) {
  auto* trail = m_player->m_waveTrail;
  if (!trail || active == m_trailActive) return;
  trail->reset();
  trail->setVisible(active);
  trail->setOpacity(active ? kGhostOpacity : 0);
  trail->setZOrder(-3);
  trail->m_waveSize = state.waveSize;
  m_trailActive = active;
  m_trailBroken = false;
}

void GhostPlayer::apply(PlayerState const& state, std::span<VisualEvent const> events, float dt) {
  setMode(state.mode);

  m_player->setPosition({state.x, state.y});
  m_player->setRotation(state.rotation);

  if (m_mini != state.mini) {
    // updatePlayerScale is needed right after togglePlayerScale because it stops scale tweens that
    // the actual ghost player object sometimes produces
    m_player->togglePlayerScale(state.mini, true);
    m_player->updatePlayerScale();
    m_mini = state.mini;
  }

  bool sideways = state.gameplayRotation % 2;
  m_player->m_isGoingLeft = state.gameplayRotation == 1 || state.gameplayRotation == 2;
  if (m_player->m_isSideways != sideways) m_player->rotateGameplayOnly(sideways);
  m_player->m_stateFlipGravity = 0;
  m_player->m_dashAngle = state.dashAngle;

  withoutLevelEvents(m_player, [&] {
    if (m_player->m_isUpsideDown != state.gravityInverted) {
      m_player->flipGravity(state.gravityInverted, true);
    }

    if (m_player->m_isDashing != state.dashing) {
      if (state.dashing) {
        m_player->startDashing(nullptr);
      } else {
        m_player->stopDashing();
      }
    }
  });

  auto wave = state.mode == GameMode::Wave && state.visible;
  if (wave) setTrailActive(true, state);

  auto* trail = m_player->m_waveTrail;
  for (auto const& event : events) {
    switch (event.type) {
      case VisualEventType::ModeChanged:
        setTrailActive(event.mode == GameMode::Wave, state);
        break;
      case VisualEventType::Teleported:
        if (!m_trailActive) break;

        trail->stopStroke();
        m_trailBroken = true;
        break;
      case VisualEventType::WavePoint: {
        if (!m_trailActive) break;

        if (m_trailBroken) {
          trail->reset();
          trail->resumeStroke();
          m_trailBroken = false;
        }

        if (!trail->m_pointArray) break;
        auto* last = static_cast<PointNode*>(trail->m_pointArray->lastObject());
        if (!last || (event.goingLeft ? event.x <= last->m_point.x : event.x >= last->m_point.x)) {
          trail->addPoint({event.x, event.y});
        }

        break;
      }
      default:
        break;
    }
  }

  auto walking =
    !state.dashing && (state.mode == GameMode::Robot || state.mode == GameMode::Spider);
  auto locomotion = walking ? state.locomotion : Locomotion::None;
  if (locomotion != m_locomotion && locomotion != Locomotion::None) {
    auto* sprite =
      state.mode == GameMode::Robot ? m_player->m_robotSprite : m_player->m_spiderSprite;
    char const* animations[] = {"", "idle01", "run", "jump_loop", "fall_loop"};
    if (sprite) sprite->runAnimation(animations[static_cast<int>(locomotion)]);
    setOpacityTree(m_player, kGhostOpacity);
  }
  m_locomotion = locomotion;

  setTrailActive(wave, state);
  if (wave && trail) {
    trail->m_waveSize = state.waveSize;
    trail->updateStroke(dt);
  }
  m_player->m_isHidden = !state.visible;
  m_player->setVisible(state.visible);
}

void GhostPlayer::hide() {
  m_player->m_isHidden = true;
  m_player->setVisible(false);
  if (m_player->m_isDashing) withoutLevelEvents(m_player, [&] { m_player->stopDashing(); });
  if (auto* trail = m_player->m_waveTrail) {
    trail->reset();
    trail->setVisible(false);
  }
  m_trailActive = false;
  m_trailBroken = false;
}

void GhostPlayer::reset() {
  hide();
  if (m_regularTrailVisible) m_player->m_regularTrail->setVisible(*m_regularTrailVisible);

  m_regularTrailVisible.reset();
  m_mode.reset();
  m_mini.reset();
  m_locomotion = Locomotion::None;
}

}
