#include "trajectory_decode.hpp"

#include <array>
#include <cstring>

namespace showcase {

// Decodes the trajectory binary format; TRJ3

namespace {
struct Reader {
  std::span<uint8_t const> bytes;
  size_t at = 0;
  bool failed = false;

  uint64_t le(size_t size) {
    uint64_t value = 0;
    if (bytes.size() - at < size) {
      failed = true;
      return 0;
    }
    for (size_t index = 0; index < size; ++index) value |= uint64_t(bytes[at++]) << (8 * index);
    return value;
  }

  uint64_t varint() {
    uint64_t value = 0;
    for (int shift = 0; shift < 64 && at < bytes.size(); shift += 7) {
      auto byte = bytes[at++];
      value |= uint64_t(byte & 0x7f) << shift;
      if (!(byte & 0x80)) return value;
    }
    failed = true;
    return 0;
  }

  int64_t zigzag() {
    auto value = varint();
    return int64_t(value >> 1) ^ -int64_t(value & 1);
  }
};

using Row = std::array<int64_t, 10>;

std::vector<Row> readColumns(Reader& reader, size_t count) {
  std::vector<Row> rows(count);
  for (size_t column = 0; column < 10 && !reader.failed; ++column) {
    if (column < 6) {
      uint64_t value = 0, velocity = 0;

      for (auto& row : rows) {
        if (column < 2) velocity += reader.zigzag();

        value += column < 2 ? velocity : reader.zigzag();
        row[column] = int64_t(value);
      }
      continue;
    }

    for (size_t index = 0; index < count && !reader.failed;) {
      auto value = reader.varint();
      auto run = reader.varint();
      if (run == 0 || run > count - index) reader.failed = true;
      for (; run && !reader.failed; --run) rows[index++][column] = int64_t(value);
    }
  }
  return rows;
}

std::optional<PlayerState> toState(Row const& row) {
  if (row[3] <= 0 || row[4] <= 0 || uint64_t(row[6]) > 7 || uint64_t(row[7]) > 3 ||
      uint64_t(row[8]) > 4) {
    return std::nullopt;
  }

  return PlayerState{
    .x = row[0] / 256.f,
    .y = row[1] / 256.f,
    .rotation = row[2] / 128.f,
    .vehicleSize = row[3] / 4096.f,
    .waveSize = row[4] / 4096.f,
    .dashAngle = row[5] / 128.f,
    .mode = GameMode(row[6]),
    .gameplayRotation = uint8_t(row[7]),
    .locomotion = Locomotion(row[8]),
    .visible = bool(row[9] & 1),
    .mini = bool(row[9] & 2),
    .gravityInverted = bool(row[9] & 16),
    .dashing = bool(row[9] & 32),
  };
}
}

geode::Result<Trajectory> trajectoryDecode(std::span<uint8_t const> bytes) {
  Reader reader{bytes};

  if (bytes.size() < 24 || std::memcmp(bytes.data(), "TRJ3", 4) || bytes[4] != 2 ||
      bytes[5] != 240 || bytes[6] != 4 || bytes[7] != 0) {
    return geode::Err("Unsupported trajectory format");
  }

  reader.at = 8;

  Trajectory trajectory{.firstTick = uint32_t(reader.le(4))};

  reader.le(4);  // Final tick
  size_t count = reader.le(4);
  size_t eventCount = reader.le(4);

  if (count == 0 || count > 250000 || eventCount > count * 16 + 1) {
    return geode::Err("Invalid trajectory header");
  }

  std::vector<bool> hasPlayer2;

  for (bool present = false; hasPlayer2.size() < count && !reader.failed; present = !present) {
    auto run = reader.varint();
    if (run > count - hasPlayer2.size()) reader.failed = true;
    if (!reader.failed) hasPlayer2.insert(hasPlayer2.end(), run, present);
  }

  for (size_t index = 0; index < count; ++index) reader.zigzag();  // Progress

  auto players1 = readColumns(reader, count);
  auto players2 = readColumns(reader, std::count(hasPlayer2.begin(), hasPlayer2.end(), true));

  for (size_t index = 0, player2 = 0; index < count && !reader.failed; ++index) {
    auto state1 = toState(players1[index]);
    auto state2 = hasPlayer2[index] ? toState(players2[player2++]) : std::nullopt;
    if (!state1 || (hasPlayer2[index] && !state2)) reader.failed = true;
    if (!reader.failed) trajectory.samples.push_back({*state1, state2});
  }

  for (size_t index = 0; index < eventCount && !reader.failed; ++index) {
    VisualEvent event{.tick = uint32_t(reader.le(4)), .player = uint8_t(reader.le(1))};
    auto type = reader.le(1);
    size_t size = reader.le(2);

    if (reader.failed || event.player > 1 || type > 7 || bytes.size() - reader.at < size) {
      reader.failed = true;
      break;
    }

    event.type = VisualEventType(type);
    Reader payload{bytes.subspan(reader.at, size)};
    reader.at += size;

    if (event.type == VisualEventType::ModeChanged) {
      event.mode = GameMode(std::min<uint64_t>(payload.le(1), 7));
    } else if (event.type == VisualEventType::WavePoint) {
      event.x = int32_t(payload.le(4)) / 256.f;
      event.y = int32_t(payload.le(4)) / 256.f;
      event.goingLeft = payload.le(1) & 4;
    }

    if (payload.failed) reader.failed = true;

    trajectory.events.push_back(event);
  }

  if (reader.failed || reader.at != bytes.size()) return geode::Err("Invalid trajectory");

  return geode::Ok(std::move(trajectory));
}

}
