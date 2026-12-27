#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>

#include "models/bot.hpp"
#include "models/level.hpp"
#include "models/replay.hpp"
#include "models/report.hpp"

#include <functional>
#include <span>
#include <string>
#include <vector>

namespace showcase {

class Client {
 public:
  static Client& get();
  static constexpr std::string_view origin = SHOWCASE_API_ORIGIN;

  // Endpoints
  arc::Future<geode::Result<bool>> observe(LevelIdentity level);
  arc::Future<geode::Result<>> upload(LevelIdentity level);
  arc::Future<geode::Result<ReplayViews>> listReplays(std::string hash);
  arc::Future<geode::Result<AcceptedReplay>> replay(std::string hash, std::string id);
  arc::Future<geode::Result<>> submit(std::string hash, geode::ByteVector replay);
  arc::Future<geode::Result<>> vote(std::string hash, std::string replayID, int value);
  arc::Future<geode::Result<>> report(Report report);
  arc::Future<geode::Result<>> crashReport(std::string revision, std::string log);
  arc::Future<geode::Result<BotRequestStatus>> startBotRequest(std::string encodedLevel);
  arc::Future<geode::Result<BotRequestStatus>> botRequestStatus(int bestTick);
  arc::Future<geode::Result<>> stopBotRequest();

  static geode::Result<AcceptedReplay> decodeReplay(std::span<uint8_t const> data);

 private:
  Client() = default;
  Client(Client const&) = delete;
  Client& operator=(Client const&) = delete;

  enum class Auth { None, Optional, Required };
  using Configure = std::function<void(geode::utils::web::WebRequest&)>;

  arc::Future<geode::Result<geode::utils::web::WebResponse>> send(
    Auth auth, std::string method, std::string path, Configure configure = {}) const;
  static geode::Result<> expectSuccess(geode::utils::web::WebResponse const& response);
  static geode::Result<bool> parseObserve(geode::utils::web::WebResponse const& response);
  static geode::Result<AcceptedReplay> parseReplay(geode::utils::web::WebResponse const& response);
  static geode::Result<ReplayViews> parseReplayList(geode::utils::web::WebResponse const& response);
  static geode::Result<std::vector<ReplaySummary>> parseReplayArray(matjson::Value const& json);
  static geode::Result<BotRequestStatus> parseBotRequest(
    geode::utils::web::WebResponse const& response);
};

}
