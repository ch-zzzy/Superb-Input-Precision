#include "Collisions.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <vector>

#include "Config.hpp"
#include "Physics.hpp"

using namespace subtickinputs;

namespace subtickinputs::collisions {

	namespace {
		// the player's state while going through checkCollisions
		struct PlayerCollisionState {
			// m_lastPos is the player's position at the start of the tick, before PlayerObject::update moved it
			// it's only used to tell which side of a block the player came from, so no block changes it
			const CCPoint m_lastPos;
			CCPoint m_pos;
			double m_yVelocity;

			// copy of the player's m_groundYVelocity, the y velocity of the block they're standing on
			double m_groundYVelocity;

			// m_lastSnappedBlock and m_lastSnappedOffsetX are copies of the player's m_objectSnappedTo and m_snapDistance
			GameObject* m_lastSnappedBlock;
			double m_lastSnappedOffsetX;

			bool m_headHitFlippedGravity = false;

			// the last block that snapped the player this tick, if any
			GameObject* m_touchedBlock = nullptr;
		};
	} // namespace

	// vanilla splits the level into a grid of chunks (it calls them sections), each with its own list of objects
	// and only checks the player against objects in its chunk and surrounding chunks (including diagonals)
	// this gets those objects, in the order GJBaseGameLayer::checkCollisions goes through them
	static std::vector<GameObject*> getNearbyObjects(GJBaseGameLayer* gameLayer, const CCPoint& playerPos) {
		// you don't wanna see what these types are 😂
		auto& chunkGrid = gameLayer->m_nonEffectObjects;
		auto& objectCountGrid = gameLayer->m_nonEffectObjectsSizes;

		constexpr float MAX_POS = 10'000'000.0f; // vanilla's own limit
		int chunkXIndex = static_cast<int>(std::clamp(playerPos.x, 0.0f, MAX_POS) * gameLayer->m_sectionXFactor);
		int chunkYIndex = static_cast<int>(std::clamp(playerPos.y, 0.0f, MAX_POS) * gameLayer->m_sectionYFactor);

		std::vector<GameObject*> nearbyObjects;

		for (int xIndex : {chunkXIndex - 1, chunkXIndex, chunkXIndex + 1}) {
			bool indexIsInLevel = xIndex >= 0 && xIndex < static_cast<int>(chunkGrid.size());
			if (!indexIsInLevel || !chunkGrid[xIndex]) continue;

			auto& gridColumn = *chunkGrid[xIndex];

			for (int yIndex : {chunkYIndex - 1, chunkYIndex, chunkYIndex + 1}) {
				bool indexIsInColumn = yIndex >= 0 && yIndex < static_cast<int>(gridColumn.size());
				if (!indexIsInColumn || !gridColumn[yIndex]) continue;

				auto& chunk = *gridColumn[yIndex];

				// vanilla never shrinks a chunk's list, it only lowers this count, so anything past it is an old leftover
				int objectCount = objectCountGrid[xIndex]->at(yIndex);
				for (int i = 0; i < objectCount; i++) {
					nearbyObjects.push_back(chunk[i]);
				}
			}
		}

		// objects with the extended collision setting aren't in any chunk (they go in m_calcNonEffectObjects)
		// vanilla checks them no matter where the player is
		for (int i = 0; i < gameLayer->m_calcNonEffectObjectsSize; i++) {
			nearbyObjects.push_back(gameLayer->m_calcNonEffectObjects[i]);
		}

		return nearbyObjects;
	}

