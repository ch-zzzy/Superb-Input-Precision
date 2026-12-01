#pragma once

#include "SubtickInputs.hpp"

// recreation of the y movement from PlayerObject::update, updateJump and setYVelocity
namespace subtickinputs::physics {

	// emulates the rounding from setYVelocity
	double roundVelocity(double value);

	// the gravity from PlayerObject::updateJump
	float getRawDeltaVel(PlayerObject* player, float scaledDt);

	// the y displacement PlayerObject::update would apply this tick, given the player's current state
	// does NOT account for like collisions and stuff as those happen after PlayerObject::update
	double getYDisplacement(PlayerObject* player, float scaledDt, float physicsDt);

	// the position along the axis that update applies the y displacement to
	float getMovementAxisPos(PlayerObject* player);

} // namespace subtickinputs::physics
