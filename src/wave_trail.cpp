#include <Geode/modify/HardStreak.hpp>
#include <initializer_list>

#include "Prelude.hpp"
#include "SIPlayerObject.hpp"

using namespace subtickinputs;

class $modify(HardStreak) {
	// inputs run before the player moves, so vanilla puts their trail corners earlier than where they should be
	// ideally this would be PlayerObject::placeStreakPoint(CCPoint)
	// but it looks like every mac call of it is inlined 🤦‍♂️
	void addPoint(CCPoint point) {
		PlayLayer* playLayer = PlayLayer::get();
		if (!playLayer || useVanilla()) {
			HardStreak::addPoint(point);
			return;
		}

		for (PlayerObject* player : {playLayer->m_player1, playLayer->m_player2}) {
			if (!player || player->m_waveTrail != this) continue;

			auto& playerFields = static_cast<SIPlayerObject*>(player)->m_fields;
			if (point == playerFields->m_vanillaInputPos) point = playerFields->m_subtickInputPos;
		}

		HardStreak::addPoint(point);
	}
};