	// PlayerObject::checkSnapJumpToObject, which only moves x (the "nudge") but it can affect the y snapping indirectly
	// note: everything in this file that uses the term "snap" refers to the player's *y* getting snapped to some surface
	// but robtop also decided to add "snap" to this function's name, so oh well 🤷‍♂️
	static void nudgeXToBlock(PlayerObject* player, GameObject* block, PlayerCollisionState& playerState) {
		GameObject* lastSnappedBlock = playerState.m_lastSnappedBlock;

		// the next block's nudge reads these, so they're updated whether or not this one nudged,
		// same as vanilla's m_objectSnappedTo and m_snapDistance
		auto storeSnappedBlock = [&] {
			playerState.m_lastSnappedBlock = block;
			playerState.m_lastSnappedOffsetX = playerState.m_pos.x - block->getPositionX();
		};

		bool canNudge = lastSnappedBlock && lastSnappedBlock->m_uniqueID != block->m_uniqueID &&
			lastSnappedBlock->getType() == GameObjectType::Solid;
		if (!canNudge) {
			storeSnappedBlock();
			return;
		}

		// how many units along x a jump *should* go when it lands one block up, two blocks up, or one block down
		// (according to robtop design choices, the purpose of checkSnapJumpToObject is to actually make this happen)
		float jumpUpOneX = 120.0f;
		float jumpUpTwoX = 90.0f;
		float jumpDownOneX = 150.0f;

		// how far off the block can be from the desired jump distance and still count
		// also the most units the nudge can move the player along x
		float tolerance = 1.0f;

		float speed = player->m_playerSpeed;
		if (speed == 0.7f) {
			jumpUpOneX = 90.0f;
			jumpUpTwoX = 60.0f;
			jumpDownOneX = 120.0f;
		} else if (speed == 1.1f) {
			jumpUpOneX = 150.0f;
			jumpUpTwoX = 120.0f;
			jumpDownOneX = 195.0f;
			tolerance = 2.0f;
		} else if (speed == 1.3f) {
			jumpUpOneX = 180.0f;
			jumpUpTwoX = 135.0f;
			jumpDownOneX = 225.0f;
			tolerance = 2.0f;
		}

		// mini uses a shorter up one distance, but only at 1x, 2x and 3x
		bool isMini = player->m_vehicleSize != 1.0f;
		bool usesMiniJumpUpOneX = isMini && (speed == 0.9f || speed == 1.1f || speed == 1.3f);
		if (usesMiniJumpUpOneX) jumpUpOneX = 90.0f;

		CCPoint lastSnappedPos = lastSnappedBlock->getRealPosition();
		CCPoint blockPos = block->getRealPosition();

		auto blockIsWhereJumpLands = [&](float jumpX, float jumpY) {
			return std::abs(blockPos.x - (lastSnappedPos.x + jumpX)) <= tolerance &&
				std::abs(blockPos.y - (lastSnappedPos.y + jumpY)) <= tolerance;
		};

		int flipMod = player->flipMod();
		bool blockIsUpOne = blockIsWhereJumpLands(jumpUpOneX, flipMod * 30.0f);
		bool blockIsUpTwo = blockIsWhereJumpLands(jumpUpTwoX, flipMod * 60.0f);
		bool blockIsDownOne = blockIsWhereJumpLands(jumpDownOneX, flipMod * -30.0f);

		if (!blockIsUpOne && !blockIsUpTwo && !blockIsDownOne) {
			storeSnappedBlock();
			return;
		}

		double maxNudge = tolerance;

		// the x with the same offset on this block as on the last one
		double alignedX = static_cast<double>(block->getPositionX()) + playerState.m_lastSnappedOffsetX;
		double playerX = playerState.m_pos.x;

		// the ifs are effectively clamping the alignedX to be within maxNudge of playerX
		// but std::clamp relies on playerX and alignedX being close enough that floating point errors don't cause issues
		// plus gd uses this manual clamping
		double nudgedX = alignedX;
		if (alignedX - playerX > maxNudge) {
			nudgedX = playerX + maxNudge;
		} else if (playerX - alignedX > maxNudge) {
			nudgedX = playerX - maxNudge;
		}

		playerState.m_pos.x = static_cast<float>(nudgedX);

		storeSnappedBlock();
	}

