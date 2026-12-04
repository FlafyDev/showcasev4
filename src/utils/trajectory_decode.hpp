#pragma once

#include <Geode/Geode.hpp>

#include "models/trajectory.hpp"

#include <cstdint>
#include <span>

namespace showcase {

// Decodes the trajectory binary format: TRJ3
geode::Result<Trajectory> trajectoryDecode(std::span<uint8_t const> bytes);

}
