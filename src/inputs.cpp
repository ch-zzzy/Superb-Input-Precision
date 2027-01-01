#define GEODE_DEFINE_EVENT_EXPORTS

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include "../include/InputQueue.hpp"
#include "Collisions.hpp"
#include "Config.hpp"
#include "Physics.hpp"
#include "Prelude.hpp"
#include "SIPlayerObject.hpp"
#include "Watermark.hpp"

using namespace subtickinputs;

namespace {
	// what vanilla used for this frame, captured when getModifiedDelta runs
	struct FrameInfo {
		double m_realStart; // m_timestamp, vanilla sets it to the previous frame's clock read
		double m_realEnd;	// clock read at the start of this frame
		double m_delta;		// what getModifiedDelta returned
		float m_timeWarp;
		float m_timeScale;	 // what cocos scaled this frame's dt by, timeWarp * game speed
		int m_tickIndex = 0; // ticks already run this frame (or this re-run), not since the level started
		std::optional<double> m_lastTickEnd = std::nullopt; // where the last tick ended, carried into a timewarp re-run
	};

	// one tick's timing, for placing inputs within it and for the player physics
	struct TickInfo {
		double m_realDt;   // realtime tick length, what input hz is relative to
		float m_physicsDt; // gametime, what PlayerObject::update gets
		double m_start;	   // where the tick starts on the input timestamp clock
		double m_end;	   // where it ends on that clock

		double getDuration() const {
			return m_end - m_start;
		}

		double getRatioFromTimestamp(double timestamp) const {
			return (timestamp - m_start) / getDuration();
		}

		double getTimestampFromRatio(double ratio) const {
			return m_start + (ratio * getDuration());
		}
	};

	// input timestamps are realtime, while m_timestamp is a mix of realtime and gametime,
	// set to the previous frame's clock read then advanced by each tick's gametime
	// which speedhack, timewarp, and the rounding to whole ticks stretch or shrink
	// so the frame's real span is captured before that and split across its ticks instead
	class FrameTiming {
		public:
		static void beginFrame() {
			// vanilla re-runs update for the leftover ticks when timewarp changes mid frame
			// by which point m_timestamp is already this frame's clock read
			// so the outer frame is kept to carry its leftover span
			m_outerFrame = m_inFrameUpdate ? m_frameInfo : std::nullopt;
			m_frameInfo.reset();
			m_inFrameUpdate = true;
		}

		static void endFrame() {
			m_inFrameUpdate = false;
			m_frameInfo.reset();
			m_outerFrame.reset();
		}

		static void setFrameInfo(FrameInfo frameInfo) {
			if (!m_inFrameUpdate) return;

			bool isRerun = m_outerFrame.has_value() && m_outerFrame->m_lastTickEnd.has_value();
			if (isRerun) {
				frameInfo.m_realStart = *m_outerFrame->m_lastTickEnd;
				frameInfo.m_realEnd = m_outerFrame->m_realEnd;
			}

			m_frameInfo = frameInfo;
		}

		static void advanceTick(float tickDt) {
			if (!m_frameInfo.has_value()) return;

			// remembered for a timewarp re-run, see beginFrame
			auto tickInfo = getTickInfoFromFrame(*m_frameInfo, tickDt);
			m_frameInfo->m_lastTickEnd = tickInfo.m_end;

			m_frameInfo->m_tickIndex++;
		}

		static TickInfo getTickInfo(PlayLayer* playLayer, float tickDt) {
			if (!m_frameInfo.has_value()) {
				return {
					.m_realDt = tickDt,
					.m_physicsDt = 60.0f * tickDt,
					.m_start = playLayer->m_timestamp,
					.m_end = playLayer->m_timestamp + tickDt,
				};
			}

			return getTickInfoFromFrame(*m_frameInfo, tickDt);
		}

