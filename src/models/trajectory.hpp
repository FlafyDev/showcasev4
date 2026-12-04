#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace showcase {

// Trajectory data (recorded server-side for each verified replay)

enum class GameMode : uint8_t { Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing };
enum class Locomotion : uint8_t { None, Idle, Run, Jump, Fall };
enum class VisualEventType : uint8_t {
  ModeChanged,
  GravityFlipped,
  DashStarted,
  DashStopped,
  Teleported,
  VisibilityChanged,
  WavePoint,
  Completed,
};

struct PlayerState {
  float x;
  float y;
  float rotation;
  float vehicleSize;
  float waveSize;
  float dashAngle;
  GameMode mode;
  uint8_t gameplayRotation;  // Quarter turns
  Locomotion locomotion;
  bool visible;
  bool mini;
  bool gravityInverted;
  bool dashing;
};

struct TrajectorySample {
  PlayerState player1;
  std::optional<PlayerState> player2;
};

struct VisualEvent {
  uint32_t tick;
  uint8_t player;
  VisualEventType type;
  GameMode mode;   // ModeChanged
  float x, y;      // WavePoint
  bool goingLeft;  // WavePoint
};

struct Trajectory {
  uint32_t firstTick;
  std::vector<TrajectorySample> samples;  // One per tick from firstTick
  std::vector<VisualEvent> events;        // Sorted by tick

  size_t indexAt(uint32_t tick) const {
    return std::min<size_t>(tick > firstTick ? tick - firstTick : 0, samples.size() - 1);
  }
};

}
