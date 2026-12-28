#include "play_layer.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "managers/auth.hpp"
#include "managers/client.hpp"
#include "managers/preferences.hpp"
#include "managers/recorder.hpp"
#include "managers/report.hpp"
#include "models/level.hpp"
#include "ui/pause_controls.hpp"
#include "utils/random.hpp"
#include "utils/tick.hpp"

#include <limits>

using namespace geode::prelude;

namespace showcase {

namespace {
constexpr float FASTFORWARD_UPDATE_MULTIPLIER = GEODE_DESKTOP(16.f) GEODE_MOBILE(8.f);

// Haven't actually done any research on whether this is what defines all randomness in a level :p
// I also don't know whether I'm invoking it at the correct times. (For example, I don't know if
// applying the same seed after restarting causes same level behaviour)
void seedGame(uint32_t seed) {
  GameToolbox::fast_srand(seed);
}

bool isValidLevel(GJBaseGameLayer const* layer) {
  return layer && layer->m_level && layer->m_level->m_levelType == GJLevelType::Saved &&
         !layer->m_level->m_levelNotDownloaded && !layer->m_isPlatformer;
}

// A run from a Start Pos (the game's "Testmode") does not start at the beginning of the level.
// Showcase verifies every replay from the beginning, so such runs are never accepted.
bool startsFromStartPos(GJBaseGameLayer const* layer) {
  return layer->m_startPosObject != nullptr || layer->m_isTestMode;
}

arc::Future<Result<>> submitReplay(LevelIdentity identity, std::vector<uint8_t> bytes) {
  auto observed = co_await Client::get().observe(identity);
  if (observed.isErr()) co_return Err(observed.unwrapErr());

  if (observed.unwrap()) {
    auto uploaded = co_await Client::get().upload(identity);
    if (uploaded.isErr()) co_return Err(uploaded.unwrapErr());
  }
  co_return co_await Client::get().submit(identity.hash, std::move(bytes));
}

void submitReplayWrapper(LevelIdentity identity, std::vector<uint8_t> bytes) {
  async::spawn(submitReplay(std::move(identity), std::move(bytes)), [](Result<> result) {
    if (result.isOk()) {
      log::info("Replay submitted for verification");
    } else {
      log::warn("Replay submission failed: {}", result.unwrapErr());
    }
  });
}

ShowcasePlayLayer* playing(GJBaseGameLayer* layer) {
  auto* level = ShowcasePlayLayer::current();
  return static_cast<GJBaseGameLayer*>(level) == layer ? level : nullptr;
}
}

class $modify(ShowcaseBaseLayer, GJBaseGameLayer) {
  void update(float dt) {
    auto* level = playing(this);
    auto* seeker = level && level->m_fields->seeker ? &*level->m_fields->seeker : nullptr;
    if (seeker && seeker->fastForwarding()) dt *= FASTFORWARD_UPDATE_MULTIPLIER;

    GJBaseGameLayer::update(dt);

    if (!seeker) return;
    if (seeker->targetCaptured()) seeker->endSeek();
    level->m_fields->ghost->render(dt);
  }

  void handleButton(bool down, int button, bool playerOne) {
    if (auto* level = playing(this); level && button == 1 && level->shouldRecord()) {
      RecorderManager::get().input(replayTick(this), playerOne, down);
    }
    GJBaseGameLayer::handleButton(down, button, playerOne);
  }

