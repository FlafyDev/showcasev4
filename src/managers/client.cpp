#include "client.hpp"

#include "auth.hpp"
#include "utils/gdr2_decode.hpp"
#include "utils/trajectory_decode.hpp"

#include <Geode/utils/base64.hpp>

#include <algorithm>
#include <span>
#include <utility>

using namespace geode::prelude;

namespace showcase {

namespace {
using Bytes = std::span<uint8_t const>;

// <part1_length:4><part1><part2>
Result<std::pair<Bytes, Bytes>> splitLengthPrefixed(Bytes bytes) {
  if (bytes.size() < 4) return Err("Invalid server response");

  size_t length = bytes[0] | bytes[1] << 8 | bytes[2] << 16 | size_t(bytes[3]) << 24;
  if (bytes.size() - 4 < length) return Err("Invalid server response");

  return Ok(std::pair{bytes.subspan(4, length), bytes.subspan(4 + length)});
}
}

Client& Client::get() {
  static Client instance;
  return instance;
}

arc::Future<Result<web::WebResponse>> Client::send(
  Auth auth, std::string method, std::string path, Configure configure) const {
  for (int attempt = 0;; ++attempt) {
    web::WebRequest request;
    request.timeout(asp::Duration::fromSecs(30));
    if (configure) configure(request);

    std::optional<Session> session;
    if (auth != Auth::None) {
      auto result = co_await AuthManager::get().session();
      if (result.isOk())
        session = std::move(result).unwrap();
      else if (auth == Auth::Required)
        co_return Err(result.unwrapErr());
    }
    if (session) request.header("Authorization", "Bearer " + session->token);

    auto response = co_await request.send(method, std::string(origin) + path);
    // A session the server no longer accepts (expired or revoked) is replaced once
    if (response.code() != 401 || !session || attempt > 0) co_return Ok(std::move(response));
    AuthManager::get().forget(*session);
  }
}

Result<> Client::expectSuccess(web::WebResponse const& response) {
  if (response.ok()) return Ok();
  return Err(fmt::format("Server request failed ({})", response.code()));
}

Result<bool> Client::parseObserve(web::WebResponse const& response) {
  if (auto status = expectSuccess(response); status.isErr()) return Err(status.unwrapErr());

  auto json = response.json();
  if (json.isErr()) return Err("Invalid server response");

  auto value = json.unwrap().get("needs_content");
  if (value.isErr()) return Err("Invalid server response");

  auto needsContent = value.unwrap().asBool();
  if (needsContent.isErr()) return Err("Invalid server response");

  return Ok(needsContent.unwrap());
}

Result<AcceptedReplay> Client::parseReplay(web::WebResponse const& response) {
  if (auto status = expectSuccess(response); status.isErr()) return Err(status.unwrapErr());

  auto data = response.data();
  return decodeReplay(data);
}

Result<AcceptedReplay> Client::decodeReplay(Bytes data) {
  // GDR2 length (u32 little-endian), GDR2, then TRJ3 when the replay has a trajectory.
  GEODE_UNWRAP_INTO(auto parts, splitLengthPrefixed(data));

  auto replay = gdr2Decode(parts.first);
  if (replay.isErr()) return Err(replay.unwrapErr());

  AcceptedReplay accepted{std::move(replay).unwrap()};

  if (!parts.second.empty()) {
    auto trajectory = trajectoryDecode(parts.second);
    if (trajectory.isOk())
      accepted.trajectory = std::move(trajectory).unwrap();
    else
      log::warn("Ignoring invalid trajectory: {}", trajectory.unwrapErr());
  }
  return Ok(std::move(accepted));
}

Result<std::vector<ReplaySummary>> Client::parseReplayArray(matjson::Value const& json) {
  if (!json.isArray()) return Err("Invalid server response");

  std::vector<ReplaySummary> replays;
  for (auto const& value : json.asArray().unwrap()) {
    auto id = value.get("id");
    auto score = value.get("score");
    auto upvotes = value.get("upvotes");
    auto downvotes = value.get("downvotes");
    auto userCoins = value.get("user_coins");
    auto createdAt = value.get("created_at");
    auto hasTrajectory = value.get("has_trajectory");
    if (id.isErr() || score.isErr() || upvotes.isErr() || downvotes.isErr() || userCoins.isErr() ||
        createdAt.isErr() || hasTrajectory.isErr()) {
      return Err("Invalid replay list entry");
    }

    auto parsedID = id.unwrap().asString();
    auto parsedScore = score.unwrap().asInt();
    auto parsedUpvotes = upvotes.unwrap().asInt();
    auto parsedDownvotes = downvotes.unwrap().asInt();
    auto parsedCreatedAt = createdAt.unwrap().asString();
    auto parsedHasTrajectory = hasTrajectory.unwrap().asBool();
    if (parsedID.isErr() || parsedID.unwrap().empty() || parsedScore.isErr() ||
        parsedUpvotes.isErr() || parsedUpvotes.unwrap() < 0 || parsedDownvotes.isErr() ||
        parsedDownvotes.unwrap() < 0 || parsedCreatedAt.isErr() ||
        parsedCreatedAt.unwrap().empty() || parsedHasTrajectory.isErr()) {
      return Err("Invalid replay list entry");
    }

    int64_t parsedCoins = -1;
    if (!userCoins.unwrap().isNull()) {
      auto coins = userCoins.unwrap().asInt();
      if (coins.isErr() || coins.unwrap() < 0 || coins.unwrap() > 3) {
        return Err("Invalid replay list entry");
      }
      parsedCoins = coins.unwrap();
    }

    auto visibleScore = parsedScore.unwrap();

    replays.push_back({
      parsedID.unwrap(),
      visibleScore,
      parsedUpvotes.unwrap(),
      parsedDownvotes.unwrap(),
      static_cast<int>(parsedCoins),
      parsedCreatedAt.unwrap(),
      parsedHasTrajectory.unwrap(),
    });
  }

  return Ok(std::move(replays));
}

Result<ReplayViews> Client::parseReplayList(web::WebResponse const& response) {
  if (auto status = expectSuccess(response); status.isErr()) return Err(status.unwrapErr());

  auto json = response.json();
  if (json.isErr() || !json.unwrap().isObject()) return Err("Invalid server response");

  auto parseView = [&json](char const* name) -> Result<std::vector<ReplaySummary>> {
    auto value = json.unwrap().get(name);
    if (value.isErr()) return Err("Invalid server response");
    return parseReplayArray(value.unwrap());
  };

  auto recommended = parseView("recommended");
  auto newReplays = parseView("new");
  auto top = parseView("top");
  auto different = parseView("different");
  auto mine = parseView("mine");
  if (recommended.isErr() || newReplays.isErr() || top.isErr() || different.isErr() ||
      mine.isErr()) {
    return Err("Invalid server response");
  }

  return Ok(ReplayViews{
    std::move(recommended).unwrap(),
    std::move(newReplays).unwrap(),
    std::move(top).unwrap(),
    std::move(different).unwrap(),
    std::move(mine).unwrap(),
  });
}

Result<BotRequestStatus> Client::parseBotRequest(web::WebResponse const& response) {
  if (auto status = expectSuccess(response); status.isErr()) return Err(status.unwrapErr());

  auto data = response.data();
  GEODE_UNWRAP_INTO(auto parts, splitLengthPrefixed(data));
  GEODE_UNWRAP_INTO(auto json, matjson::parse(std::string(parts.first.begin(), parts.first.end())));

  BotRequestStatus request{
    .queuePosition = json["position"].as<int>().unwrapOrDefault(),
    .queueLength = json["queue_length"].as<int>().unwrapOrDefault(),
    .bestTick = json["best_tick"].as<int>().unwrapOrDefault(),
    .failedReason = json["failed_reason"].asString().unwrapOrDefault(),
    .replay = ByteVector(parts.second.begin(), parts.second.end()),
  };

  auto limit = json["limit_seconds"].as<int>().unwrapOrDefault();
  auto elapsed = json["elapsed_seconds"].asDouble().unwrapOrDefault();
  request.secondsLeft = std::max(0, limit - static_cast<int>(elapsed));

  auto state = json["state"].asString().unwrapOrDefault();
  if (state == "queued")
    request.state = BotRequestStatusState::Queued;
  else if (state == "running")
    request.state = BotRequestStatusState::Running;
  else if (state == "stopping")
    request.state = BotRequestStatusState::Stopping;
  else if (state == "done")
    request.state = BotRequestStatusState::Done;
  else if (state == "failed")
    request.state = BotRequestStatusState::Failed;
  else
    return Err("Invalid server response");

  return Ok(std::move(request));
}

arc::Future<Result<bool>> Client::observe(LevelIdentity level) {
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::Required, "POST", "/v4/levels/observe", [&](auto& request) {
      request.bodyJSON(matjson::makeObject({
        {"level_id", level.id},
        {"revision", level.revision},
        {"content_hash", level.hash},
      }));
    }));
  co_return parseObserve(response);
}

