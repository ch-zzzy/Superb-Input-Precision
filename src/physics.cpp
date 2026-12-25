#include "Physics.hpp"

#include <algorithm>
#include <cmath>

#include "Config.hpp"

using namespace subtickinputs;

// atp i might as well make a new PlayerObject 🫩
namespace subtickinputs::physics {

	// recreations of vanilla functions, for a given velocity

	// PlayerObject::setYVelocity
	double roundVelocity(double value) {
		if (config::velocityUnroundingEnabled) {
			return value;
		}

		int integerPart = static_cast<int>(value);
		return (std::round((value - integerPart) * 1000.0) / 1000.0) + integerPart;
	}

	// PlayerObject::playerIsFalling
	static bool isYVelocityFalling(PlayerObject* player, double yVel, float threshold) {
		return yVel * player->flipMod() < threshold;
	}

	// PlayerObject::playerIsFallingBugged
	static bool isYVelocityFallingBugged(PlayerObject* player, double yVel) {
		if (player->m_isSideways || player->m_isPlatformer || player->m_isSwing || player->m_fixGravityBug) {
			return isYVelocityFalling(player, yVel, static_cast<float>(player->m_gravity + player->m_gravity));
		}

		// legacy version, this was the "playerIsFalling" of pre-2.2
		if (player->m_isUpsideDown) return yVel > player->m_gravity + player->m_gravity;

		float gravity = static_cast<float>(player->m_gravity);
		float signedGravity = player->m_unkA99 ? -gravity : gravity;
		return yVel < signedGravity + signedGravity;
	}

	// PlayerObject::redirectPlayerForce
	double getRedirectedYVelocity(
		PlayerObject* player, double yVel, float rotation, float modifier, float minimum, float maximum) {
		float xVelFloat = static_cast<float>(player->m_platformerXVelocity);
		float yVelFloat = static_cast<float>(yVel);
		CCPoint force(xVelFloat, yVelFloat);

		float radians = rotation * 0.017453292f;
		float turn = GJBaseGameLayer::convertToClosestDirection(radians - std::atan2(force.y, force.x), 3.1415927f);
		if (turn != 0.0f) {
			float turnCos = std::cos(turn);
			float turnSin = std::sin(turn);
			force = CCPoint((turnCos * force.x) - (turnSin * force.y), (turnCos * force.y) + (turnSin * force.x));
		}
		force *= modifier;

		float length = std::sqrt((force.y * force.y) + (force.x * force.x));
		if (maximum > 0.0f && length > maximum) {
			force *= maximum / length;
		} else if (minimum > 0.0f && minimum > length) {
			if (length != 0.0f) {
				force *= minimum / length;
			} else {
				force = CCPoint(std::cos(radians) * minimum, std::sin(radians) * minimum);
			}
		}

		return player->m_isSideways ? force.x : force.y;
	}

	// pieces of PlayerObject::update and updateJump

	// orbs and pads like red and black uncap the speed (m_isAccelerating) until it's back in range
	// which updateJump checks at its start, before gravity
	// the flag alone only gives info about what is currently in m_yVelocity
	static bool isYVelocityUncapped(PlayerObject* player, double yVel) {
		if (!player->m_isAccelerating) return false;

		float sizeScale = player->m_vehicleSize != 1.0f ? 0.85f : 1.0f;
		double riseLimit = 8.0f / sizeScale;
		double fallLimit = -6.4f / sizeScale;

		double uprightYVel = yVel * player->flipMod();
		bool backInRange = uprightYVel > fallLimit && uprightYVel < riseLimit;

		return !backInRange;
	}

