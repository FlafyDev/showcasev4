#include "pause_controls.hpp"

#include "managers/preferences.hpp"
#include "ui/coin_strip.hpp"
#include "ui/replay_popup.hpp"
#include "utils/replay_code.hpp"

using namespace geode::prelude;

namespace showcase {

namespace {
// GD's pause side buttons are 27x28.5
constexpr float kToggleSize = 28.f;
constexpr float kToggleGap = 4.f;
constexpr int kAutoPlayTag = 2;

CCNode* toggleSprite(char const* icon, bool on) {
  auto* sprite = CircleButtonSprite::createWithSprite(
    icon, .8f, on ? CircleBaseColor::Green : CircleBaseColor::Gray, CircleBaseSize::Small);
  sprite->setScale(kToggleSize / sprite->getContentWidth());
  return sprite;
}

CCScale9Sprite* panel(CCSize size, ccColor3B color) {
  auto* panel = CCScale9Sprite::create("square02b_001.png");
  // Drawn larger and scaled down
  panel->setContentSize(size / .4f);
  panel->setScale(.4f);
  panel->setColor(color);
  return panel;
}

CCLabelBMFont* text(std::string const& value) {
  return CCLabelBMFont::create(value.c_str(), "bigFont.fnt");
}

CCNode* replayCard(std::string const& levelHash, ReplaySummary const& replay) {
  CCSize const size{84.f, 34.f};
  constexpr float top = 24.f;
  constexpr float bottom = 10.f;

  auto* card = CCNode::create();
  card->setContentSize(size);

  auto place = [&](CCNode* node, CCPoint position, CCPoint anchor = {0.f, .5f}) {
    node->setAnchorPoint(anchor);
    node->setPosition(position);
    card->addChild(node);
  };

  auto* code = text(replayCode(levelHash, replay.id));
  code->setColor({190, 190, 190});
  code->limitLabelWidth(40.f, .3f, .1f);
  place(code, {6.f, top});
  place(coinStrip(replay.userCoins, false), {size.width - 20.f, top}, {.5f, .5f});

  for (auto [icon, votes, x] : {std::tuple{"GJ_likesIcon_001.png", replay.upvotes, 6.f},
         std::tuple{"GJ_dislikesIcon_001.png", replay.downvotes, size.width / 2.f + 2.f}}) {
    auto* sprite = CCSprite::createWithSpriteFrameName(icon);
    sprite->setScale(.35f);
    place(sprite, {x, bottom});
    auto* count = text(fmt::to_string(votes));
    count->limitLabelWidth(size.width / 2.f - 18.f, .28f, .1f);
    place(count, {x + sprite->getScaledContentWidth() + 2.f, bottom});
  }

  for (auto [panelSize, color, z] : {std::tuple{size, ccColor3B{38, 19, 10}, -2},
         std::tuple{size - CCSize{2.f, 2.f}, ccColor3B{91, 49, 25}, -1}}) {
    auto* box = panel(panelSize, color);
    box->setPosition(size / 2.f);
    card->addChild(box, z);
  }

  return card;
}
}

void PauseControls::add(PauseLayer* pauseLayer, ShowcaseMenu* menu) {
  auto* parent = pauseLayer->getChildByID("main-layer");
  if (!parent) parent = pauseLayer;

  auto* background = parent->getChildByID("background");
  auto* side = parent->getChildByID("left-button-menu");
  auto boxLeft = background ? background->boundingBox().getMinX() : 10.f;
  CCPoint origin{side ? side->boundingBox().getMidX() - kToggleSize / 2.f : boxLeft + 12.f,
    background ? background->boundingBox().getMinY() : 10.f};

  auto* controls = new PauseControls;
  if (!controls->init(origin)) {
    delete controls;
    return;
  }

  controls->autorelease();
  controls->setID("pause-controls"_spr);
  parent->addChild(controls, 10);
  controls->rebuild(*menu);
}

bool PauseControls::init(CCPoint origin) {
  if (!CCNode::init()) return false;
  m_origin = origin;

  m_menu = CCMenu::create();
  m_menu->setID("pause-controls-menu"_spr);
  // Items are placed in this node's (the pause menu's) coordinates
  m_menu->setPosition({0.f, 0.f});
  addChild(m_menu);

  m_labels = CCNode::create();
  addChild(m_labels);

  scheduleUpdate();
  return true;
}

void PauseControls::update(float) {
  if (auto* menu = ShowcaseMenu::get(); menu && menu->revision() != m_revision) {
    rebuild(*menu);
  }
}

void PauseControls::rebuild(ShowcaseMenu& menu) {
  m_revision = menu.revision();
  log::debug("Pause controls at revision {}", *m_revision);
  m_menu->removeAllChildren();
  m_labels->removeAllChildren();

  auto const* replay = menu.selected();
  if (!replay) return;

  struct Control {
    int tag;
    char const* icon;
    char const* id;
    bool on;
    uint32_t lead;
  };
  std::vector<Control> controls;
  if (replay->hasTrajectory) {
    auto ghost = preferences::ghostLead();
    auto trail = preferences::trailLead();
    controls.push_back({0, "ghost_badge.png"_spr, "ghost-toggle"_spr, ghost > 0, ghost});
    controls.push_back({1, "trail_badge.png"_spr, "trail-toggle"_spr, trail > 0, trail});
  }
  controls.push_back(
    {kAutoPlayTag, "play_badge.png"_spr, "auto-play-toggle"_spr, preferences::autoPlay(), 0});

  auto x = m_origin.x + kToggleSize / 2.f;
  for (auto const& control : controls) {
    auto* button = CCMenuItemSpriteExtra::create(
      toggleSprite(control.icon, control.on), this, menu_selector(PauseControls::onToggle));
    button->setTag(control.tag);
    button->setID(control.id);
    button->setPosition({x, m_origin.y + 28.f});
    m_menu->addChild(button);

    // The lead time, under ghost and trail
    if (control.lead) {
      auto* lead = text(fmt::format("{:g}s", control.lead / 240.f));
      lead->setScale(.3f);
      lead->setPosition({x, m_origin.y + 9.f});
      m_labels->addChild(lead);
    }
    x += kToggleSize + kToggleGap;
  }

  if (!replay->id.empty()) {
    auto* card = CCMenuItemSpriteExtra::create(
      replayCard(menu.identity().hash, *replay), this, menu_selector(PauseControls::onReplay));
    card->setID("replay-card"_spr);
    card->setPosition(
      {x - kToggleSize / 2.f - kToggleGap + 8.f + card->getContentWidth() / 2.f, m_origin.y + 25.f});
    m_menu->addChild(card);
  }
}

void PauseControls::onToggle(CCObject* sender) {
  auto* menu = ShowcaseMenu::get();
  if (!menu) return;

  switch (static_cast<CCNode*>(sender)->getTag()) {
    case 0:
      menu->cycleGhostLead();
      break;
    case 1:
      menu->cycleTrailLead();
      break;
    case kAutoPlayTag:
      menu->setAutoPlay(!preferences::autoPlay());
      break;
  }
}

void PauseControls::onReplay(CCObject*) {
  auto* menu = ShowcaseMenu::get();
  if (!menu || !menu->selected()) return;
  ReplayPopup::create(menu->identity(), menu->selected()->id)->show();
}

}
