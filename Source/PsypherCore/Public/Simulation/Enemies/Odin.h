#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FRefinedShot;

	/** Odin's actions above the common ones, by the game's own numbers. */
	namespace OdinAction
	{
		/** His quick moves (toward the point, and back from it); his mantle's swing; his jump punch, uppercut,
		 * combination, smash and dash punch; his magic. */
		constexpr uint16 QuickMove = 100, QuickMoveBack = 101, Mantle = 102, JumpPunch = 103, Uppercut = 104, Combo = 105,
			Smash = 106, DashPunch = 107, Magic = 108;
		/** The Balor taken up and put away; its smash, its long and short swings, its throw, its throw kept, its ball
		 * thrown. */
		constexpr uint16 TakeBalor = 109, PutBalorAway = 110, BalorSmash = 111, LongSwing = 112, ShortSwing = 113,
			BalorThrow = 114, BalorKeep = 115, ThrowBall = 116;
		/** His drop from above the view's edge; his double smash; his smash and uppercut; his mantle and jump punch;
		 * a pose held; his cast of a chosen magic; his drawing in of phozons. */
		constexpr uint16 Drop = 117, DoubleSmash = 118, SmashUppercut = 119, MantlePunch = 120, Pose = 121,
			ChosenMagic = 122, Absorb = 123;
	}

	/** The shots Odin looses, by the game's own numbers. */
	namespace OdinShot
	{
		/** His beam (homing, then a bolt); his volley's and his straight shots; his soul bullet; the Balor's ball and
		 * the ball as it is struck back; his landing's shock and its waves; his uppercut's waves; the Balor's wind
		 * as he keeps it thrown; the shards of the Balor as it breaks. */
		constexpr int32 Beam = 0x186, BeamBolt = 0x187, Volley = 0x188, Straight = 0x189, SoulBullet = 0x18A,
			Ball = 0x18B, StruckBall = 0x18C, Shock = 0x18D, ShockWave = 0x18E, UpperWave = 0x18F, Wind = 0x190,
			Shard = 0x191;
	}

	/**
	 * Odin (type 24), a round's boss and the boss rush's middle one. He moves in a flash, swings his mantle, punches
	 * leaping and dashing, smashes the ground, drops from above the view, uses items and casts beams, soul bullets,
	 * volleys and straight shots. Worn down he takes up the Balor for a while: smashing, swinging it (drawing all toward
	 * it), throwing it, keeping it thrown in its wind, throwing its ball. On the higher stages he brings in warriors, or
	 * on the lower ghouls or frogs against Oswald and Velvet. His third part (variant 1) never takes up the Balor nor
	 * guards, and his magic there calls the dead. Knocked down or slain with the Balor in hand, he lets it fall to
	 * pieces and its ball roll.
	 */
	class FOdin final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FOdin(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& InRandom, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Ordyne.mbs";
		static constexpr int32 Type = 24;

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		int32 ChoosePart(int32 StageLevel) const override;
		void ClassSetUp() override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/** His counter: his mantle's sweep; holding Balor, its smash. */
		bool CounterStep(uint32 Level) override;
		void ActionChanging(uint16 Next) override;
		bool CastSpell(uint32 Level, int32 Spell) override;
		void OnStrike() override;
		void OnDropLanding() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;
		std::array<float, 4> Ranges() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		bool CanGuard() const override;
		void DrawPass() override;
		void DownBegun() override;
		void OnDeath() override;
		float FriendsFrom() const override;
		int32 FriendsEvery() const override;
		int32 FriendsMost() const override;
		int32 FriendsLeast() const override { return FriendsMost(); }
		void BringInFriends(int32 Count) override;

	private:
		/** His choices: in his first two parts, in his third, holding the Balor. An action, 8 a walk, 9 a jump, 0 none
		 * (an empty list). */
		int32 ChooseStanding(const FTargetMeasure& Of);
		int32 ChooseThirdPart(const FTargetMeasure& Of);
		int32 ChooseWithBalor(const FTargetMeasure& Of);
		/** He is held by no edge of the view. */
		bool Free() const;
		/** A wait's frames, fewer at his last gauge and halved with his target more than 400 away across. */
		float Shortened(std::size_t Parameter) const;
		/** The Balor dropped as he is knocked down or slain: its ball rolled off, five shards scattered. */
		void DropBalor();
		/** A vertical shake of the camera. */
		void Shake(float Size, float Decay, int32 Frames);
		/** The strike event of his pose, taken (its shake played once). */
		bool TakeStrikeEvent();
		/** The Balor's flags each frame it is swung: weightless, never flinching nor knocked down. */
		void BalorFrame();

		// His actions.
		void MantleAction(bool bThenPunch);
		/** His jump punch at a level: crouched, sent off, aloft for some frames, fallen fast, landed. True once done. */
		bool JumpPunchSteps(uint32 Level, float Rate, uint32 HangFrames);
		/** The shock at a place where he lands, and some waves either way along the ground from it. */
		void LandingWaves(std::array<float, 2> Place, int32 Count);
		/** His uppercut at a level: true once played; its waves along its box as it rises. */
		bool UppercutSteps(uint32 Level, float Rate, int32 WindUpFrames);
		void ComboAction();
		/** His smash at a level (with its recovery, or none): true once played; its shock and a row of waves ahead. */
		bool SmashSteps(uint32 Level, float Rate, int32 WindUpFrames, bool bRecovery);
		/** The shock at a place and a row of some waves along the ground ahead of it. */
		void SmashWaves(std::array<float, 2> Place, int32 Count);
		void DashPunchAction();
		void MagicAction(bool bChosen);
		void DrawInPhozons();
		void TakeBalorAction(bool bTake);
		/** The Balor's smash at a level: true once played; shakes (and waves by the swing it ends) as it lands. */
		bool BalorSmashSteps(uint32 Level);
		/** A swing of the Balor at a level, drawing all toward it, until its target comes near or its frames are out;
		 * then its smash. True once done. */
		bool SwingSteps(uint32 Level, float Pull, int32 Pose, int32 Least, int32 Most, int32 SwingAttack);
		void BalorThrowAction();
		void BalorKeepAction();
		void ThrowBallAction();
		void DropAction();
		void TwoStrikes(bool bUppercut);
		void PoseAction();

		// His magic.
		bool BeamSpell(uint32 Level);
		bool SoulSpell(uint32 Level);
		bool SummonSpell(uint32 Level);
		bool VolleySpell(uint32 Level);
		bool StraightSpell(uint32 Level);
		/** The way an angle in degrees points ahead of him (its cosine across his facing, its sine down). */
		std::array<float, 2> WayAhead(float Degrees) const;
		/** A body brought in by his magic, coming in where it stands, facing as he faces. */
		void SummonBeside(int32 SummonType, int32 SummonVariant, float Across, int32 Mode);

		/** The Balor in hand; the frames before it may be taken up again or must be put away. */
		bool bBalor = false;
		int32 BalorWait = 0;
		/** The frames before his magic, his jump punch, a swing of the Balor, an item and his summons may come again. */
		int32 MagicWait = 0, PunchWait = 0, SwingWait = 0, ItemTimer = 0, SummonWait = 0;
		/** The magic his cast casts (0 beams, 1 soul bullets, 2 summons, 3 a volley, 4 straight shots). */
		int32 MagicKind = 0;
		/** The shakes his throw has played. */
		int32 ThrowShakes = 0;
		/** The Balor's ball while it rolls; its wind while he keeps it thrown. */
		FRefinedShot* BallOut = nullptr;
		FRefinedShot* Wind = nullptr;
	};
}
