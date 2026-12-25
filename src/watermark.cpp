#include "Watermark.hpp"

#include <Geode/modify/EndLevelLayer.hpp>
#include <string>

#include "Prelude.hpp"

using namespace subtickinputs;

// copied from cbf
class $modify(EndLevelLayer) {
	void customSetup() {
		EndLevelLayer::customSetup();

		std::string text;
		if (s_usedSubtickInputs) text = "SIP";
		if (s_usedVelocityUnrounding) text += text.empty() ? "VU" : "+VU";
		if (text.empty()) return;

		auto* watermark = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
		watermark->setAnchorPoint({1.0f, 1.0f});
		watermark->setPosition(CCDirector::get()->getWinSize());
		watermark->setScale(0.2f);
		watermark->setOpacity(30);
		watermark->setID("watermark"_spr);
		this->addChild(watermark);
	}
};
