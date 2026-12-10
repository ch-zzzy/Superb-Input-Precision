#pragma once

#include <Geode/binding/PlayerButtonCommand.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <vector>

namespace subtickinputs {

	struct PendingSplitInput {
		PlayerButtonCommand m_command;
		double m_ratio;
	};

	inline std::vector<PendingSplitInput> s_pendingSplitInputs;

	inline bool isSplittableWave(PlayerObject* player) {
		return player && player->m_isDart && !player->m_isDashing;
	}

} // namespace subtickinputs