arc::Future<Result<>> Client::upload(LevelIdentity level) {
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::Required, "PUT", "/v4/levels/" + level.hash + "/content",
                     [&](auto& request) { request.bodyString(level.encoded); }));
  co_return expectSuccess(response);
}

arc::Future<Result<ReplayViews>> Client::listReplays(std::string hash) {
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::Optional, "GET", "/v4/levels/" + hash + "/replays"));
  co_return parseReplayList(response);
}

arc::Future<Result<AcceptedReplay>> Client::replay(std::string hash, std::string id) {
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::None, "GET", "/v4/levels/" + hash + "/replays/" + id,
                     [](auto& request) { request.header("Cache-Control", "no-cache"); }));
  co_return parseReplay(response);
}

arc::Future<Result<>> Client::submit(std::string hash, ByteVector replay) {
  auto encoded = utils::base64::encode(replay, utils::base64::Base64Variant::Normal);
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::Required, "POST", "/v4/submissions", [&](auto& request) {
      request.bodyJSON(matjson::makeObject({{"content_hash", hash}, {"replay_base64", encoded}}));
    }));
  co_return expectSuccess(response);
}

arc::Future<Result<>> Client::vote(std::string hash, std::string replayID, int value) {
  GEODE_CO_UNWRAP_INTO(auto response,
    co_await send(Auth::Required, "PUT", "/v4/levels/" + hash + "/replays/" + replayID + "/vote",
      [&](auto& request) { request.bodyJSON(matjson::makeObject({{"vote", value}})); }));
  co_return expectSuccess(response);
}