		private:
		// only set once getModifiedDelta runs inside update, which vanilla skips while paused or not started
		static inline std::optional<FrameInfo> m_frameInfo;
		static inline std::optional<FrameInfo> m_outerFrame; // the frame a timewarp re-run continues from
		static inline bool m_inFrameUpdate = false;

		// tickDt is vanilla's frameDelta / timeWarp / tickCount cast to float
		// which loses precision, still includes game speed, and isn't what the player physics use under timewarp
		// so vanilla's exact calculations are used when the tick count is known
		static TickInfo getTickInfoFromFrame(const FrameInfo& frameInfo, float tickDt) {
			std::optional<int> tickCount = getFrameTickCount(frameInfo, tickDt);

			float timeScale = frameInfo.m_timeScale > 0.0f ? frameInfo.m_timeScale : frameInfo.m_timeWarp;

			double realDt;
			float physicsDt;
			if (tickCount.has_value()) {
				double frameDelta = frameInfo.m_delta;
				realDt = frameDelta / timeScale / *tickCount;
				physicsDt = static_cast<float>(frameDelta * 60.0 / *tickCount);
			} else {
				realDt = tickDt * frameInfo.m_timeWarp / timeScale;
				physicsDt = static_cast<float>(tickDt * frameInfo.m_timeWarp * 60.0);
			}

			double frameSpan = frameInfo.m_realEnd - frameInfo.m_realStart;
			bool canUseFrameSpan = frameSpan > 0.0 && tickCount.has_value();
			double tickDuration = canUseFrameSpan ? frameSpan / *tickCount : realDt;
			double tickStart = frameInfo.m_realStart + (frameInfo.m_tickIndex * tickDuration);

			return {
				.m_realDt = realDt,
				.m_physicsDt = physicsDt,
				.m_start = tickStart,
				.m_end = tickStart + tickDuration,
			};
		}

		// vanilla doesn't store its tick count and tps bypasses change it
		// so it's worked out from the dt processCommands gets, which vanilla computes as delta / timeWarp / ticks
		static std::optional<int> getFrameTickCount(const FrameInfo& frameInfo, float tickDt) {
			double realFrameDelta = frameInfo.m_delta / frameInfo.m_timeWarp;
			int tickCountThisFrame = std::max(1, static_cast<int>(std::round(realFrameDelta / tickDt)));

			bool tickCountMatches = static_cast<float>(realFrameDelta / tickCountThisFrame) == tickDt;

			// can't think of anything that would actually cause this to happen
			if (!tickCountMatches) {
				static bool s_warned = false;
				if (!s_warned) {
					log::warn("tick count not found: delta {}, timeWarp {}, tickDt {}, guessed tickCount {}",
						frameInfo.m_delta, frameInfo.m_timeWarp, tickDt, tickCountThisFrame);
					s_warned = true;
				}
				return std::nullopt;
			}

			return tickCountThisFrame;
		}
	};
} // namespace

static void processInputs(float dt, bool processEntireQueue);

class $modify(GJBaseGameLayer) {
	static void onModify(auto& self) {
		(void) self.setHookPriority("GJBaseGameLayer::processQueuedButtons", Priority::Replace);
	}

	// the main thing
	void processQueuedButtons(float dt, bool clearInputQueue) {
		if (useVanilla() || dt <= 0.0f) {
			GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
			return;
		}

		// the original isn't called after this, since it
		// could take inputs sip deferred to a later tick
		// also clearInputQueue (with COS enabled, as is the case) is true only on the last tick of the frame
		processInputs(dt, clearInputQueue);
	}

	void update(float dt) {
		FrameTiming::beginFrame();
		GJBaseGameLayer::update(dt);
		FrameTiming::endFrame();
	}

	double getModifiedDelta(float dt) {
		double delta = GJBaseGameLayer::getModifiedDelta(dt);

		FrameTiming::setFrameInfo({
			.m_realStart = this->m_timestamp,
			.m_realEnd = utils::getInputTimestamp(),
			.m_delta = delta,
			.m_timeWarp = this->m_gameState.m_timeWarp,
			.m_timeScale = CCDirector::sharedDirector()->getScheduler()->getTimeScale(),
		});

		return delta;
	}

