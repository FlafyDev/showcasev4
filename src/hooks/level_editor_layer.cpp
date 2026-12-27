#include "level_editor_layer.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/SimpleAxisLayout.hpp>

#include "managers/auth.hpp"
#include "managers/client.hpp"
#include "managers/preferences.hpp"
#include "ui/bot_popup.hpp"

#include <functional>

using namespace geode::prelude;

namespace showcase {

namespace {
constexpr float kBotPollInterval = 2.f;
constexpr float kBotStatusLeftoverSeconds = 6.f;
constexpr float kBotButtonHeight = 24.f;
constexpr float kBotTrailMargin = 50.f;

CCSprite* botButtonSprite(bool loading) {
  auto col = loading ? CircleBaseColor::Blue : CircleBaseColor::Green;
  auto* sprite =
    CircleButtonSprite::createWithSprite("gdx_icon.png"_spr, .8f, col, CircleBaseSize::Small);
  sprite->setScale(kBotButtonHeight / sprite->getContentHeight());

  if (loading) {
    sprite->getTopNode()->runAction(CCRepeatForever::create(CCSequence::create(
      CCEaseIn::create(CCRotateBy::create(.4f, 160.f), 2.f),
      CCEaseBackOut::create(CCRotateBy::create(.6f, 200.f)), CCDelayTime::create(.15f), nullptr)));
  }

  return sprite;
}
}

ShowcaseEditorLayer* ShowcaseEditorLayer::get() {
  return static_cast<ShowcaseEditorLayer*>(LevelEditorLayer::get());
}

bool ShowcaseEditorLayer::init(GJGameLevel* level, bool noUI) {
  if (!LevelEditorLayer::init(level, noUI)) return false;

  if (!noUI && m_editorUI) {
    auto* playtestMenu = m_editorUI->getChildByID("playtest-menu");
    if (playtestMenu) {
      createBotButton();
      createBotStatus();

      playtestMenu->addChild(m_fields->botButtonUI, 1);
      playtestMenu->addChild(m_fields->botStatusUI->getParent(), 2);
      if (auto* layout = typeinfo_cast<SimpleRowLayout*>(playtestMenu->getLayout())) {
        layout->ignoreInvisibleChildren(true);
      }
      playtestMenu->setContentWidth(playtestMenu->getContentWidth() + 160.f);
      playtestMenu->updateLayout();
    }

    if (auto data = preferences::getBotReplay(m_level); data.isOk()) {
      showBotReplay(data.unwrap());
    }
  }

  return true;
}

void ShowcaseEditorLayer::createBotButton() {
  auto* button = CCMenuItemSpriteExtra::create(
    botButtonSprite(false), this, menu_selector(ShowcaseEditorLayer::onBotButton));
  button->setID("bot-button"_spr);
  m_editorUI->m_uiItems->addObject(button);
  m_fields->botButtonUI = button;
}

void ShowcaseEditorLayer::createBotStatus() {
  auto* status = BoxedLabel::create("", "bigFont.fnt", "square02b_001.png");
  status->setID("bot-status"_spr);
  status->setTextScale(.32f);
  status->setPadding(8.f);
  status->setBoxScale(.25f);
  status->setAnchorPoint({0.f, .5f});
  status->setVisible(false);
  m_fields->botStatusUI = status;

  // without the container the editor toggles the visibility of the status, which we also want to
  // control (AND)
  auto* container = CCNode::create();
  container->addChild(status);
  m_editorUI->m_uiItems->addObject(container);
}

void ShowcaseEditorLayer::showBotStatus(std::string const& text) {
  m_fields->botStatusUI->setText(text);
  m_fields->botStatusUI->setVisible(!text.empty());
  unschedule(schedule_selector(ShowcaseEditorLayer::clearBotStatus));
}

void ShowcaseEditorLayer::clearBotStatus(float) {
  m_fields->botStatusUI->setVisible(false);
}

bool ShowcaseEditorLayer::botRequestInProgress() {
  return m_fields->request.has_value();
}

void ShowcaseEditorLayer::onBotButton(CCObject*) {
  if (botRequestInProgress()) {
    createQuickPopup("Showcase GDX", "Stop GDX? You'll keep its best attempt so far.", "Continue",
      "Stop", [](auto*, bool stop) {
        if (auto* showcaseEditorLayer = get(); showcaseEditorLayer && stop) {
          showcaseEditorLayer->stopBotRequest();
        }
      });
    return;
  }

  if (preferences::hasBotReplay(m_level)) {
    BotPopup::create()->show();
    return;
  }

  startBotRequest();
}

void ShowcaseEditorLayer::startBotRequest() {
  if (botRequestInProgress()) return;

  if (m_levelSettings->m_platformerMode) {
    FLAlertLayer::create("Showcase GDX", "GDX only supports classic levels.", "OK")->show();
    return;
  }

  if (!AuthManager::get().accountID()) {
    FLAlertLayer::create("Showcase GDX", "Log in to a Geometry Dash account to use GDX.", "OK")
      ->show();
    return;
  }

  if (!preferences::botDisclaimerAccepted()) {
    createQuickPopup("Showcase GDX",
      "Your level is uploaded to Showcase's servers so GDX can play it. It is deleted from the "
      "server as soon as GDX finishes or you cancel.",
      "Cancel", "Continue", [](auto*, bool cont) {
        if (!cont) return;
        preferences::acceptBotDisclaimer();
        if (auto* editor = get()) editor->startBotRequest();
      });
    return;
  }

  std::string level = ZipUtils::compressString(getLevelString(), false, -1, 11);

  m_fields->request.emplace();
  m_fields->buttonLoading = false;
  updateBotButton();
  showBotStatus("Uploading level to GDX...");

  m_fields->startTask.spawn("Showcase bot request", Client::get().startBotRequest(std::move(level)),
    [this](Result<BotRequestStatus> result) {
      if (result.isErr()) {
        finishBotRequest(result.unwrapErr());
        return;
      }

      schedule(schedule_selector(ShowcaseEditorLayer::pollBot), kBotPollInterval);
      handleBotRequestStatus(std::move(result).unwrap());
    });
}

void ShowcaseEditorLayer::stopBotRequest() {
  if (!botRequestInProgress()) return;

  async::spawn(Client::get().stopBotRequest(), [](Result<> result) {
    if (result.isErr()) log::warn("Bot stop failed: {}", result.unwrapErr());
  });

  if (m_fields->request->state == BotRequestStatusState::Queued) {
    finishBotRequest("GDX stopped");
  } else {
    showBotStatus("Stopping GDX...");
  }
}

void ShowcaseEditorLayer::pollBot(float) {
  if (m_fields->pollTask.isPending()) return;

  m_fields->pollTask.spawn("Showcase bot status",
    Client::get().botRequestStatus(m_fields->request->bestTick),
    [this](Result<BotRequestStatus> result) {
      if (result.isErr()) {
        log::warn("Bot status failed: {}", result.unwrapErr());
        return;
      }
      handleBotRequestStatus(std::move(result).unwrap());
    });
}

void ShowcaseEditorLayer::handleBotRequestStatus(BotRequestStatus request) {
  if (!request.replay.empty()) {
    auto saved = preferences::saveBotReplay(m_level, request.replay);
    if (saved.isErr()) log::warn("Bot replay was not saved: {}", saved.unwrapErr());
    showBotReplay(request.replay);
  }

  m_fields->request = request;
  switch (request.state) {
    case BotRequestStatusState::Queued:
      showBotStatus(fmt::format("In queue: {} of {}", request.queuePosition, request.queueLength));
      break;
    case BotRequestStatusState::Running:
      showBotStatus(fmt::format(
        "GDX survived {:.1f}s, up to {}s left", request.bestTick / 240.f, request.secondsLeft));
      break;
    case BotRequestStatusState::Stopping:
      showBotStatus("Stopping GDX...");
      break;
    case BotRequestStatusState::Done:
      finishBotRequest("GDX beat your level");
      break;
    case BotRequestStatusState::Failed:
      finishBotRequest(request.failedReason);
      break;
  }

  updateBotButton();
}

void ShowcaseEditorLayer::finishBotRequest(std::string const& message) {
  unschedule(schedule_selector(ShowcaseEditorLayer::pollBot));
  m_fields->startTask.cancel();
  m_fields->pollTask.cancel();
  m_fields->request.reset();

  updateBotButton();

  showBotStatus(message);
  scheduleOnce(schedule_selector(ShowcaseEditorLayer::clearBotStatus), kBotStatusLeftoverSeconds);
}

void ShowcaseEditorLayer::updateBotButton() {
  auto loading = botRequestInProgress();
  if (m_fields->botButtonUI && loading != m_fields->buttonLoading) {
    m_fields->buttonLoading = loading;
    m_fields->botButtonUI->setSprite(botButtonSprite(loading));
  }
}

void ShowcaseEditorLayer::showBotReplay(ByteVector const& data) {
  clearBotReplay();

  auto replay = Client::decodeReplay(data);
  if (replay.isErr() || !replay.unwrap().trajectory) {
    log::warn("Bot replay has no trail");
    return;
  }
  m_fields->botReplay = std::move(replay).unwrap();

  auto* trail = GhostTrail::create(*m_fields->botReplay->trajectory, m_fields->botReplay->replay,
    m_levelSettings->m_twoPlayerMode);
  if (!trail) return;
  trail->setID("bot-trail"_spr);
  m_player1->getParent()->addChild(trail, m_player1->getZOrder() - 2);
  m_fields->botTrail = trail;
  m_fields->lastBotTrailView = {};
  schedule(schedule_selector(ShowcaseEditorLayer::updateBotTrailRender));
}

void ShowcaseEditorLayer::clearBotReplay() {
  unschedule(schedule_selector(ShowcaseEditorLayer::updateBotTrailRender));
  if (m_fields->botTrail) m_fields->botTrail->removeFromParent();
  m_fields->botTrail = nullptr;
  m_fields->botReplay.reset();
}

void ShowcaseEditorLayer::updateBotTrailRender(float) {
  auto visible = preferences::botTrailVisible();
  m_fields->botTrail->setVisible(visible);
  if (!visible) return;

  // draw on just a bit more than the screen's size so that we dont see the fade in/out
  auto bottomLeft = m_objectLayer->convertToNodeSpace({0.f, 0.f});
  auto topRight = m_objectLayer->convertToNodeSpace(CCDirector::get()->getWinSize());
  CCRect view{bottomLeft.x - kBotTrailMargin, bottomLeft.y - kBotTrailMargin,
    topRight.x - bottomLeft.x + kBotTrailMargin * 2.f,
    topRight.y - bottomLeft.y + kBotTrailMargin * 2.f};
  if (view == m_fields->lastBotTrailView) return;
  m_fields->lastBotTrailView = view;

  auto step = std::max(1.f, 1.f / m_objectLayer->getScale());
  m_fields->botTrail->show(0, m_fields->botReplay->trajectory->samples.size() - 1, view, step);
}

// need to update the playtest menu so that the bot btn updates its position
class $modify(EditorUI) {
  void onPlaytest(CCObject* sender) {
    EditorUI::onPlaytest(sender);
    if (auto* menu = getChildByID("playtest-menu")) menu->updateLayout();
  }

  void playtestStopped() {
    EditorUI::playtestStopped();
    if (auto* menu = getChildByID("playtest-menu")) menu->updateLayout();
  }
};

class $modify(EditorPauseLayer) {
  void leave(std::function<void(EditorPauseLayer*)> action) {
    auto* editor = ShowcaseEditorLayer::get();
    if (!editor || !editor->botRequestInProgress()) {
      action(this);
      return;
    }

    createQuickPopup("Showcase GDX", "Exiting the editor stops GDX.", "Stay", "Exit",
      [self = Ref<EditorPauseLayer>(this), action](auto*, bool exit) {
        if (!exit) return;

        if (auto* editor = ShowcaseEditorLayer::get()) {
          editor->stopBotRequest();
          editor->finishBotRequest("GDX stopped");  // don't wait for polling to stop it.
        }

        action(self);
      });
  }

  void onSaveAndPlay(CCObject* sender) {
    leave([sender](auto* layer) { layer->onSaveAndPlay(sender); });
  }

  void onSaveAndExit(CCObject* sender) {
    leave([sender](auto* layer) { layer->onSaveAndExit(sender); });
  }

  void onExitEditor(CCObject* sender) {
    leave([sender](auto* layer) { layer->onExitEditor(sender); });
  }
};

}