arc::Future<Result<>> Client::report(Report report) {
  std::vector<matjson::Value> segments;
  segments.reserve(report.segments.size());

  for (auto const& segment : report.segments) {
    segments.push_back(matjson::makeObject({
      {"sequence", segment.sequence},
      {"mode", segmentModeName(segment.mode)},
      {"start_tick", segment.startTick},
      {"end_tick", segment.endTick},
      {"outcome", segmentOutcomeName(segment.outcome)},
    }));
  }

  auto body = matjson::makeObject({
    {"session_id", report.session.sessionID},
    {"level_id", report.session.levelID},
    {"revision", report.session.revision},
    {"content_hash", report.session.contentHash},
    {"ended", report.ended},
    {"segments", matjson::Value(std::move(segments))},
  });
  GEODE_CO_UNWRAP_INTO(auto response, co_await send(Auth::Required, "POST", "/v4/report/sessions",
                                        [&](auto& request) { request.bodyJSON(body); }));
  co_return expectSuccess(response);
}

arc::Future<Result<>> Client::crashReport(std::string revision, std::string log) {
  GEODE_CO_UNWRAP_INTO(
    auto response, co_await send(Auth::None, "POST", "/v4/crash-reports", [&](auto& request) {
      request.bodyJSON(matjson::makeObject({{"mod_revision", revision}, {"log", log}}));
    }));
  co_return expectSuccess(response);
}

arc::Future<Result<BotRequestStatus>> Client::startBotRequest(std::string encodedLevel) {
  auto result = co_await send(Auth::Required, "PUT", "/v4/bot/request", [&](auto& request) {
    request.bodyString(encodedLevel);
    request.timeout(asp::Duration::fromSecs(120));  // big levels may be uploaded
  });
  GEODE_CO_UNWRAP_INTO(auto response, std::move(result));
  if (response.code() == 503) co_return Err("GDX's queue is full, try again later");
  if (response.code() == 429) co_return Err("You've used all your GDX runs for now");

  co_return parseBotRequest(response);
}

arc::Future<Result<BotRequestStatus>> Client::botRequestStatus(int bestTick) {
  auto result = co_await send(Auth::Required, "GET", "/v4/bot/request",
    [&](auto& request) { request.param("best_tick", bestTick); });
  GEODE_CO_UNWRAP_INTO(auto response, std::move(result));
  if (response.code() == 404) {
    co_return Ok(BotRequestStatus{
      .state = BotRequestStatusState::Failed,
      .failedReason = "GDX request failed",
    });
  }

  co_return parseBotRequest(response);
}

arc::Future<Result<>> Client::stopBotRequest() {
  auto result = co_await send(Auth::Required, "POST", "/v4/bot/request/stop");
  GEODE_CO_UNWRAP_INTO(auto response, std::move(result));

  co_return expectSuccess(response);
}

}