	// PlayerObject::collidedWithObjectInternal
	// false for a block it can't predict yet
	static bool collideWithBlock(
		PlayerObject* player, GameObject* block, PlayerCollisionState& playerState, float physicsDt) {
		if (player->m_isOnSlope || !player->m_potentialSlopeMap.empty()) return false;

		// a head hit with an F block flips gravity, which changes how the next block collides
		if (playerState.m_headHitFlippedGravity) return false;

		CCPoint blockPos = block->getRealPosition();
		CCPoint lastBlockPos = block->getLastPosition();

		// how much the block grew on each side since the last tick
		float blockGrewY = block->getScalePosDelta().y;
		bool blockIsAbovePlayer = blockPos.y > playerState.m_pos.y;

		// growing moves the block's edges but not its center, so vanilla shifts the last center to make up for it
		// that way blockMovedY is how far the edge facing the player moved
		float lastBlockY = lastBlockPos.y;
		lastBlockY += blockIsAbovePlayer ? blockGrewY : -blockGrewY;

		// vanilla ignores the edge moving if the block's center didn't move, probably a bug
		float blockMovedY = 0.0f;
		if (blockPos != lastBlockPos) blockMovedY = blockPos.y - lastBlockY;

		// vanilla only cares about a block's speed when it's moving towards the player's feet
		bool blockMovesTowardsFeet = blockMovedY * player->flipMod() > 0.0f;
		float blockYVelocity = blockMovesTowardsFeet ? blockMovedY / physicsDt : 0.0f;
		if (blockMovesTowardsFeet) playerState.m_groundYVelocity = blockYVelocity;

		// how far into the block the player can be and still get snapped out instead of dying
		double margin = 10.0;
		if (player->m_stateScale > 0) margin = 15.0;
		if (player->isFlying()) margin = 6.0;
		margin += std::abs(blockYVelocity);

		float halfHitboxHeight = player->getObjectRect().size.height * 0.5f;
		double movedY = playerState.m_pos.y - playerState.m_lastPos.y;

		// the player's bottom and top edges pulled in by the margin
		// (the current one and the one from the last tick)
		// vanilla calculates these as "feet" and "head" edges that swap when upside down
		// but this ends up being equivalent

		double bottomEdge = static_cast<double>(playerState.m_pos.y - halfHitboxHeight) + margin;
		double lastBottomEdge = bottomEdge - movedY;
		double topEdge = static_cast<double>(playerState.m_pos.y + halfHitboxHeight) - margin;
		double lastTopEdge = topEdge - movedY;

		CCRect blockRect = block->getObjectRect();
		double blockTop = blockRect.getMaxY();
		double blockBottom = blockRect.getMinY();

		bool cameFromAbove = bottomEdge >= blockTop || lastBottomEdge >= blockTop;
		bool cameFromBelow = topEdge <= blockBottom || lastTopEdge <= blockBottom;

		bool isUpsideDown = player->m_isUpsideDown;

		int lastTouchedBlockID = isUpsideDown ? player->m_prevCollisionBottom : player->m_prevCollisionTop;
		bool wasTouchingBlock = block->m_uniqueID == lastTouchedBlockID;

		// flying modes and ball (or any mode with these states) snap to either side of a block,
		// everything else only to the side gravity pulls it into
		bool isEitherSideMode = player->isFlying() || player->m_isBall;
		bool hasEitherSideState = player->m_stateHitHead > 0 || player->m_stateFlipGravity > 0;
		bool snapsEitherSide = !block->m_isPassable && (isEitherSideMode || hasEitherSideState);

		// D block is m_stateDartSlide > 0
		bool canSnap = !player->m_isDart || player->m_stateDartSlide > 0;
		bool canSnapOnTop = canSnap && (!isUpsideDown || snapsEitherSide);
		bool canSnapUnder = canSnap && (isUpsideDown || snapsEitherSide);

		bool snapsOnTop = canSnapOnTop && cameFromAbove;
		bool snapsUnder = !snapsOnTop && canSnapUnder && (cameFromBelow || wasTouchingBlock);

		if (!snapsOnTop && !snapsUnder) {
			if (block->m_isPassable) return true;

			CCPoint offset = playerState.m_pos - player->getPosition();
			CCRect innerRect = player->getObjectRect(0.3f, 0.3f);
			innerRect.origin = innerRect.origin + offset;
			return !innerRect.intersectsRect(blockRect);
		}

		bool isBlockOnHeadSide;
		if (!isUpsideDown) {
			isBlockOnHeadSide = blockBottom >= bottomEdge || blockBottom >= lastBottomEdge;
		} else {
			isBlockOnHeadSide = topEdge >= blockTop || lastTopEdge >= blockTop;
		}

		double snappedY = snapsOnTop ? blockTop + halfHitboxHeight : blockBottom - halfHitboxHeight;

		// which way the block pushes the player out, up or down
		int pushDirection = snapsOnTop ? 1 : -1;

		bool isMovingAwayFromBlock = playerState.m_yVelocity * pushDirection > 0.0;
		bool blockIsTooFast = std::abs(blockYVelocity) > 5.0f;

		if (isMovingAwayFromBlock && !blockIsTooFast) {
			// moving away from a block does nothing, unless the block is moving the same way
			bool blockMovesSameWay = blockMovedY * pushDirection > 0.0f;
			if (!blockMovesSameWay) return true;

			int blockSide = isBlockOnHeadSide ? player->flipMod() : -player->flipMod();

			// a block won't push the player towards itself
			if (pushDirection == blockSide) return true;

			// the block pushes the player at this velocity, unless they're already moving away faster
			double pushYVelocity = playerState.m_groundYVelocity;
			if (isBlockOnHeadSide) pushYVelocity += pushDirection;

			bool isFasterThanPush = playerState.m_yVelocity * pushDirection > pushYVelocity * pushDirection;
			double newYVelocity = isFasterThanPush ? playerState.m_yVelocity : pushYVelocity;

			playerState.m_pos.y = static_cast<float>(snappedY);
			playerState.m_yVelocity = physics::roundVelocity(newYVelocity);
		} else {
			playerState.m_pos.y = static_cast<float>(snappedY);
			if (player->isInNormalMode()) nudgeXToBlock(player, block, playerState);

			// flying modes get the velocity of a ceiling that's moving away from them for a tick
			// so they can keep up with it
			bool matchesBlockVelocity = isBlockOnHeadSide && blockMovesTowardsFeet && player->isFlying();
			playerState.m_yVelocity = matchesBlockVelocity ? physics::roundVelocity(blockYVelocity) : 0.0;

			if (!isBlockOnHeadSide) playerState.m_groundYVelocity = blockYVelocity;
		}

		playerState.m_touchedBlock = block;

		// F block is m_stateFlipGravity > 0
		playerState.m_headHitFlippedGravity = isBlockOnHeadSide && player->m_stateFlipGravity > 0;

		return true;
	}

