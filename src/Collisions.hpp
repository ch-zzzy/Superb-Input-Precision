#pragma once

#include <optional>

#include "Prelude.hpp"

// read-only recreations of the y parts of GJBaseGameLayer::checkCollisions,
// so sip can tell where a tick's movement would end up after collisions without running them
namespace subtickinputs::collisions {

	// the y checkCollisions would leave the player at, given update moved it to movedPos
	// nullopt when it runs into something it doesn't recreate
	std::optional<float> getCollidedY(PlayerObject* player, const CCPoint& movedPos);

} // namespace subtickinputs::collisions
