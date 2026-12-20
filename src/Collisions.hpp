#pragma once

#include <optional>

#include "Prelude.hpp"

// read-only recreations of the y parts of GJBaseGameLayer::checkCollisions,
// so sip can tell where a tick's movement would end up after collisions without running them
namespace subtickinputs::collisions {

	// the y checkCollisions would leave the player at, given the position after PlayerObject::update
	// nullopt for a tick it can't predict yet
	std::optional<float> getCollidedY(PlayerObject* player, const CCPoint& pos);

} // namespace subtickinputs::collisions
