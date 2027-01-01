#pragma once

#include <optional>

#include "Prelude.hpp"

// read-only recreations of the y parts of GJBaseGameLayer::checkCollisions,
// so sip can tell where a tick's movement would end up after collisions without running them
namespace subtickinputs::collisions {

	// where collisions would leave the player
	struct CollisionResult {
		double m_yDisp; // from the start of the tick
		double m_yVelocity;
		GameObject* m_touchedBlock; // the last block that snapped the player, if any
	};

	// given a proposed ydisp relative to the start of the tick, and the yvel at that point
	// nullopt for a tick it can't predict yet
	std::optional<CollisionResult> predictCollisions(
		PlayerObject* player, double yDisp, double yVelocity, float elapsedPhysicsDt, float physicsDt);

} // namespace subtickinputs::collisions
