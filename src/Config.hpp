#pragma once

class PlayLayer;

namespace subtickinputs::config {

	inline double inputHz = 240.0;
	inline bool instantInputsEnabled = false;
	inline bool velocityUnroundingEnabled = false;
	inline bool modEnabled = false;
	inline bool debugModeEnabled = false;

	void applyClickSettings(PlayLayer* playLayer);

} // namespace subtickinputs::config