	void processCommands(float dt, bool isHalfTick, bool isLastTick) {
		GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
		FrameTiming::advanceTick(dt);
	}
};

class $modify(PlayLayer) {
	bool init(GJGameLevel* level, bool dontCreateObjects) {
		if (!PlayLayer::init(level, dontCreateObjects)) return false;

		if (config::modEnabled) config::applyClickSettings(this);
		return true;
	}

	void resetLevel() {
		PlayLayer::resetLevel();

		if (config::modEnabled) config::applyClickSettings(this);

		s_usedSubtickInputs = false;
		s_usedVelocityUnrounding = false;

		for (PlayerObject* player : {this->m_player1, this->m_player2}) {
			if (!player) continue;

			auto& playerFields = static_cast<SIPlayerObject*>(player)->m_fields;
			playerFields->m_yVelAdjustment = 0.0;
			playerFields->m_yDispAdjustment = 0.0;
		}
	}
};

static double quantizeRatio(double ratio, double inputSamplesPerTick) {
	if (config::instantInputsEnabled) return ratio;
	if (inputSamplesPerTick <= 1.0) return 0.0;
	return std::floor(ratio * inputSamplesPerTick) / inputSamplesPerTick;
}

namespace {
	// everything processInputs tracks for one player over one tick
	struct PlayerTickState {
		PlayerObject* m_player;
		SIPlayerObject::Fields* m_playerFields;
		float m_physicsDt; // what PlayerObject::update receives
		float m_scaledDt;  // what PlayerObject::update passes to updateJump

		double m_accurateVel = 0.0;	  // y velocity at m_lastRatio, as if inputs happened mid-tick
		double m_accurateYDisp = 0.0; // y displacement up to m_lastRatio, same idea, includes collisions
		double m_lastRatio = 0.0;

		// captured right before each input
		double m_preVel = 0.0;
		double m_preDisp = 0.0; // what a full tick of displacement would have been before the input
		float m_prePos = 0.0f;

		PlayerTickState(PlayerObject* player, const TickInfo& tickInfo)
			: m_player(player),
			  m_playerFields(player ? static_cast<SIPlayerObject*>(player)->m_fields.self() : nullptr),
			  m_physicsDt(tickInfo.m_physicsDt),
			  m_scaledDt(tickInfo.m_physicsDt * 0.9f) {
			if (!m_player) return;

			// apply the velocity correction carried over from last tick before anything reads it
			// unless something else changed the velocity since the prediction was calculated
			double& yVelAdjustment = m_playerFields->m_yVelAdjustment;
			if (yVelAdjustment != 0.0) {
				constexpr double TOLERANCE = 1e-6;
				double predictedYVel = m_playerFields->m_predictedYVel;
				double actualYVel = m_player->m_yVelocity;

				bool matchesPrediction = std::abs(actualYVel - predictedYVel) < TOLERANCE;
				if (matchesPrediction) m_player->m_yVelocity += yVelAdjustment;

				log::debug("{} velocity adjustment:", matchesPrediction ? "applied" : "dropped");

				log::NestScope nest;
				log::debug("m_yVelAdjustment: {}", yVelAdjustment);
				log::debug("predicted velocity: {}", predictedYVel);
				log::debug("actual velocity: {}", actualYVel);

				yVelAdjustment = 0.0;
			}

			m_accurateVel = m_player->m_yVelocity;

			m_playerFields->m_vanillaInputPos = m_player->getPosition();
			m_playerFields->m_subtickInputPos = m_playerFields->m_vanillaInputPos;
		}

