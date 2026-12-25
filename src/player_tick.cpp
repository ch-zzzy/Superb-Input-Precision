#include "Prelude.hpp"
#include "SIPlayerObject.hpp"

using namespace subtickinputs;

void SIPlayerObject::update(float dt) {
	if (useVanilla()) {
		PlayerObject::update(dt);
	} else {
		updateWithAdjustments(dt);
	}

	m_fields->m_yDispAdjustment = 0.0; // updateWithAdjustments never clears this when dead or locked
}