	// GameObject::getObjectRect, but for a given position
	static CCRect getPlayerRect(PlayerObject* player, const CCPoint& pos) {
		CCSize size = player->getObjectRect().size;
		return CCRect(pos.x - (size.width / 2.0f), pos.y - (size.height / 2.0f), size.width, size.height);
	}

	// GJBaseGameLayer::checkCollisions' solid block loop
	// false when any block in it can't be predicted yet
	static bool collideWithBlocks(PlayerObject* player, PlayerCollisionState& playerState, float physicsDt) {
		CCArray* blocks = player->m_gameLayer->staticObjectsInRect(getPlayerRect(player, playerState.m_pos), true);

		// vanilla checks them in reverse, re-reading the player's hitbox after each one
		for (int i = static_cast<int>(blocks->count()) - 1; i >= 0; i--) {
			auto* block = static_cast<GameObject*>(blocks->objectAtIndex(i));
			if (block->getGroupDisabled()) continue;

			if (block->getType() != GameObjectType::Solid) return false;

			bool isTouchingBlock = getPlayerRect(player, playerState.m_pos).intersectsRect(block->getObjectRect());
			if (!isTouchingBlock) continue;

			if (!collideWithBlock(player, block, playerState, physicsDt)) return false;
		}

		return true;
	}

