#pragma once

#include "Simulation/Effects/LightTrail.h"
#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FOswaldKnife;

	/** Oswald's actions as an enemy, above the common ones, by the game's own numbers. */
	namespace OswaldEnemyAction
	{
		/** His two appeals; his dash to seize (for his drain) and his do-nothing; his slide; his jumps (drawn); his
		 * strikes (four); his slash upper and kick; his slash dash; his knife (drawn repeats); his thrust fall; his rush;
		 * his kick upper and kick fall; his draw rise and fire wave; his dash to seize (for his throw); his fire burst; his
		 * rockets; his berserk taken up and let go; his strikes (one, two, three); his jumps (one, two, three with a
		 * warp); his knife (once, twice, three times). */
		constexpr uint16 Appeal = 0xA6, SecondAppeal = 0xA7, AbsorbHold = 0xA8, Nothing = 0xA9, Slide = 0xAA,
			Jumps = 0xAB, Strikes = 0xAC, SlashUpper = 0xAD, SlashDash = 0xAE, Knife = 0xAF, ThrustFall = 0xB0,
			Rush = 0xB1, KickUpper = 0xB2, KickFall = 0xB3, DrawRise = 0xB4, FireWave = 0xB5, ThrowHold = 0xB6,
			FireBurst = 0xB7, Rocket = 0xB8, BerserkOn = 0xB9, BerserkOff = 0xBA, OneStrike = 0xBB, TwoStrikes = 0xBC,
			ThreeStrikes = 0xBD, OneJump = 0xBE, TwoJumps = 0xBF, WarpJumps = 0xC0, OneKnife = 0xC1, TwoKnives = 0xC2,
			ThreeKnives = 0xC3;
		/** His scripted lists' modes: dashes into his warping jumps, strikes and kick fall; guarded strikes; a dash, a
		 * jump and a slide. */
		constexpr uint16 DashesList = 140, GuardedList = 141, SlideList = 142;
	}

	/** The shots he looses as an enemy, by the game's own numbers. */
	namespace OswaldEnemyShot
	{
		/** His fire wave's waves and its last; his drain's fire; his draw rise; his fire burst; his thrust fall's quake;
		 * his knife. */
		constexpr int32 FireWave = 0x1AB, LastFireWave = 0x1AC, DrainFire = 0x1AD, DrawRise = 0x1AE, FireBurst = 0x1AF,
			ThrustQuake = 0x1B0, Knife = 0x1B1;
	}

	/**
	 * Oswald fought as an enemy (type 25): he strikes on the ground and in the air, jumps and warps, slides, slash
	 * dashes, throws his knife and flies to it, thrust falls, rushes, kicks up and down, seizes his target to drain it or
	 * throw it, draws it in, sends fire waves along the ground, and takes up his berserk (faster and farther reaching,
	 * with its own moves: a dash in place of his knife, rockets and a fire burst). He draws phozons in, and calls elf
	 * soldiers to him from the view's edges. While he is on the stage every phozon's pull is weakened.
	 */
	class FOswaldEnemy final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FOswaldEnemy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr std::string_view BodyFile = "character/REHD_Oswald.mbs";
		static constexpr int32 Type = 25;

		void Forget(const FRefinedObject& Gone) override;
		bool StrikeJoltsCamera() const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 FrontMark() const override { return 3; }
		int32 RemapPose(int32 Index) const override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		void ActionChanging(uint16 Next) override;
		void ClassAfterSequence() override;
		void ClassAction(uint16 Action) override;
		/**
		 * His counter, weightless and without gravity: a target ahead beyond his short range and within his boundary
		 * height he seizes to drain; else a kick from where he is, on the ground or aloft.
		 */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;
		bool HoldStep(uint32 Level) override;
		void ScriptedList(int32 Index) override;
		bool CastSpell(uint32 Level, int32 Spell) override;
		bool AbsorbDone(uint32 Age) const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		float FriendsFrom() const override;
		int32 FriendsEvery() const override;
		int32 FriendsMost() const override;
		void BringInFriends(int32 Count) override;
		void ClassSetUp() override;

	private:
		/** What berserk multiplies his speeds and ranges by (1 out of it). */
		float BerserkRate() const;
		/** A parameter's value as a count of frames. */
		int32 Frames(std::size_t Parameter) const;
		/** His choices on the ground and aloft (after the action that ended); -1 none. */
		int32 ChooseGrounded(const FTargetMeasure& Of, uint16 Ended);
		int32 ChooseAloft(const FTargetMeasure& Of, uint16 Ended);
		/** The phozons about him within a zone of his. */
		int32 PhozonsAbout(int32 Zone) const;

		/** His jumps set up: how many, at which he warps, his waits falling between them, his speeds. */
		void SetUpJumps(int32 Count, int32 WarpAt);
		/** His strikes (to a count of four) on the ground or in the air, by where he stands as they begin. */
		void StrikesAction(int32 Count);
		/** His knife (or in berserk his dash), repeated a count of times (below 0: drawn). */
		void KnifeAction(int32 Count);

		bool AbsorbHoldSteps(uint32 Level, std::array<float, 2> To);
		bool SlideSteps(uint32 Level);
		bool JumpSteps(uint32 Level);
		bool WarpSteps(uint32 Level);
		bool GroundStrikes(uint32 Level, int32 Count);
		bool AirStrikes(uint32 Level, int32 Count);
		bool SlashUpperSteps(uint32 Level);
		bool KickJumpSteps(uint32 Level);
		bool SlashDashSteps(uint32 Level);
		bool KnifeSteps(uint32 Level);
		bool BerserkDashSteps(uint32 Level);
		bool ThrustFallSteps(uint32 Level, std::array<float, 2> To);
		bool RushSteps(uint32 Level);
		bool KickUpperSteps(uint32 Level);
		bool KickFallSteps(uint32 Level);
		bool ThrowHoldSteps(uint32 Level, std::array<float, 2> To);
		bool FireBurstSteps(uint32 Level);
		bool RocketSteps(uint32 Level, bool bTimeUp);
		bool BerserkOnSteps(uint32 Level, uint32 Wait);
		bool BerserkOffSteps(uint32 Level, uint32 Wait);
		/** His hold's two forms: his drain and his throw. */
		bool DrainHoldSteps(uint32 Level);
		bool ThrowHoldPlay(uint32 Level);
		/** His spells: the draw rise and the fire wave. */
		bool DrawRiseSpell(uint32 Level);
		bool FireWaveSpell(uint32 Level);

		/** The hold his seizing dash began: his drain (0) or his throw (1). */
		int32 HoldKind = 0;
		bool bBerserk = false;
		/** His knife while it is about (none once gone). */
		FOswaldKnife* ThrownKnife = nullptr;
		/** His jumps made in his jumping, counted from 0 (-1 once landed); how many he makes after the first, and at
		 * which count he warps; his waits falling after each; his speeds jumping. */
		int32 JumpCount = 0;
		int32 ExtraJumps = 0, WarpAt = 0;
		std::array<int32, 3> FallWaits{};
		std::array<float, 2> JumpSpeed{};
		/** Where his warp takes him from. */
		std::array<float, 2> WarpPoint{};
		/** Frames before his power skills, and his fire wave, may be chosen again. */
		int32 PowerWait = 120, FireWaveWait = 120;
		/** His blade's light as he fights as an enemy. */
		FLedTrail BladeTrail{{255, 0, 55, 255}, 0.95f};
		/** His rockets this flight. */
		int32 RocketCount = 0;
		/** His knife's (or dash's) repeats still to come, and the frames his spinning knife waits. */
		int32 KnifeRepeats = 0, KnifeSpin = 0;
	};
}
