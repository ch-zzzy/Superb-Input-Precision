#pragma once

#include "Prelude.hpp"

// recreations of parts of PlayerObject's y physics that take the velocity to work on
// so they can run on subtick velocities without modifying said PlayerObject

// also some sip helpers built on them
namespace subtickinputs::physics {

	// the rounding from setYVelocity
	double roundVelocity(double value);

	// the yvel redirectPlayerForce sets, given the yvel from before the redirect
	double getRedirectedYVelocity(
		PlayerObject* player, double yVel, float rotation, float modifier, float minimum, float maximum);

	// the yvel updateJump sets for a swing click, given the yvel from before the click
	double getSwingJumpYVelocity(double yVel);

	// the yvel updateJump sets for a ufo click (including the upward speed kept from a slope),
	// given the yvel from before the click
	double getUfoJumpYVelocity(PlayerObject* player, double yVel);

	// the yvel after scaledDt worth (could be a fraction of a tick) of what PlayerObject::update does,
	// given the player's current state (does not cover platformer)
	// subtick velocities are never rounded, regardless of velocity unrounding settings
	double advanceYVelocity(PlayerObject* player, double yVel, float scaledDt, bool isSubtickVelocity);

	// the x displacement after physicsDt worth of what PlayerObject::update does
	// (doesn't cover platformer)
	double getXDisplacement(PlayerObject* player, float physicsDt);

	// the y displacement after scaledDt worth (ideally NOT a fraction) of what PlayerObject::update does,
	// given the player's current state
	// does NOT account for like collisions and stuff as those happen after PlayerObject::update
	double getYDisplacement(PlayerObject* player, float scaledDt, float physicsDt);

	// the position along the axis that update applies the y displacement to
	float getMovementAxisPos(PlayerObject* player);

} // namespace subtickinputs::physics
