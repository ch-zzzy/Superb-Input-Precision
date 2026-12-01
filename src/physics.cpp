#include "Physics.hpp"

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

	double roundVelocity(double value) {
		if (config::velocityUnroundingEnabled) {
			return value;
		} else {
			int integerPart = static_cast<int>(value);
			return std::round((value - integerPart) * 1000.0) / 1000.0 + integerPart;
		}
	}

	float getRawDeltaVel(PlayerObject* player, float scaledDt) {
		if (player->m_isDart) return 0.0f;

		if (player->m_isRobot && player->m_isRising && player->m_jumpBuffered && !player->m_touchedPad &&
			player->m_accelerationOrSpeed < 1.5f) {
			return 0.0f;
		}

		bool jumpBuffered = player->m_jumpBuffered;
		bool fallingBugged = player->playerIsFallingBugged();
		bool isMini = player->m_vehicleSize != 1.0f;

		float rawBaseGravity = player->isInBasicMode() ? static_cast<float>(player->m_gravity) : 0.958199f;
		float baseGravity = rawBaseGravity * player->m_gravityMod;
		float sizeFactor = isMini ? (player->isFlying() ? 0.85f : 0.8f) : 1.0f;

		float gravPerTick;

		if (player->m_isShip) {
			bool isFalling = player->playerIsFalling(0.0f);
			bool forceNegative = player->m_isAccelerating ? isFalling : jumpBuffered;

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

		double yVel = roundVelocity(player->m_yVelocity - getRawDeltaVel(player, scaledDt));
		yVel = roundVelocity(yVel + getStateForceDelta(player, scaledDt));
		return yVel * scaledDt;
	}

	float getMovementAxisPos(PlayerObject* player) {
		return player->m_isSideways ? player->getPositionX() : player->getPositionY();
	}

} // namespace subtickinputs::physics
