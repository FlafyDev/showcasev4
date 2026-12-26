#pragma once

#include <Geode/Geode.hpp>

#include <string>

namespace showcase {

enum class BotRequestStatusState { Queued, Running, Stopping, Done, Failed };

struct BotRequestStatus {
  BotRequestStatusState state = BotRequestStatusState::Queued;
  int queuePosition = 0;
  int queueLength = 0;
  int bestTick = 0;
  int secondsLeft = 0;
  std::string failedReason;
  geode::ByteVector replay;
};

}