	// the gravity from updateJump, yVel is the velocity updateJump starts with
	static float getGravityDelta(PlayerObject* player, double yVel, float scaledDt) {
		if (player->m_isRobot && player->m_isRising && player->m_jumpBuffered && !player->m_touchedPad &&
			player->m_accelerationOrSpeed < 1.5f) {
			return 0.0f;
		}

		bool jumpBuffered = player->m_jumpBuffered;
		bool fallingBugged = isYVelocityFallingBugged(player, yVel);
		bool isMini = player->m_vehicleSize != 1.0f;

		float rawBaseGravity = player->isInBasicMode() ? static_cast<float>(player->m_gravity) : 0.958199f;
		float baseGravity = rawBaseGravity * player->m_gravityMod;
		float sizeFactor = 1.0f;
		if (isMini) sizeFactor = player->isFlying() ? 0.85f : 0.8f;

		float gravPerTick;

		if (player->m_isShip) {
			bool isFalling = isYVelocityFalling(player, yVel, 0.0f);
			bool forceNegative = isYVelocityUncapped(player, yVel) ? isFalling : jumpBuffered;

			float shipYVelFactor = 0.8f;
			if (forceNegative) shipYVelFactor = -1.0f;
			if (!jumpBuffered && !fallingBugged) shipYVelFactor = 1.2f;

			if (player->m_isPlatformer) baseGravity *= 0.8f;

			float effectiveBaseGrav = shipYVelFactor >= 0.0f ? baseGravity : rawBaseGravity;
			float gravCoeff = (jumpBuffered && fallingBugged) ? 0.5f : 0.4f;

			gravPerTick = scaledDt * effectiveBaseGrav * shipYVelFactor * gravCoeff / sizeFactor;
		} else if (player->m_isBird) {
			float ufoYVelFactor = fallingBugged ? 0.8f : 1.2f;
			gravPerTick = scaledDt * baseGravity * ufoYVelFactor * 0.5f / sizeFactor;
		} else if (player->m_isSwing) {
			float swingSizeFactor = isMini ? 0.6f : 0.4f;
			gravPerTick = scaledDt * baseGravity * swingSizeFactor;
		} else {
			float gravCoeff = 1.0f;
			if (player->m_isBall || player->m_isSpider)
				gravCoeff = 0.6f;
			else if (player->m_isRobot)
				gravCoeff = 0.9f;

			gravPerTick = scaledDt * baseGravity * gravCoeff;
		}

		return player->flipMod() * gravPerTick;
	}

	// the speed caps updateJump applies right after gravity
	// vanilla mirrors each cap when upside down, done here by capping the velocity as if it were upright
	static double applyYVelocityCaps(PlayerObject* player, double preGravityYVel, double yVel) {
		int flipMod = player->flipMod();
		double uprightYVel = yVel * flipMod;

		if (!player->isFlying()) {
			// the jump branch (m_isRising) has no cap, only falling does
			if (player->m_isRising) return yVel;
			return std::max(uprightYVel, -15.0) * flipMod;
		}

		// gd checks if the velocity *before gravity* is already uncapped
		if (isYVelocityUncapped(player, preGravityYVel)) return yVel;

		bool usesMiniScale = player->m_vehicleSize != 1.0f && !player->m_isSwing;
		float sizeScale = usesMiniScale ? 0.85f : 1.0f;
		float modeScale = player->m_isSwing ? 1.0f : 0.8f;

		double fallCap = modeScale * -8.0f / sizeScale;
		double riseCap = 8.0f / sizeScale;
		return std::clamp(uprightYVel, fallCap, riseCap) * flipMod;
	}

	// the y velocity added by force blocks in PlayerObject::update
	static double getStateForceDelta(PlayerObject* player, float scaledDt) {
		if (player->m_stateForce <= 0) return 0.0;

		float modeForceScale = 1.0f;
		if (player->m_isShip) {
			modeForceScale = 0.47f;
		} else if (player->m_isBird) {
			modeForceScale = 0.58f;
		} else if (player->m_isSwing) {
			modeForceScale = 0.4f;
		} else if (player->m_isBall || player->m_isSpider) {
			modeForceScale = 0.6f;
		} else if (player->m_isRobot) {
			modeForceScale = 0.9f;
		}

		if (player->m_vehicleSize != 1.0f) {
			if (player->m_isShip) {
				modeForceScale = 0.5875f;
			} else if (player->m_isBird) {
				modeForceScale = 0.72499996f;
			} else if (player->m_isSwing) {
				modeForceScale = 0.61538464f;
			}
		}

		return static_cast<double>(scaledDt * player->m_stateForceVector.y * modeForceScale);
	}

