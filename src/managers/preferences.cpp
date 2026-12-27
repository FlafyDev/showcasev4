#include "preferences.hpp"

#include <Geode/utils/crypto.hpp>
#include <Geode/utils/file.hpp>
#include <asp/fs.hpp>

using namespace geode::prelude;

namespace showcase::preferences {

namespace {
asp::fs::Path botReplayPath(GJGameLevel* level) {
  auto filename = sha256(std::string(level->m_autoBackupID)).toString() + ".bin";
  return Mod::get()->getSaveDir() / "bot-replays" / filename;
}
}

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

bool botTrailVisible() {
  return Mod::get()->getSavedValue<bool>("bot-trail-visible", true);
}

void setBotTrailVisible(bool visible) {
  Mod::get()->setSavedValue("bot-trail-visible", visible);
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

bool botDisclaimerAccepted() {
  return Mod::get()->getSavedValue<bool>("bot-disclaimer-accepted", false);
}

void acceptBotDisclaimer() {
  Mod::get()->setSavedValue("bot-disclaimer-accepted", true);
}

Result<> saveBotReplay(GJGameLevel* level, ByteVector const& replay) {
  auto filepath = botReplayPath(level);
  auto directory = filepath;
  directory.removeFilename();
  GEODE_UNWRAP(file::createDirectoryAll(directory));

  return file::writeBinary(filepath, replay);
}

Result<ByteVector> getBotReplay(GJGameLevel* level) {
  return file::readBinary(botReplayPath(level));
}

bool hasBotReplay(GJGameLevel* level) {
  return botReplayPath(level).exists();
}

Result<> deleteBotReplay(GJGameLevel* level) {
  auto filepath = botReplayPath(level);
  if (!filepath.exists()) return Ok();
  return asp::fs::removeFile(filepath);
}
}
