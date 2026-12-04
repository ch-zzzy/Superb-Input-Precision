#pragma once

#include "SubtickInputs.hpp"

// recreation of the y movement from PlayerObject::update, updateJump and setYVelocity
namespace subtickinputs::physics {

	// emulates the rounding from setYVelocity
	double roundVelocity(double value);

	// the y velocity after scaledDt worth (could be a fraction of a tick) of what PlayerObject::update does,
	// given the player's current state
	// subtick velocities are never rounded, regardless of velocity unrounding settings
	double advanceYVelocity(PlayerObject* player, double yVel, float scaledDt, bool isSubtickVelocity);

	// the y displacement after scaledDt worth (ideally NOT a fraction) of what PlayerObject::update does,
	// given the player's current state
	// does NOT account for like collisions and stuff as those happen after PlayerObject::update
	double getYDisplacement(PlayerObject* player, float scaledDt, float physicsDt);

	// the position along the axis that update applies the y displacement to
	float getMovementAxisPos(PlayerObject* player);

} // namespace subtickinputs::physics