	double getSwingJumpYVelocity(double yVel) {
		return static_cast<float>(yVel) * 0.8f;
	}

	double getUfoJumpYVelocity(PlayerObject* player, double yVel) {
		float jumpSpeed = player->m_vehicleSize != 1.0f ? (8.0f * 0.85f) : 7.0f;
		int flipMod = player->flipMod();
		if (yVel * flipMod >= jumpSpeed) return yVel;

		double jumpYVel = jumpSpeed * flipMod;

		// jumping while going up a slope keeps some of the slope's upward speed (capped at 1.4x the jump)
		// cube, ball, and robot do this too, but their jumps always overwrite so only ufo needs it recreated
		// unlike the jump itself, vanilla doesn't flip the slope speed or its cap when upside down
		if ((player->m_isOnSlope || player->m_wasOnSlope) && player->m_slopeVelocity > 0.0f) {
			double slopeJumpCap = static_cast<float>(jumpYVel * 1.4);
			return std::min(jumpYVel + (player->m_slopeVelocity * 0.5f), slopeJumpCap);
		}

		return jumpYVel;
	}

	// the yvel updateJump sets for wave on every tick, which ignores the previous yvel
	// this would probably break if the player is somehow in platformer while in wave
	// but that's lowk on you if you doing that 😂
	static double getWaveYVelocity(PlayerObject* player) {
		int bufferMod = player->m_jumpBuffered ? 1 : -1;
		return player->getCurrentXVelocity() * player->flipMod() * bufferMod;
	}

	// sip helpers

	double advanceYVelocity(PlayerObject* player, double yVel, float scaledDt, bool isSubtickVelocity) {
		if (player->m_isDead || player->m_isLocked) return yVel;

		// clang-format off
		auto roundIfNeeded = [isSubtickVelocity](double value) {
			return isSubtickVelocity ? value : roundVelocity(value);
		};
		// clang-format on

		if (player->m_isDart) {
			yVel = roundIfNeeded(getWaveYVelocity(player));
		} else {
			double preGravityYVel = yVel;
			yVel = roundIfNeeded(yVel - getGravityDelta(player, preGravityYVel, scaledDt));
			yVel = roundIfNeeded(applyYVelocityCaps(player, preGravityYVel, yVel));
		}

		yVel = roundIfNeeded(yVel + getStateForceDelta(player, scaledDt));

		// vanilla zeroes velocity in every tick spent dashing, so no time passing (scaledDt == 0) means nothing zeroed
		// this also keeps compatibility with like dash swift clicks
		if (player->m_isDashing && scaledDt > 0.0f) yVel = 0.0;

		return yVel;
	}

	double getXDisplacement(PlayerObject* player, float physicsDt) {
		if (player->m_isDead || player->m_isLocked) return 0.0;

		double xOffset = player->getCurrentXVelocity() * physicsDt;
		return (xOffset * player->reverseMod()) + player->m_reverseSyncStep;
	}

	double getYDisplacement(PlayerObject* player, float scaledDt, float physicsDt) {
		if (player->m_isDead || player->m_isLocked) return 0.0;

		double xOffset = player->getCurrentXVelocity() * physicsDt;

		if (player->m_isDashing) {
			double dashStep = player->m_isPlatformer ? scaledDt : xOffset;
			return player->m_dashY * dashStep;
		}

		if (player->m_isDart) {
			int bufferMod = player->m_jumpBuffered ? 1 : -1;
			double yOffset = std::abs(xOffset) * player->flipMod() * bufferMod;
			return player->m_vehicleSize != 1.0f ? yOffset * 2.0 : yOffset;
		}

		return advanceYVelocity(player, player->m_yVelocity, scaledDt, false) * scaledDt;
	}

	float getMovementAxisPos(PlayerObject* player) {
		return player->m_isSideways ? player->getPositionX() : player->getPositionY();
	}

} // namespace subtickinputs::physics