	// GJBaseGameLayer::checkCollisions
	// the state it would leave the player in
	// given where PlayerObject::update moved it from and to, and the y velocity it left the player with
	// nullopt for a tick it can't predict yet
	static std::optional<PlayerCollisionState> getCollidedState(
		PlayerObject* player, const CCPoint& lastPos, const CCPoint& pos, double yVelocity, float physicsDt) {
		if (player->m_isSideways || player->m_isPlatformer) return std::nullopt;

		// left of x = -30, vanilla either pushes the player back or marks it out of bounds
		if (pos.x < -30.0f) return std::nullopt;

		PlayerCollisionState playerState = {
			.m_lastPos = lastPos,
			.m_pos = pos,
			.m_yVelocity = yVelocity,
			.m_groundYVelocity = player->m_groundYVelocity,
			.m_lastSnappedBlock = player->m_objectSnappedTo,
			.m_lastSnappedOffsetX = player->m_snapDistance,
		};

		bool isOutOfBounds = false;

		// m_unkAngle1 is the player's "height" (separate from hitbox height, but still matches for some gamemodes)
		float halfModeHeight = player->m_unkAngle1 * 0.5f;
		float miniOffset = 0.0f;
		if (player->m_vehicleSize != 1.0f) miniOffset = (1.0f - player->m_vehicleSize) * halfModeHeight;

		GJBaseGameLayer* gameLayer = player->m_gameLayer;
		GJGameState& gameState = gameLayer->m_gameState;

		// "portal bounds" are the floor and ceiling that ship, ball, ufo, wave, spider, and swing (and anything in dual)
		// get instead of the level floor, unless free mode is on
		bool usesPortalBounds = (player->usingWallLimitedMode() || gameState.m_isDualMode) && !gameState.m_isFreeMode;

		// level floor
		float levelFloorSnapY = (halfModeHeight + 90.0f) - miniOffset;
		bool isBelowFloor = playerState.m_pos.y < levelFloorSnapY && !usesPortalBounds;
		if (!isBelowFloor) {
			bool isAboveLevel = playerState.m_pos.y > (miniOffset + gameLayer->m_maxGameplayY);
			if (isAboveLevel) isOutOfBounds = true;
		} else if (player->m_isUpsideDown) {
			// vanilla returns right after an upside down snap, skipping everything below
			if (player->isSafeFlip(0.1f)) {
				playerState.m_pos.y = levelFloorSnapY;
				return playerState;
			}
			isOutOfBounds = true;
		} else if (!player->m_isRising) {
			playerState.m_pos.y = levelFloorSnapY;
			playerState.m_yVelocity = 0.0;
		}

		// portal floor and ceiling
		if (usesPortalBounds && !player->m_wasTeleported) {
			float portalCeilingSnapY = (gameLayer->getMaxPortalY() - halfModeHeight) + miniOffset;
			float portalFloorSnapY = (gameLayer->getMinPortalY() + halfModeHeight) - miniOffset;

			// the out of bounds checks read m_wasOnSlope after checkCollisions sets it to m_isOnSlope
			// but this is before checkCollisions runs, so using m_isOnSlope is the equivalent
			bool wasOnSlope = player->m_isOnSlope;

			bool isShipHolding = player->m_isShip && player->m_jumpBuffered;

			// while the portal floor/ceiling is moving (the gradual animation),
			// vanilla can put the velocity from before the snap back
			// m_maxPortalY is getMaxPortalY() from the end of the last tick
			float portalMovedY = gameLayer->getMaxPortalY() - gameState.m_maxPortalY;
			bool canRestoreVelocity = player->canStickToGround() && portalMovedY != 0.0f;

			float preSnapYVelocity = static_cast<float>(playerState.m_yVelocity);

			if (playerState.m_pos.y > portalCeilingSnapY) {
				bool isFarPastCeiling = playerState.m_pos.y > (portalCeilingSnapY + halfModeHeight);
				bool isBasicModeHeadHit = !player->m_isUpsideDown && player->destroyFromHitHead();
				bool diesFromHeadHit = isBasicModeHeadHit && !player->isSafeHeadTest();

				if (diesFromHeadHit || (wasOnSlope && isFarPastCeiling)) {
					isOutOfBounds = true;
				} else {
					playerState.m_pos.y = portalCeilingSnapY;

					// yes, "hitGround" is called for the ceiling as well 🤦‍♂️
					bool callsHitGround = playerState.m_yVelocity > 0.0;

					// vanilla zeroes the velocity here during pushDown on a head hit
					// or hitGround when moving into the ceiling
					if (isBasicModeHeadHit || callsHitGround) playerState.m_yVelocity = 0.0;

					bool restoresVelocity;
					if (!player->m_isUpsideDown) {
						restoresVelocity = isShipHolding && portalMovedY > 0.0f;
					} else {
						restoresVelocity =
							canRestoreVelocity && static_cast<double>(preSnapYVelocity) > playerState.m_yVelocity;
					}

					if (restoresVelocity) playerState.m_yVelocity = physics::roundVelocity(preSnapYVelocity);
				}
			} else if (playerState.m_pos.y < portalFloorSnapY) {
				bool isFarPastFloor = playerState.m_pos.y < (portalFloorSnapY - halfModeHeight);
				bool isBasicModeHeadHit = player->m_isUpsideDown && player->destroyFromHitHead();
				bool diesFromHeadHit = isBasicModeHeadHit && !player->isSafeHeadTest();

				if (diesFromHeadHit || (wasOnSlope && isFarPastFloor)) {
					isOutOfBounds = true;
				} else {
					bool isCameraZooming = gameState.m_cameraZoom != gameState.m_targetCameraZoom;
					bool snapsHigher = !player->canStickToGround() && isCameraZooming;
					playerState.m_pos.y = portalFloorSnapY;
					if (snapsHigher) playerState.m_pos.y += 1.0f;

					bool callsHitGround = (!player->m_isShip && !player->m_isSwing) || playerState.m_yVelocity < 0.0;
					if (isBasicModeHeadHit || callsHitGround) playerState.m_yVelocity = 0.0;

					bool restoresVelocity;
					if (!player->m_isUpsideDown) {
						restoresVelocity =
							canRestoreVelocity && playerState.m_yVelocity > static_cast<double>(preSnapYVelocity);
					} else {
						restoresVelocity = isShipHolding && portalMovedY < 0.0f;
					}

					if (restoresVelocity) playerState.m_yVelocity = physics::roundVelocity(preSnapYVelocity);
				}
			}
		}

		// out of bounds two ticks in a row kills the player
		if (isOutOfBounds && player->m_isOutOfBounds) return std::nullopt;

		if (!collideWithBlocks(player, playerState, physicsDt)) return std::nullopt;
		return playerState;
	}

