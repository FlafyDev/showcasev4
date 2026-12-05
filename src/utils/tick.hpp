#pragma once

#include <Geode/Geode.hpp>

#include <cstdint>

namespace showcase {

// This is how we count ticks (non-cbf) in Showcase
inline uint32_t replayTick(GJBaseGameLayer const* layer) {
  return layer->m_gameState.m_currentProgress / 2 + 1;
}

}