		void advanceToInput(double ratio) {
			m_preVel = m_player->m_yVelocity;
			m_preDisp = physics::getYDisplacement(m_player, m_scaledDt, m_physicsDt);
			m_prePos = physics::getMovementAxisPos(m_player);

			double segment = ratio - m_lastRatio;
			float segmentDt = static_cast<float>(m_scaledDt * segment);
			float elapsedPhysicsDt = static_cast<float>(m_physicsDt * ratio);

			m_accurateYDisp += segment * m_preDisp;
			m_accurateVel = physics::advanceYVelocity(m_player, m_accurateVel, segmentDt, true);

			auto collisionResult =
				collisions::predictCollisions(m_player, m_accurateYDisp, m_accurateVel, elapsedPhysicsDt, m_physicsDt);

			if (collisionResult) {
				if (collisionResult->m_touchedBlock) {
					auto* pf = m_playerFields;
					pf->m_touchedBlock = collisionResult->m_touchedBlock;
					pf->m_touchedBlockRect = collisionResult->m_touchedBlock->getObjectRect();
					pf->m_touchedBlockInputRatio = ratio;
					pf->m_touchedBlockPushedYAtInput = collisionResult->m_yDisp - m_accurateYDisp;
					pf->m_touchedBlockIsOnHeadSide = pf->m_touchedBlockPushedYAtInput * m_player->flipMod() < 0.0;
				}

				m_accurateYDisp = collisionResult->m_yDisp;
				m_accurateVel = collisionResult->m_yVelocity;
			}

			float xOffset = static_cast<float>(physics::getXDisplacement(m_player, elapsedPhysicsDt));
			float yOffset = static_cast<float>(m_accurateYDisp);
			CCPoint displacement = m_player->m_isSideways ? CCPoint(yOffset, xOffset) : CCPoint(xOffset, yOffset);

			m_playerFields->m_vanillaInputPos = m_player->getPosition();
			m_playerFields->m_subtickInputPos = m_playerFields->m_vanillaInputPos + displacement;

			m_lastRatio = ratio;

			static_cast<SIPlayerObject*>(m_player)->beginTrackingYVel(m_accurateVel);
		}

		void applyInputResult(double ratio, double rawRatio) {
			// vanilla explicitly does updateJump(0) but only for certain gamemodes
			// the checks avoid double calling for those gamemodes
			if (!m_playerFields->m_updateJumpCalled) m_player->updateJump(0.0f);

			double postVel = m_player->m_yVelocity;
			double postDisp = physics::getYDisplacement(m_player, m_scaledDt, m_physicsDt);

			// a teleport overwrites the position, so the movement from before the input doesn't count
			bool teleported = physics::getMovementAxisPos(m_player) != m_prePos;
			if (teleported) {
				m_accurateYDisp = 0.0;
				m_playerFields->m_touchedBlock = nullptr;
			}

			m_accurateVel = static_cast<SIPlayerObject*>(m_player)->endTrackingYVel();

			int playerNumber = m_player->isPlayer1() ? 1 : 2;
			log::debug("");
			log::debug("p{} input:", playerNumber);

			log::NestScope nest;
			log::debug("ratio: {} (raw: {})", ratio, rawRatio);
			log::debug("velocity: {} -> {}", m_preVel, postVel);
			log::debug("full tick displacement: {} -> {}", m_preDisp, postDisp);
			log::debug("accurateVel: {}", m_accurateVel);
			log::debug("accurateYDisp: {}", m_accurateYDisp);
			log::debug("teleported: {}", teleported);
			log::debug("physicsDt: {}", m_physicsDt);
		}

		void computeAdjustments() {
			double vanillaYDisp = physics::getYDisplacement(m_player, m_scaledDt, m_physicsDt);
			m_accurateYDisp += (1.0 - m_lastRatio) * vanillaYDisp;
			m_playerFields->m_yDispAdjustment = m_accurateYDisp - vanillaYDisp;

			double vanillaYVel = physics::advanceYVelocity(m_player, m_player->m_yVelocity, m_scaledDt, false);
			m_accurateVel = physics::advanceYVelocity(m_player, m_accurateVel, m_scaledDt * (1.0 - m_lastRatio), true);
			m_playerFields->m_yVelAdjustment = physics::roundVelocity(m_accurateVel) - vanillaYVel;
			m_playerFields->m_predictedYVel = vanillaYVel;
		}
	};
} // namespace

