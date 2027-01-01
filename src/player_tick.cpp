#include <cmath>

#include "Prelude.hpp"
#include "SIPlayerObject.hpp"

using namespace subtickinputs;

void SIPlayerObject::update(float dt) {
	if (useVanilla()) {
		PlayerObject::update(dt);
	} else {
		updateWithAdjustments(dt);
	}

	m_fields->m_yDispAdjustment = 0.0;
	m_fields->m_touchedBlock = nullptr;
}

// how far the touched block's movement had moved the player by the moment of the input
double SIPlayerObject::getTouchedBlockAdjustment(float dt) {
	GameObject* block = m_fields->m_touchedBlock;
	if (!block) return 0.0;

	CCRect blockRect = block->getObjectRect();
	CCRect lastBlockRect = m_fields->m_touchedBlockRect;
	double pushedYAtInput = m_fields->m_touchedBlockPushedYAtInput;
	double inputRatio = m_fields->m_touchedBlockInputRatio;

	bool isBlockBelow = pushedYAtInput > 0.0;
	double blockEdgeY = isBlockBelow ? blockRect.getMaxY() : blockRect.getMinY(); // the block edge touching the player
	double lastBlockEdgeY = isBlockBelow ? lastBlockRect.getMaxY() : lastBlockRect.getMinY();

	double blockMovedY = (blockEdgeY - lastBlockEdgeY) * inputRatio;

	bool blockMovedIntoPlayer = blockMovedY * pushedYAtInput >= 0.0;
	if (blockMovedIntoPlayer) return blockMovedY;

	// how far the player would've moved by themselves
	// the block pushed them back by as much as they moved into it, so it's the opposite of that
	double playerMovedY = -pushedYAtInput;

	// the gap between the player and block, if the player only moved by themselves
	double distanceToBlock = std::abs(blockMovedY) - std::abs(playerMovedY);
	bool keepsUpWithBlock = distanceToBlock <= 0.0;

	// PlayerObject::postCollision puts the player back on a block that moved away slowly enough
	double maxStickDistance = (block->m_isExtraSticky ? 20.0 : 5.0) * dt * inputRatio;
	bool canStickToBlock = !m_fields->m_touchedBlockIsOnHeadSide && !block->m_isNonStickY;
	bool sticksToBlock = canStickToBlock && distanceToBlock < maxStickDistance;

	if (keepsUpWithBlock || sticksToBlock) return blockMovedY;

	// the block left them behind
	return playerMovedY;
}
