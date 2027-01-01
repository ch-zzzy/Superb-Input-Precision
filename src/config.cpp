#include "Config.hpp"

#include <string>

#include "Prelude.hpp"

using namespace subtickinputs;

template <typename T>
static void settingInit(const std::string& settingKey, auto applySetting) {
	applySetting(Mod::get()->getSettingValue<T>(settingKey));
	listenForSettingChanges<T>(settingKey, applySetting);
}

void subtickinputs::config::applyClickSettings(PlayLayer* playLayer) {
	if (!playLayer) return;

	if (!config::modEnabled) {
		auto* gameManager = GameManager::get();
		playLayer->m_clickBetweenSteps = gameManager->getGameVariable("0177");
		playLayer->m_clickOnSteps = gameManager->getGameVariable("0176");
		return;
	}

	playLayer->m_clickBetweenSteps = false;

	/*
		vanilla always expects all inputs to be processed on the first tick (aka step)
		of any given frame when cbs and cos are both disabled
		enabling cos alone causes the first tick to defer inputs to the second tick of the frame if needed
		and so on up until the final tick of the frame, at which point all remaining inputs are processed
		(honestly there is zero reason robtop should have even made cos a setting able to be disabled but 🤷‍♂️)
		took a while to figure out since i mainly tested on 240fps where there is only ever one tick per frame
	*/
	playLayer->m_clickOnSteps = true;
}

$on_mod(Loaded) {
	settingInit<bool>("mod-enabled", [](bool val) {
		config::modEnabled = val;
		config::applyClickSettings(PlayLayer::get());
	});

	settingInit<double>("input-hz", [](double val) { config::inputHz = val; });

	settingInit<bool>("instant-inputs", [](bool val) { config::instantInputsEnabled = val; });

	settingInit<bool>("debug-mode", [](bool val) {
		config::debugModeEnabled = val;
		Mod::get()->setLogLevel(val ? Severity::Debug : Severity::Info);
	});

	// might remove this someday for compatiblity and just check if velocity unrounding mod is enabled
	settingInit<bool>("velocity-unrounding", [](bool val) { config::velocityUnroundingEnabled = val; });
}
