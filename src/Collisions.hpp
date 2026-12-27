#pragma once

#include <optional>

#include "Prelude.hpp"

// read-only recreations of the y parts of GJBaseGameLayer::checkCollisions,
// so sip can tell where a tick's movement would end up after collisions without running them
namespace subtickinputs::collisions {

	// what the net y displacement would be after collisions, given a proposed yDisp from the start of the tick
	// nullopt for a tick it can't predict yet
	std::optional<double> getCollidedYDisplacement(
		PlayerObject* player, double yDisp, float segmentDt, float elapsedPhysicsDt, float physicsDt);

} // namespace subtickinputs::collisions