  void processCommands(float dt, bool halfTick, bool lastTick) {
    GJBaseGameLayer::processCommands(dt, halfTick, lastTick);

    auto* level = playing(this);
    if (!level || !level->m_fields->replay) return;

    auto tick = replayTick(this);
    level->m_fields->ghost->update(tick);

    if (auto& seeker = *level->m_fields->seeker; seeker.reachedSeekingTarget()) {
      seeker.captureTarget();
    }

    if (level->autoPlaying()) {
      for (auto const& input : level->m_fields->autoPlay->inputsAt(tick)) {
        GJBaseGameLayer::handleButton(input.down, input.button, !input.player2);
      }
    }
  }
};

ShowcasePlayLayer* ShowcasePlayLayer::current() {
  return static_cast<ShowcasePlayLayer*>(PlayLayer::get());
}

ShowcaseMenu* ShowcasePlayLayer::menu() {
  return m_fields->menu.get();
}

void ShowcasePlayLayer::attachReplay(AcceptedReplay replay) {
  detachReplay();

  auto& attached = m_fields->replay.emplace(std::move(replay));
  auto& autoPlay = m_fields->autoPlay.emplace(attached.replay);
  m_fields->seeker.emplace(this, autoPlay);
  auto* trajectory = attached.trajectory ? &*attached.trajectory : nullptr;
  m_fields->ghost.emplace(this, attached.replay, trajectory).attach();
}

void ShowcasePlayLayer::detachReplay() {
  if (m_fields->ghost) m_fields->ghost->detach();
  m_fields->ghost.reset();
  m_fields->seeker.reset();
  m_fields->autoPlay.reset();
  m_fields->replay.reset();
}

void ShowcasePlayLayer::showGhost(uint32_t ghostLead, uint32_t trailLead) {
  if (m_fields->ghost) m_fields->ghost->show(ghostLead, trailLead);
}

void ShowcasePlayLayer::setAutoPlay(bool enabled) {
  m_fields->autoPlayPending = enabled;
  if (!enabled && m_fields->autoPlay) {
    // A seek plays with auto play
    m_fields->seeker->terminateSeek();
    m_fields->autoPlay->disable();
  }
  if (enabled && !m_isPaused) startPendingAutoPlay();
}

bool ShowcasePlayLayer::autoPlaying() {
  return m_fields->autoPlay && m_fields->autoPlay->enabled();
}

// Auto play must replay from the beginning, in practice mode
void ShowcasePlayLayer::startPendingAutoPlay() {
  if (!m_fields->autoPlayPending || !m_fields->autoPlay) return;
  m_fields->autoPlayPending = false;
  // Seeking already plays the replay from the beginning
  if (m_fields->seeker->seeking()) return;

  m_fields->autoPlay->enable();
  // Before the first attempt, `onEnterTransitionDidFinish` turns practice mode on
  if (!m_fields->started) return;

  if (!m_isPracticeMode) togglePracticeMode(true);
  removeAllCheckpoints();
  resetLevel();
}

bool ShowcasePlayLayer::shouldRecord() {
  return Mod::get()->getSettingValue<bool>("auto-submit") && !autoPlaying() &&
         AuthManager::get().accountID() && isValidLevel(this) && !m_isPracticeMode &&
         !startsFromStartPos(this);
}

bool ShowcasePlayLayer::shouldReport() {
  return Mod::get()->getSettingValue<bool>("share-attempts") && !autoPlaying() &&
         AuthManager::get().accountID() && isValidLevel(this);
}

bool ShowcasePlayLayer::init(GJGameLevel* level, bool dontCreateObjects) {
  ReportManager::get().terminateSession();
  RecorderManager::get().clear();

  if (!PlayLayer::init(level, dontCreateObjects)) return false;

  return true;
}

void ShowcasePlayLayer::setupHasCompleted() {
  PlayLayer::setupHasCompleted();

  // Replays always start at the beginning of a classic online level
  if (isValidLevel(this) && !startsFromStartPos(this)) {
    if (auto identity = getLevelIdentity(m_level); identity.isOk()) {
      m_fields->menu = std::make_unique<ShowcaseMenu>(this, identity.unwrap());
    }
  }

  if (m_level->m_levelType == GJLevelType::Editor && !m_isPlatformer) {
    loadBotReplay();
  }
}

void ShowcasePlayLayer::loadBotReplay() {
  auto data = preferences::getBotReplay(m_level);
  if (data.isErr()) return;

  auto replay = Client::decodeReplay(data.unwrap());
  if (replay.isErr() || !replay.unwrap().trajectory) return;

  // do not use the replay if the player doesn't start at the same place (up to 15 units err)
  // this is because gdx can start from a startpos.. or the start position of the player may have
  // changed
  auto const& start = replay.unwrap().trajectory->samples.front().player1;
  if (m_player1->getPosition().getDistance({start.x, start.y}) > 15.f) return;

  m_fields->menu = std::make_unique<ShowcaseMenu>(this, std::move(replay).unwrap());
}

// Kind of broken way to turn on practice mode on start, but IDK other way
void ShowcasePlayLayer::onEnterTransitionDidFinish() {
  PlayLayer::onEnterTransitionDidFinish();

  m_fields->started = true;
  if (autoPlaying() && !m_isPracticeMode) togglePracticeMode(true);
}

void ShowcasePlayLayer::togglePracticeMode(bool enabled) {
  if (enabled) {
    // Cuz no recording on practice mode
    RecorderManager::get().clear();
  } else if (autoPlaying() || m_fields->autoPlayPending) {
    // Auto play needs practice mode
    setAutoPlay(false);
    preferences::setAutoPlay(false);
    if (auto* menu = m_fields->menu.get()) menu->changed();
  }

  PlayLayer::togglePracticeMode(enabled);
}

void ShowcasePlayLayer::destroyPlayer(PlayerObject* player, GameObject* object) {
  if (!m_anticheatSpike || object != m_anticheatSpike) {
    ReportManager::get().closeSegment(replayTick(this), SegmentOutcome::Death);
  }

  PlayLayer::destroyPlayer(player, object);
}

void ShowcasePlayLayer::resetLevel() {
  if (m_fields->seeker) m_fields->seeker->terminateSeek();

  ReportManager::get().closeSegment(replayTick(this), SegmentOutcome::Restart);
  PlayLayer::resetLevel();
  if (!autoPlaying()) ReportManager::get().startSegment(replayTick(this), m_isPracticeMode);

  // `shouldRecord` checks practice mode and Start Pos, so it restarts the recording only when
  // starting from the beginning.
  if (shouldRecord()) {
    // For now, I don't want to apply a seed (when recording) without proper acknowledgement from
    // the user that a seed is being set.
    RecorderManager::get().start(generateRandomUInt32() & std::numeric_limits<int32_t>::max());
  } else {
    // An earlier attempt's recording must not continue into a run that is not recorded
    // (for example after switching to a Start Pos).
    RecorderManager::get().clear();
  }

  if (autoPlaying()) seedGame(m_fields->autoPlay->seed());

  if (!ReportManager::get().sessionActive() && shouldReport()) {
    auto identity = getLevelIdentity(m_level);
    if (identity.isOk()) {
      ReportManager::get().startSession(identity.unwrap(), replayTick(this), m_isPracticeMode);
    } else {
      log::warn("Level report was not started: {}", identity.unwrapErr());
    }
  }
}

void ShowcasePlayLayer::levelComplete() {
  if (m_fields->seeker) m_fields->seeker->terminateSeek();

  ReportManager::get().closeSegment(replayTick(this), SegmentOutcome::Completion);

  if (RecorderManager::get().recording()) {
    auto identity = getLevelIdentity(m_level);
    if (identity.isOk()) {
      auto replay = RecorderManager::get().finish(replayTick(this));
      if (replay.isOk()) {
        submitReplayWrapper(std::move(identity).unwrap(), std::move(replay).unwrap());
      } else {
        log::warn("Completed replay was not submitted: {}", replay.unwrapErr());
      }
    } else {
      log::warn("Completed replay was not submitted: {}", identity.unwrapErr());
    }
  }

  PlayLayer::levelComplete();
}

// PauseLayer's resume button
void ShowcasePlayLayer::resume() {
  PlayLayer::resume();
  startPendingAutoPlay();
}

// PauseLayer's restart button (does not call `resume`)
void ShowcasePlayLayer::resumeAndRestart(bool fromStart) {
  PlayLayer::resumeAndRestart(fromStart);
  startPendingAutoPlay();
}

void ShowcasePlayLayer::onQuit() {
  ReportManager::get().endSession(replayTick(this));
  m_fields->menu.reset();
  detachReplay();
  RecorderManager::get().clear();

  PlayLayer::onQuit();
}

class $modify(ShowcasePauseLayer, PauseLayer) {
  void customSetup() {
    PauseLayer::customSetup();
    if (auto* menu = ShowcaseMenu::get()) PauseControls::add(this, menu);
    if (auto* level = ShowcasePlayLayer::current(); level && level->m_fields->seeker) {
      level->m_fields->seeker->onPlayLayerPause(this);
    }
  }
};

}
