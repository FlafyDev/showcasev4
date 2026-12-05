#pragma once

#include <string>

namespace showcase {

// A short, stable name for a replay of a level (6 English characters)
std::string replayCode(std::string const& levelHash, std::string const& replayID);

}
