#include "preferences.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace showcase::preferences {

bool autoPlay() {
  return Mod::get()->getSavedValue<bool>("auto-play", false);
}

void setAutoPlay(bool enabled) {
  Mod::get()->setSavedValue("auto-play", enabled);
}

uint32_t ghostLead() {
  return Mod::get()->getSavedValue<uint32_t>("ghost-lead", 0);
}

void setGhostLead(uint32_t ticks) {
  Mod::get()->setSavedValue("ghost-lead", ticks);
}

uint32_t trailLead() {
  return Mod::get()->getSavedValue<uint32_t>("trail-lead", 0);
}

void setTrailLead(uint32_t ticks) {
  Mod::get()->setSavedValue("trail-lead", ticks);
}

std::optional<std::string> chosenReplay(std::string const& levelHash) {
  auto chosen = Mod::get()->getSavedValue<std::map<std::string, std::string>>("chosen-replays");
  auto replay = chosen.find(levelHash);
  if (replay == chosen.end()) return std::nullopt;
  return replay->second;
}

void setChosenReplay(std::string const& levelHash, std::string const& replayID) {
  auto chosen = Mod::get()->getSavedValue<std::map<std::string, std::string>>("chosen-replays");
  chosen[levelHash] = replayID;
  Mod::get()->setSavedValue("chosen-replays", chosen);
}

}
