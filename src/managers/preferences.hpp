#pragma once

#include <Geode/Geode.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace showcase {

// User choices that persist across levels and game restarts (MAIN THREAD ONLY)
namespace preferences {

bool autoPlay();
void setAutoPlay(bool enabled);

// How far ahead of the player the ghost and the trail's end are, in ticks (0=off)
uint32_t ghostLead();
void setGhostLead(uint32_t ticks);
uint32_t trailLead();
void setTrailLead(uint32_t ticks);

bool botTrailVisible();
void setBotTrailVisible(bool visible);

std::optional<std::string> chosenReplay(std::string const& levelHash);
void setChosenReplay(std::string const& levelHash, std::string const& replayID);

bool botDisclaimerAccepted();
void acceptBotDisclaimer();

geode::Result<> saveBotReplay(GJGameLevel* level, geode::ByteVector const& replay);
geode::Result<geode::ByteVector> getBotReplay(GJGameLevel* level);
bool hasBotReplay(GJGameLevel* level);
geode::Result<> deleteBotReplay(GJGameLevel* level);

}

}
