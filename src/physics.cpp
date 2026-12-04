#include "Physics.hpp"

#include <algorithm>
#include <cmath>

#include "SubtickInputs.hpp"

using namespace subtickinputs;

namespace subtickinputs::physics {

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

	// PlayerObject::playerIsFalling, but for the given velocity instead of m_yVelocity
	static bool isYVelocityFalling(PlayerObject* player, double yVel, float threshold) {
		return yVel * player->flipMod() < threshold;
	}

	// PlayerObject::playerIsFallingBugged, but for the given velocity instead of m_yVelocity
	static bool isYVelocityFallingBugged(PlayerObject* player, double yVel) {
		if (player->m_isSideways || player->m_isPlatformer || player->m_isSwing || player->m_fixGravityBug) {
			return isYVelocityFalling(player, yVel, static_cast<float>(player->m_gravity + player->m_gravity));
		}

		// legacy version, this was the "playerIsFalling" of pre-2.2
		if (player->m_isUpsideDown) return yVel > player->m_gravity + player->m_gravity;

		float signedGravity = static_cast<float>(player->m_unkA99 ? -player->m_gravity : player->m_gravity);
		return yVel < signedGravity + signedGravity;
	}

	// the gravity from PlayerObject::updateJump, yVel is the velocity updateJump starts with
	static float getGravityDelta(PlayerObject* player, double yVel, float scaledDt) {
		if (player->m_isDart) return 0.0f;

		if (player->m_isRobot && player->m_isRising && player->m_jumpBuffered && !player->m_touchedPad &&
			player->m_accelerationOrSpeed < 1.5f) {
			return 0.0f;
		}

		bool jumpBuffered = player->m_jumpBuffered;
		bool fallingBugged = isYVelocityFallingBugged(player, yVel);
		bool isMini = player->m_vehicleSize != 1.0f;

		float rawBaseGravity = player->isInBasicMode() ? static_cast<float>(player->m_gravity) : 0.958199f;
		float baseGravity = rawBaseGravity * player->m_gravityMod;
		float sizeFactor = isMini ? (player->isFlying() ? 0.85f : 0.8f) : 1.0f;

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
		if (player->m_isDart || isYVelocityUncapped(player, preGravityYVel)) return yVel;

		float sizeScale = (player->m_vehicleSize != 1.0f && !player->m_isSwing) ? 0.85f : 1.0f;
		float modeScale = player->m_isSwing ? 1.0f : 0.8f;

		double fallCap = modeScale * -8.0f / sizeScale;
		double riseCap = 8.0f / sizeScale;
		return std::clamp(uprightYVel, fallCap, riseCap) * flipMod;
	}

	double roundVelocity(double value) {
		if (config::velocityUnroundingEnabled) {
			return value;
		} else {
			int integerPart = static_cast<int>(value);
			return std::round((value - integerPart) * 1000.0) / 1000.0 + integerPart;
		}
	}

	double advanceYVelocity(PlayerObject* player, double yVel, float scaledDt, bool isSubtickVelocity) {
		if (player->m_isDead || player->m_isLocked) return yVel;

		// clang-format off
		auto roundIfNeeded = [isSubtickVelocity](double value) {
			return isSubtickVelocity ? value : roundVelocity(value);
		};
		// clang-format on

		double preGravityYVel = yVel;
		yVel = roundIfNeeded(yVel - getGravityDelta(player, preGravityYVel, scaledDt));
		yVel = roundIfNeeded(applyYVelocityCaps(player, preGravityYVel, yVel));
		yVel = roundIfNeeded(yVel + getStateForceDelta(player, scaledDt));

		// vanilla zeroes velocity in every tick spent dashing, so no time passing (scaledDt == 0) means nothing zeroed
		// this also keeps compatibility with like dash swift clicks
		if (player->m_isDashing && scaledDt > 0.0f) yVel = 0.0;

		return yVel;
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