static void processInputs(float dt, bool processEntireQueue) {
	auto* playLayer = PlayLayer::get();
	if (!playLayer) return;

	auto& inputQueue = playLayer->m_queuedButtons;

	auto tickInfo = FrameTiming::getTickInfo(playLayer, dt);
	double inputSamplesPerTick = config::inputHz * tickInfo.m_realDt; // realDt since input hz is realtime

	bool isDual = playLayer->m_gameState.m_isDualMode;

	auto* p1 = playLayer->m_player1;
	auto* p2 = playLayer->m_player2;
	if (p1 && !p1->isVanillaPlayer()) {
		p1 = nullptr;
	}
	if (p2 && (!isDual || !p2->isVanillaPlayer())) {
		p2 = nullptr;
	}

	PlayerTickState playerStates[2] = {
		PlayerTickState(p1, tickInfo),
		PlayerTickState(p2, tickInfo),
	};

	size_t processedCount = 0;

	for (const auto& input : inputQueue) {
		double rawRatio = tickInfo.getRatioFromTimestamp(input.m_timestamp);

		// past the end of this tick, so it belongs to a later one
		if (!processEntireQueue && rawRatio >= 1.0) break;

		processedCount++;

		double ratio = quantizeRatio(std::clamp(rawRatio, 0.0, 1.0), inputSamplesPerTick);
		if (ratio > 0.0) s_usedSubtickInputs = true;

		for (auto& state : playerStates) {
			if (state.m_player) {
				state.advanceToInput(ratio);
				state.m_playerFields->m_updateJumpCalled = false;
			}
		}

		playLayer->handleButton(input.m_isPush, static_cast<int>(input.m_button), !input.m_isPlayer2);

		for (auto& state : playerStates) {
			if (state.m_player) state.applyInputResult(ratio, rawRatio);
		}
	}

	for (auto& state : playerStates) {
		if (state.m_player) state.computeAdjustments();
	}

	inputQueue.erase(inputQueue.begin(), inputQueue.begin() + processedCount);
}

namespace subtickinputs::api {

	Result<std::vector<PlayerButtonCommandWithRatio>> getInputQueueWithRatios(float dt) {
		auto* playLayer = PlayLayer::get();
		if (!playLayer) return Err("playlayer is null");

		auto tickInfo = FrameTiming::getTickInfo(playLayer, dt);
		double inputSamplesPerTick = config::inputHz * tickInfo.m_realDt;

		std::vector<PlayerButtonCommandWithRatio> result;

		for (const auto& input : playLayer->m_queuedButtons) {
			double ratio = tickInfo.getRatioFromTimestamp(input.m_timestamp);

			// only inputs inside this tick get quantized
			bool isInThisTick = ratio >= 0.0 && ratio < 1.0;
			if (isInThisTick) ratio = quantizeRatio(ratio, inputSamplesPerTick);

			result.push_back({.input = input, .ratio = ratio});
		}

		return Ok(std::move(result));
	}

	Result<void> setInputQueueWithRatios(std::vector<PlayerButtonCommandWithRatio> inputQueue, float dt) {
		auto* playLayer = PlayLayer::get();
		if (!playLayer) return Err("playlayer is null");

		auto tickInfo = FrameTiming::getTickInfo(playLayer, dt);

		// no way this works 😂
		playLayer->m_queuedButtons.clear();
		for (auto& inputWithRatio : inputQueue) {
			auto& inputWithoutRatio = inputWithRatio.input;
			inputWithoutRatio.m_timestamp = tickInfo.getTimestampFromRatio(inputWithRatio.ratio);
			playLayer->m_queuedButtons.push_back(inputWithoutRatio);
		}

		return Ok();
	}

} // namespace subtickinputs::api
