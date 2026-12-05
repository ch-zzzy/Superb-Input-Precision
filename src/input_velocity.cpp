#include <Geode/modify/GJBaseGameLayer.hpp>

#include "Physics.hpp"
#include "SIPlayerObject.hpp"

using namespace subtickinputs;

// most input velocity changes are overwrites, which applyUnseenYVelOverwrite copies into the subtick velocity
// the ones that transform the current velocity are hooked here, so the subtick velocity gets the same transform

void SIPlayerObject::beginTrackingYVel(double subtickYVel) {
	m_fields->m_trackingYVel = true;
	m_fields->m_subtickYVel = subtickYVel;
	m_fields->m_lastSeenYVel = m_yVelocity;
}

double SIPlayerObject::endTrackingYVel() {
	applyUnseenYVelOverwrite();
	m_fields->m_trackingYVel = false;
	return m_fields->m_subtickYVel;
}

// a change to m_yVelocity that no hook saw came from code sip doesn't hook, so it's treated as an overwrite
// called before the subtick velocity is used, so a transform applies to the latest value
void SIPlayerObject::applyUnseenYVelOverwrite() {
	double currentYVel = m_yVelocity;
	double lastSeenYVel = m_fields->m_lastSeenYVel;

	// some vanilla transforms (such as flipGravity's halving) skip setYVelocity's rounding
	// so that value just getting rounded later doesn't count as an overwrite
	if (currentYVel == lastSeenYVel || currentYVel == physics::roundVelocity(lastSeenYVel)) return;

	m_fields->m_subtickYVel = currentYVel;
}

void SIPlayerObject::updateJump(float dt) {
	m_fields->m_updateJumpCalled = true;

	// we love geode bindings
	bool jumpPending = m_jumpBuffered && m_stateRingJump; // a held click that hasn't made a jump yet
	bool jumpTransformsYVel = jumpPending && (m_isSwing || m_isBird);

	// only the swing and ufo click jumps transform the velocity
	// anything else updateJump does is left for applyUnseenYVelOverwrite
	if (!m_fields->m_trackingYVel || !jumpTransformsYVel) {
		PlayerObject::updateJump(dt);
		return;
	}

	applyUnseenYVelOverwrite();
	double preJumpSubtickYVel = m_fields->m_subtickYVel;
	double preJumpYVel = m_yVelocity;

	PlayerObject::updateJump(dt);

	if (m_isSwing) {
		// the swing click calls flipGravity (which halves the velocity), then sets 0.8x the velocity from *before* the flip
		// so this replaces what the flipGravity hook did, using the subtick velocity saved before the call
		m_fields->m_subtickYVel = physics::getSwingJumpYVelocity(preJumpSubtickYVel);
	} else {
		// whatever vanilla did after the jump (like a boost) is carried over as the difference it made
		// rounded only if the jump speed was written, so it matches m_yVelocity before anything came after
		double vanillaJumpYVel = physics::getUfoJumpYVelocity(this, preJumpYVel);
		if (vanillaJumpYVel != preJumpYVel) vanillaJumpYVel = physics::roundVelocity(vanillaJumpYVel);

		double subtickJumpYVel = physics::getUfoJumpYVelocity(this, preJumpSubtickYVel);
		m_fields->m_subtickYVel = subtickJumpYVel + (m_yVelocity - vanillaJumpYVel);
	}

	m_fields->m_lastSeenYVel = m_yVelocity;
}

void SIPlayerObject::flipGravity(bool flip, bool noEffects) {
	if (!m_fields->m_trackingYVel) {
		PlayerObject::flipGravity(flip, noEffects);
		return;
	}

	applyUnseenYVelOverwrite();

	// checked before the call, since flipGravity changes m_isUpsideDown
	bool gravityChanges = m_isUpsideDown != flip; // flip means "be upside down", not "whether to flip"

	// m_maybeReducedEffects (separate from the noEffects param) skips the halving, not just visual effects
	bool halvesYVel = gravityChanges && !m_maybeReducedEffects;

	PlayerObject::flipGravity(flip, noEffects);

	if (halvesYVel) m_fields->m_subtickYVel *= 0.5;
	m_fields->m_lastSeenYVel = m_yVelocity;
}

void SIPlayerObject::redirectPlayerForce(float rotation, float modifier, float minimum, float maximum) {
	if (!m_fields->m_trackingYVel) {
		PlayerObject::redirectPlayerForce(rotation, modifier, minimum, maximum);
		return;
	}

	applyUnseenYVelOverwrite();

	// computed before the call, since vanilla also reads m_platformerXVelocity and then overwrites it
	m_fields->m_subtickYVel =
		physics::getRedirectedYVelocity(this, m_fields->m_subtickYVel, rotation, modifier, minimum, maximum);

	PlayerObject::redirectPlayerForce(rotation, modifier, minimum, maximum);

	m_fields->m_lastSeenYVel = m_yVelocity;
}

class $modify(GJBaseGameLayer) {
	void teleportPlayer(TeleportPortalObject* portal, PlayerObject* player) {
		auto* siPlayer = static_cast<SIPlayerObject*>(player ? player : m_player1); // the same fallback vanilla uses

		// an additive static force adds to the velocity instead of overwriting it, with no function of its own to hook
		bool addsYVel =
			portal->m_staticForceEnabled && portal->m_staticForceAdditive && !portal->m_redirectForceEnabled;

		// a static force that overwrites is left for applyUnseenYVelOverwrite
		if (!siPlayer->m_fields->m_trackingYVel || !addsYVel) {
			GJBaseGameLayer::teleportPlayer(portal, player);
			return;
		}

		siPlayer->applyUnseenYVelOverwrite();

		GJBaseGameLayer::teleportPlayer(portal, player);

		// a gravity change from the teleport happens before the force
		// and goes through the flipGravity hook, which updates m_lastSeenYVel
		// so the difference from the last seen yvel is just the added force
		double addedYVel = siPlayer->m_yVelocity - siPlayer->m_fields->m_lastSeenYVel;
		siPlayer->m_fields->m_subtickYVel += addedYVel;
		siPlayer->m_fields->m_lastSeenYVel = siPlayer->m_yVelocity;
	}
};