	std::optional<CollisionResult> predictCollisions(
		PlayerObject* player, double yDisp, double yVelocity, float elapsedPhysicsDt, float physicsDt) {
		float xOffset = static_cast<float>(physics::getXDisplacement(player, elapsedPhysicsDt));
		float yOffset = static_cast<float>(yDisp);

		CCPoint lastPos = player->getPosition();
		CCPoint pos = lastPos + CCPoint(xOffset, yOffset);

		auto collidedState = getCollidedState(player, lastPos, pos, yVelocity, physicsDt);
		if (!collidedState) return std::nullopt;

		float collidedY = collidedState->m_pos.y;

		// this minimizes floating point errors since yDisp is a double but positions are floats
		double collidedYDisp = collidedY == pos.y ? yDisp : collidedY - lastPos.y;

		return CollisionResult{
			.m_yDisp = collidedYDisp,
			.m_yVelocity = collidedState->m_yVelocity,
			.m_touchedBlock = collidedState->m_touchedBlock,
		};
	}

} // namespace subtickinputs::collisions

class $modify(GJBaseGameLayer) {
	int checkCollisions(PlayerObject* player, float dt, bool ignoreDamage) {
		if (!config::debugModeEnabled || useVanilla())
			return GJBaseGameLayer::checkCollisions(player, dt, ignoreDamage);

		CCPoint lastPos = player->getLastPosition();
		CCPoint pos = player->getPosition();
		auto predictedState = collisions::getCollidedState(player, lastPos, pos, player->m_yVelocity, dt);

		bool wasOnGround = player->m_isOnGround;

		int result = GJBaseGameLayer::checkCollisions(player, dt, ignoreDamage);

		bool isJumping = player->m_yVelocity * player->flipMod() > 0.0;
		if (!wasOnGround && player->m_isOnGround && isJumping) {
			log::debug("on ground while jumping, yVel: {}, y: {}", player->m_yVelocity, player->getPositionY());
		}

		float actualY = player->getPositionY();
		if (predictedState && predictedState->m_pos.y != actualY) {
			int playerNumber = player->isPlayer1() ? 1 : 2;
			log::debug("p{} collision mismatch:", playerNumber);

			log::NestScope nest;
			log::debug("predicted y: {}", predictedState->m_pos.y);
			log::debug("actual y: {}", actualY);
			log::debug("pre-collisions y: {}", pos.y);
			log::debug("last tick y: {}", lastPos.y);
		}

		return result;
	}
};
