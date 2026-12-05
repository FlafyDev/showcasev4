#include "replay_code.hpp"

#include <cstdint>

namespace showcase {

std::string replayCode(std::string const& levelHash, std::string const& replayID) {
  constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  // FNV-1a
  uint64_t hash = 1469598103934665603ull;
  for (auto byte : levelHash + ":" + replayID) {
    hash ^= static_cast<uint8_t>(byte);
    hash *= 1099511628211ull;
  }

  std::string code(6, 'A');
  for (auto& character : code) {
    character = alphabet[hash & 31];
    hash >>= 5;
  }
  return code;
}

}
