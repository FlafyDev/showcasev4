#include "ui/ghost_trail.hpp"

#include <cfloat>
#include <cmath>
#include <numbers>

using namespace geode::prelude;

namespace showcase {

namespace {
// Ticks where the trail fades in and out at its ends.
constexpr size_t kFadeTicks = 30;
// The trail is fill transparent white, and the outline is white/black
constexpr ccColor4F kTrailFill{1.f, 1.f, 1.f, .15f};
constexpr ccColor4F kTrailEdge{1.f, 1.f, 1.f, .7f};
constexpr ccColor4F kTrailHalo{0.f, 0.f, 0.f, .3f};
constexpr float kTrailEdgeWidth = .75f;
constexpr float kTrailHaloWidth = 1.25f;
constexpr float kTrailCornerRadius = 4.f;
constexpr ccColor4F kLineColor{.3f, 1.f, .35f, 1.f};
constexpr ccColor4F kLineShadowColor{0.f, 0.f, 0.f, .8f};
constexpr float kLineRadius = 1.1f;
constexpr float kLineShadowRadius = 2.6f;
// So a longer trail is drawn at a lower resolution.
constexpr CCSize kTextureSize{2048.f, 1024.f};
constexpr float kMaxPixelsPerPoint = 4.f;
constexpr float kPi = std::numbers::pi_v<float>;

float hitboxSize(GameMode mode) {
  if (mode == GameMode::Wave) return 10.f;
  if (mode == GameMode::Spider) return 27.f;
  return 30.f;
}

void fillSwept(
  CCDrawNode* shape, CCPoint from, CCPoint to, float half, float corner, ccColor4F color) {
  std::vector<CCPoint> points;

  for (int quadrant = 0; quadrant < 4; ++quadrant) {
    auto inset = half - corner;
    CCPoint center{quadrant == 0 || quadrant == 3 ? inset : -inset, quadrant < 2 ? inset : -inset};

    for (int step = 0; step <= 4; ++step) {
      auto angle = (quadrant + step / 4.f) * kPi / 2.f;
      auto offset = center + CCPoint(std::cos(angle), std::sin(angle)) * corner;
      points.push_back(from + offset);
      points.push_back(to + offset);
    }
  }

  std::sort(points.begin(), points.end(),
    [](CCPoint a, CCPoint b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });

  auto turnsLeft = [](CCPoint a, CCPoint b, CCPoint c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > .01f;
  };

  std::vector<CCPoint> hull;
  for (int pass = 0; pass < 2; ++pass) {
    auto start = hull.size();
    for (auto point : points) {
      while (hull.size() >= start + 2 && !turnsLeft(hull[hull.size() - 2], hull.back(), point)) {
        hull.pop_back();
      }
      hull.push_back(point);
    }
    hull.pop_back();
    std::reverse(points.begin(), points.end());
  }

  if (hull.size() >= 3) shape->drawPolygon(hull.data(), hull.size(), color, 0.f, color);
}

ccColor4F premultiplied(ccColor4F color, float strength) {
  auto alpha = color.a * strength;
  return {color.r * alpha, color.g * alpha, color.b * alpha, alpha};
}
}

GhostTrail* GhostTrail::create(Trajectory const& trajectory, Replay const& replay, bool twoPlayer) {
  auto* trail = new GhostTrail();
  if (trail->init(trajectory, replay, twoPlayer)) {
    trail->autorelease();
    return trail;
  }
  delete trail;
  return nullptr;
}

bool GhostTrail::init(Trajectory const& trajectory, Replay const& replay, bool twoPlayer) {
  if (!CCNode::init() || !createTexture()) return false;
  m_trajectory = &trajectory;

  m_shape = CCDrawNode::create();
  m_shape->setBlendFunc({GL_ONE, GL_ZERO});

  auto const& inputs = replay.inputs;
  for (auto& holding : m_holding) holding.resize(trajectory.samples.size());

  std::array<bool, 2> held{};
  auto input = inputs.begin();
  for (size_t index = 0; index < trajectory.samples.size(); ++index) {
    auto pressed = held;
    for (; input != inputs.end() && input->frame <= trajectory.firstTick + index; ++input) {
      held[input->player2] = input->down;
      pressed[input->player2] |= input->down;
    }
    m_holding[0][index] = pressed[0] || held[0] || (!twoPlayer && (pressed[1] || held[1]));
    m_holding[1][index] = twoPlayer ? pressed[1] || held[1] : m_holding[0][index];
  }

  return true;
}

bool GhostTrail::createTexture() {
  if (m_texture) m_texture->removeFromParent();

  auto size = kTextureSize / CC_CONTENT_SCALE_FACTOR();
  m_texture = CCRenderTexture::create(size.width, size.height);
  if (!m_texture) return false;

  m_texture->getSprite()->getTexture()->setAntiAliasTexParameters();
  m_texture->getSprite()->setBlendFunc({GL_ONE, GL_ONE_MINUS_SRC_ALPHA});
  addChild(m_texture);
  return true;
}

void GhostTrail::show(size_t from, size_t to, std::optional<CCRect> view, size_t step) {
  if ((!m_texture || !m_texture->m_uFBO) && !createTexture()) return;

  auto const& samples = m_trajectory->samples;

  auto fade = [&](size_t index) {
    auto t = std::min(1.f, (std::min(index - from, to - index) + 1.f) / (kFadeTicks + 1.f));
    return t * t * (3.f - 2.f * t);
  };

  struct Segment {
    CCPoint from, to;
    float half, strength;
    bool holding;
  };
  std::vector<Segment> segments;

  auto minX = FLT_MAX, minY = FLT_MAX, maxX = -FLT_MAX, maxY = -FLT_MAX;
  for (size_t player = 0; player < 2; ++player) {
    auto stateAt = [&](size_t index) -> PlayerState const* {
      auto const& sample = samples[index];
      auto const* state = player ? (sample.player2 ? &*sample.player2 : nullptr) : &sample.player1;
      if (!state || !state->visible) return nullptr;
      if (view && !view->containsPoint({state->x, state->y})) return nullptr;
      return state;
    };

    for (size_t index = from; index <= to; index += step) {
      auto const* state = stateAt(index);
      if (!state) continue;
      auto const* previous = index > from ? stateAt(index - step) : nullptr;
      CCPoint position{state->x, state->y};
      auto start = previous ? CCPoint{previous->x, previous->y} : position;
      auto half = hitboxSize(state->mode) * state->vehicleSize / 2.f;
      // Consecutive ticks are joined, even across a teleport (mostly because of spider tp, might
      // want to filter this only for spiders).
      segments.push_back(
        {start, position, half, fade(index), previous && m_holding[player][index - 1]});
      auto pad = std::max(half + kTrailEdgeWidth + kTrailHaloWidth, kLineShadowRadius);
      minX = std::min(minX, state->x - pad);
      minY = std::min(minY, state->y - pad);
      maxX = std::max(maxX, state->x + pad);
      maxY = std::max(maxY, state->y + pad);
    }
  }

  m_texture->setVisible(minX <= maxX);
  if (minX > maxX) return;

  // Do the shape now
  m_shape->clear();
  auto sweep = [&](float grow, ccColor4F color) {
    for (auto const& segment : segments) {
      auto corner = std::min(kTrailCornerRadius, segment.half) + grow;
      fillSwept(m_shape, segment.from, segment.to, segment.half + grow, corner,
        premultiplied(color, segment.strength));
    }
  };
  sweep(kTrailEdgeWidth + kTrailHaloWidth, kTrailHalo);
  sweep(kTrailEdgeWidth, kTrailEdge);
  sweep(0.f, kTrailFill);

  for (auto [radius, color] :
    {std::pair{kLineShadowRadius, kLineShadowColor}, std::pair{kLineRadius, kLineColor}}) {
    for (auto const& segment : segments) {
      if (!segment.holding) continue;

      fillSwept(
        m_shape, segment.from, segment.to, radius, radius, premultiplied(color, segment.strength));
    }
  }

  // point p (world point) is drawn at (p - origin) * scale in the texture, which is shown at
  // 1/scale
  CCPoint origin{minX, minY};
  auto size = kTextureSize / CC_CONTENT_SCALE_FACTOR();
  auto scale = std::min({kMaxPixelsPerPoint / CC_CONTENT_SCALE_FACTOR(), size.width / (maxX - minX),
    size.height / (maxY - minY)});
  m_shape->setScale(scale);
  m_shape->setPosition(-origin * scale);
  m_texture->beginWithClear(0.f, 0.f, 0.f, 0.f);
  m_shape->visit();
  m_texture->end();
  m_texture->setScale(1.f / scale);
  m_texture->setPosition(origin + CCPoint(size) / (2.f * scale));
}

}
