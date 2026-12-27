#include "bot_popup.hpp"

#include "hooks/level_editor_layer.hpp"
#include "managers/preferences.hpp"

using namespace geode::prelude;

namespace showcase {

namespace {

CCSprite* trailSprite() {
  auto col = preferences::botTrailVisible() ? CircleBaseColor::Green : CircleBaseColor::Gray;
  return CircleButtonSprite::createWithSprite(
    "trail_badge.png"_spr, .8f, col, CircleBaseSize::Medium);
}

}

BotPopup* BotPopup::create() {
  auto* popup = new BotPopup;
  if (popup->init()) {
    popup->autorelease();
    return popup;
  }
  delete popup;
  return nullptr;
}

bool BotPopup::init() {
  if (!Popup::init(260.f, 140.f)) return false;

  setTitle("GDX", "goldFont.fnt", 1.0f);

  m_trailBtn = CCMenuItemSpriteExtra::create(trailSprite(), this, menu_selector(BotPopup::onTrail));
  m_trailBtn->setID("trail-button"_spr);
  m_buttonMenu->addChildAtPosition(m_trailBtn, Anchor::Center, {0.f, 8.f});

  auto* remove = CCMenuItemSpriteExtra::create(
    ButtonSprite::create("Delete replay", "goldFont.fnt", "GJ_button_06.png", .7f), this,
    menu_selector(BotPopup::onDelete));
  remove->setID("delete-button"_spr);
  m_buttonMenu->addChildAtPosition(remove, Anchor::Bottom, {0.f, 26.f});

  return true;
}

void BotPopup::onTrail(CCObject*) {
  preferences::setBotTrailVisible(!preferences::botTrailVisible());
  m_trailBtn->setSprite(trailSprite());
}

void BotPopup::onDelete(CCObject*) {
  if (auto* editor = ShowcaseEditorLayer::get()) {
    auto res = preferences::deleteBotReplay(editor->m_level);
    if (res.isErr()) {
      log::warn("GDX replay deletion failed: {}", res.unwrapErr());
    } else {
      editor->clearBotReplay();
      onClose(nullptr);
    }
  }
}

}
