#include "Collisions.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <optional>

#include "Config.hpp"

using namespace subtickinputs;

namespace subtickinputs::collisions {

	// GJBaseGameLayer::checkCollisions
	std::optional<float> getCollidedY(PlayerObject* player, const CCPoint& movedPos) {
		if (player->m_isDart || player->m_isSideways) return std::nullopt;

		GJBaseGameLayer* gameLayer = player->m_gameLayer;
		auto& gameState = gameLayer->m_gameState;
		float currentY = movedPos.y;

		// m_unkAngle1 is the player's "height" (separate from hitbox height, but still matches for some gamemodes)
		float halfPlayerHeight = player->m_unkAngle1 * 0.5f;
		float miniOffset = 0.0f;
		if (player->m_vehicleSize != 1.0f) miniOffset = (1.0f - player->m_vehicleSize) * halfPlayerHeight;

		// "portal bounds" are the floor and ceiling that ship, ufo, ball, spider, and swing (and anything in dual)
		// get instead of the level floor, unless free mode is on
		bool usesPortalBounds = (player->usingWallLimitedMode() || gameState.m_isDualMode) && !gameState.m_isFreeMode;

		// level floor
		float floorY = (halfPlayerHeight + 90.0f) - miniOffset;
		bool isBelowFloor = currentY < floorY && !usesPortalBounds;
		bool snapsToFloor = player->m_isUpsideDown ? player->isSafeFlip(0.1f) : !player->m_isRising;
		if (isBelowFloor && snapsToFloor) {
			// vanilla returns right after an upside down snap, skipping everything below
			if (player->m_isUpsideDown) return floorY;
			currentY = floorY;
		}

		// portal floor and ceiling
		if (usesPortalBounds && !player->m_wasTeleported) {
			float ceilingLine = (gameLayer->getMaxPortalY() - halfPlayerHeight) + miniOffset;
			float floorLine = (halfPlayerHeight + gameLayer->getMinPortalY()) - miniOffset;

			// the out of bounds checks read m_wasOnSlope after checkCollisions sets it to m_isOnSlope
			// but this is before checkCollisions runs, so using m_isOnSlope is the equivalent
			bool wasOnSlope = player->m_isOnSlope;

			bool canSnapHeadSide = !player->isInBasicMode() || player->isSafeHeadTest();

			if (currentY > ceilingLine) {
				bool isOutOfBounds = wasOnSlope && currentY > (halfPlayerHeight + ceilingLine);
				bool canSnap = player->m_isUpsideDown || canSnapHeadSide;
				if (!isOutOfBounds && canSnap) currentY = ceilingLine;
			} else if (currentY < floorLine) {
				bool isOutOfBounds = wasOnSlope && currentY < (floorLine - halfPlayerHeight);
				bool canSnap = !player->m_isUpsideDown || canSnapHeadSide;

				if (!isOutOfBounds && canSnap) {
					bool isZooming = gameState.m_cameraZoom != gameState.m_targetCameraZoom;
					bool snapsHigher = !player->canStickToGround() && isZooming;
					currentY = snapsHigher ? (floorLine + 1.0f) : floorLine;
				}
			}
		}

		return currentY;
	}

} // namespace subtickinputs::collisions

class $modify(GJBaseGameLayer) {
	int checkCollisions(PlayerObject* player, float dt, bool ignoreDamage) {
		if (!config::debugModeEnabled) return GJBaseGameLayer::checkCollisions(player, dt, ignoreDamage);

		CCPoint prevPos = player->m_lastPosition;
		CCPoint movedPos = player->getPosition();
		auto predictedY = collisions::getCollidedY(player, movedPos);

		int result = GJBaseGameLayer::checkCollisions(player, dt, ignoreDamage);

		float actualY = player->getPositionY();
		if (predictedY && *predictedY != actualY) {
			int playerNumber = player->isPlayer1() ? 1 : 2;
			log::debug("collision mismatch p{}: predicted y {}, actual y {}, moved y {}, prev y {}", playerNumber,
				*predictedY, actualY, movedPos.y, prevPos.y);
		}

		return result;
	}
};
