#pragma once

#include <Geode/modify/PlayerObject.hpp>

#include "SubtickInputs.hpp"

class $modify(SIPlayerObject, PlayerObject) {
	struct Fields {
		bool m_updateJumpCalled = false;

		double m_yDispAdjustment = 0.0;
		double m_yVelAdjustment = 0.0;
		double m_predictedYVel = 0.0; // what m_yVelocity *should* be when m_yVelAdjustment gets applied

		bool m_didSplit = false;
		bool m_skipNextUpdate = false; // already moved during the other player's update this tick
		float m_remainingRotationDelta = 0.0f;
		CCPoint m_tickStartPosition;

		// while sip processes an input, the subtick velocity goes through the same changes as m_yVelocity
		bool m_trackingYVel = false;
		double m_subtickYVel = 0.0;
		double m_lastSeenYVel = 0.0; // m_yVelocity right after the last change the hooks saw
	};

	static void onModify(auto& self) {
		(void) self.setHookPriority("PlayerObject::update", Priority::Replace);
	}

	void update(float dt);

	void updateJump(float dt);
	void flipGravity(bool flip, bool noEffects);
	void redirectPlayerForce(float rotation, float modifier, float minimum, float maximum);
	void setYVelocity(double velocity, int type);
	void updateRotation(float dt);

	void updateWithAdjustments(float dt);
	void beginTrackingYVel(double subtickYVel);
	double endTrackingYVel();
	void applyUnseenYVelOverwrite();
};
