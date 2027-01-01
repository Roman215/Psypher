#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/TaskSequence.h"

#include <memory>

namespace Psypher
{
	namespace Combat
	{
		struct FWeightedChoices;
	}
	class FBattleship;

	/** The battleship's actions above the common ones, by the game's own numbers. */
	namespace BattleshipAction
	{
		/** It flies out of the view and back over it dropping bombs; calls a berserker aboard and raises its shield;
		 * turns its two bolts of lightning round; drops onto the ground and bounds along it, twice over; looses its
		 * missile; sends out its dwarves; closes in. */
		constexpr uint16 BombRun = 100, RaiseShield = 101, Lightning = 102, Press = 103, SlowPress = 104, Missile = 105,
			SendDwarves = 106, CloseIn = 107;
		/** Flown: its thunder sweeping to and fro at her from the view's edge; its shield raised as it rounds the
		 * view. */
		constexpr uint16 ThunderShots = 116, ShieldRound = 117;
	}

	/** Its captain's actions: pointing (100-102), looking out ahead, scattering bombs, coming back up, gone. */
	namespace BattleshipCaptainAction
	{
		constexpr uint16 Order = 100, OrderAhead = 101, OrderTwice = 102, LookOut = 103, ScatterBombs = 104,
			ComeUp = 124, Gone = 125;
	}

	/** Its flamethrower's actions: its flames, knocked down, coming up, gone. */
	namespace BattleshipFlamethrowerAction
	{
		constexpr uint16 Flames = 100, KnockedDown = 123, ComeUp = 124, Gone = 125;
		/** Flown: three flames loosed together every so often as its barrels turn. */
		constexpr uint16 FlameShots = 116;
	}

	/** What the battleship and its crew sound: a balloon of its bursting; its going down; what its captain calls out as he
	 * points, his own line or the lightning's; the berserker called aboard; its cannon brought to bear; its flamethrower
	 * coming up; the calls of its bomb run and of its missile. */
	namespace BattleshipSound
	{
		constexpr int32 BalloonBursts = 1089, GoesDown = 1090, OrdersLightning = 1091, CallsBerserker = 1092,
			CannonTrained = 1093, FlamethrowerComesUp = 1094, Bombs = 1095, Missile = 1096, Orders = 1097;
	}

	/** The shots the battleship and its crew loose, by the game's own numbers. */
	namespace BattleshipShot
	{
		/** The flamethrower's flame; the bomb, and the bomb struck back; the missile, its blast, and the blast of one
		 * struck back; the shield; the lightning; the press's wave; the cannon's blast; the captain's spyglass and
		 * bombs. */
		constexpr int32 Flame = 9, Bomb = 10, StruckBomb = 0xB, Missile = 0xC, MissileBlast = 0xD,
			StruckMissileBlast = 0xE, Shield = 0xF, Lightning = 0x10, PressWave = 0x11, CannonBlast = 0x13,
			Spyglass = 0x14, CaptainBomb = 0x15;
		/** Flown: its thunder, and its flamethrower's flames. */
		constexpr int32 ThunderShot = 0x19, FlameShot = 0x1A;
	}

	/**
	 * The battleship's captain (type 47, variant 1): he stands on its deck and points as the ship is about to act, turns
	 * to whatever comes behind him, looks out or scatters bombs at what comes near, and guards. Struck down to his last
	 * hit point (or the ship turning, or felled) he falls overboard, and comes back up after a while.
	 */
	class FBattleshipCaptain final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBattleshipCaptain(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 ShipVariant = 1;

		/** Aboard a ship. */
		void Board(FBattleship& On) { Ship = &On; }
		bool CastsNoShadow() const override { return true; }
		bool TakesStageTint() const override { return false; }
		bool HasSmallGauge() const override { return BossRank() == EBossRank::None; }
		/** The ship has him point as it is about to act: at once when he idles (false when he does not). */
		bool Point(uint16 As, int32 Line);
		/** He falls overboard, unless he is gone. */
		void FallOverboard();
		/** He may come back up once his wait is out. */
		void LetBack() { bMayComeBack = true; }
		/** Kept out of sight and drawn at a depth about the ship, as it places him. */
		void PlaceAboard(std::array<float, 2> Place, float Turn, int32 Depth);
		void Hide() { ObjectFlags[2] |= 1u << 3; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void EntranceEnded() override;
		void AfterStep() override;
		void AfterHit(FHitRecord& Hit) override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void SyncSprites() override;

	private:
		/** Raised, pointing, then held: his poses, and the frame flags he raises meanwhile. */
		void PointSteps(int32 Raising, int32 Pointing, uint32 Flags);
		void PointTwiceSteps();
		void LookOut();
		void ScatterBombs();
		void StayGone();

		FBattleship* Ship = nullptr;
		/** The order the ship gave him last, to be asked of him (none: -1). */
		int32 Ordered = -1;
		/** What he calls out as he points. */
		int32 OrderLine = BattleshipSound::Orders;
		bool bMayComeBack = false;
		/** Frames before he comes back up. */
		int32 AwayFrames = 0;
		int32 DepthAboard = 0;
	};

	/**
	 * The battleship's flamethrower (type 47, variant 2): once it has come up it turns its three flames round at its
	 * target, unless the ship flies away. Struck down to its last hit point it spins down, its gunner falling out of it,
	 * and comes up again after a while when the ship lets it. On a stage flown through (type 101, variant 1) it looses
	 * three flames together every so often as its barrels turn instead.
	 */
	class FBattleshipFlamethrower final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBattleshipFlamethrower(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant, int32 AsType);

		static constexpr int32 ShipVariant = 2, FlownVariant = 1;

		void Mount(FBattleship& On) { Ship = &On; }
		bool CastsNoShadow() const override { return true; }
		bool HasSmallGauge() const override { return BossRank() == EBossRank::None; }
		/** Knocked down, if it is up. */
		void Drop();
		/** It may come up again, after some frames; or may not. */
		void LetUp(int32 Frames)
		{
			bMayComeUp = true;
			UpFrames = Frames;
		}
		void KeepDown() { bMayComeUp = false; }
		/** Down, or knocked down. */
		bool Down() const
		{
			return Action() == BattleshipFlamethrowerAction::KnockedDown || Action() == BattleshipFlamethrowerAction::Gone;
		}
		void PlaceAboard(std::array<float, 2> Place, float Turn, int32 Depth, float Facing);
		void Hide() { ObjectFlags[2] |= 1u << 3; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		void AfterHit(FHitRecord& Hit) override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void SyncSprites() override;

	private:
		void FlamesSteps();
		void FlameShotsSteps();
		void KnockedDownSteps();
		void ComeUpSteps();
		void StayGone();
		/** Its target lies the way its barrel turns. */
		bool TargetAhead() const;
		/** The ship flies away and she is not near under it. */
		bool ShipFliesAway() const;
		/** Its flames' frames run out. */
		void EndFlames();

		FBattleship* Ship = nullptr;
		std::array<FRefinedShot*, 3> Jets{};
		/** It is up. */
		bool bUp = false;
		/** Its barrel's turn (radians), and the way it turns. */
		float Barrel = 0.0f;
		int32 TurnWay = 0;
		bool bMayComeUp = false;
		int32 UpFrames = 0;
		int32 DepthAboard = 0;
	};

	/**
	 * The battleship (type 47, variant 0): a flying ship of fifteen sprites, its body's tracks placing each, its boxes a
	 * part of the stage (she stands on its decks), with a captain and a flamethrower aboard. It begins by sending out gyro
	 * dwarves and dwarves; each bar of its gauge broken brings on the next of its ways: a berserker called aboard under
	 * its shield while warriors leap in, its cannon trained on her; then all of it at once. Half its hit points lost, one
	 * of its two balloons, the side struck more, bursts.
	 *
	 * On a stage flown through (type 101, variant 0) it keeps to the view's far side loosing missiles while its
	 * flamethrower is up; once that is down it goes its own ways: its missiles, its thunder from the view's edge, and its
	 * shield raised as it rounds the view.
	 */
	class FBattleship final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBattleship(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0, int32 AsType = Type);

		/** The game's file of its body's animations (its crew's with it). */
		static constexpr std::string_view BodyFile = "character/REHD_Battleship.mbs";
		static constexpr int32 Type = 47;
		/** Its type on a stage flown through. */
		static constexpr int32 FlownType = 101;
		/** The variant of the dwarves aboard it. */
		static constexpr int32 DwarfVariant = 2;

		/** One of some choices by a draw over their weights (none: 0). */
		static int32 PickOf(Simulation::FMersenneTwister& Random, const Combat::FWeightedChoices& Out);

		/** It flies away this frame. */
		bool FliesAway() const { return bFlyingAway; }
		/** It is the one of a stage flown through. */
		bool Flown() const { return ObjectType == FlownType; }
		/** It fades off the stage's map this frame, or turns. */
		bool LeavesMap() const
		{
			return Action() == ObjectAction::Turn || (ObjectFlags[2] & (1u << 7)) != 0;
		}
		/** Frames the player has been near under it. */
		uint32 FramesNear() const { return NearFrames; }
		/** Its captain is gone overboard. */
		bool CaptainGone() const;
		/** Its balloon still whole, when the other has burst. */
		std::array<float, 2> DamageCentre() const override;
		/** A fitting's hatch, the one its flamethrower comes up out of, opens; whether it is still. */
		void OpenHatch();
		bool HatchStill() const;
		void Forget(const FRefinedObject& Gone) override;
		/** Its cannon's line to where it aims, and the marker there. */
		PSYPHERCORE_API void DrawBeside(Presentation::FDisplayList& List, uint32 View, uint32 Picture) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		void Request(uint16 Action) override;
		bool ChooseAttacking() override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		bool TurnStep(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		void OnDeath() override;
		void AfterHit(FHitRecord& Hit) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;
		void SyncSprites() override;
		void RunOwnTasks() override;
		void FinalPass() override;
		bool Floats() const override { return true; }
		bool Hovers() const override { return false; }
		/** Between its first bar's breaking and its shield's, a strike does it a fifth of its damage. */
		float ClassDamage(float Value, const FHitRecord& Hit) override;
		void HitFlashColour(FFlashColour& Colour) const override;

	private:
		/** What it goes through: its first frames; its bombs, presses and lightning; a berserker to be called; called;
		 * shielded while the berserker is about; its cannon trained; then all of it at once. */
		enum class EPhase : int32 { Begun, Afield, CallBerserker, Called, Shielded, Unshielded, Ragged };

		/** A hatch, a launcher or a balloon: a sequence of its own over one of its sprites, still at step 0. */
		struct FFitting
		{
			FTaskSequence Sequence;
			int32 Sprite = 0;
			/** How many it has sent out (a balloon: how many times it has burst). */
			uint32 Count = 0;

			uint16 State() const { return Sequence.Steps()[0]; }
			void Set(uint16 State) { Sequence.SetStep(0, State); }
			/** Set to send out, its count begun again. */
			void Send()
			{
				Count = 0;
				Set(2);
			}
		};

		/** A hatch the dwarves leap out of: its pose opening (or one of two, by a draw), the side it sends them out to. */
		struct FDwarfHatch : FFitting
		{
			int32 Pose = -1, OtherPose = -1;
			float Side = 1.0f;
			bool bSent = false;
		};

		/** A sprite shown as its cannon aims, in a layer of its own. */
		struct FAimSprite
		{
			Simulation::FSprite Sprite;
			FRefinedSpriteEvents Events;
			FSpriteVoice Voice;
		};

		/** Its cannon: its sprite's pose follows its aim, or kept as it stood while the ship turns; its line and marker. */
		struct FCannon : FFitting
		{
			std::array<float, 2> Aim{};
			/** Its sprite's time as it last aimed, and the pose it fires from. */
			float Time = 22.0f;
			int32 Pose = 0;
			uint16 KeptState = 0;
			bool bStepsItself = false;
			/** The line to where it aims, a piece of it, and the marker there. */
			FAimSprite Line, Marker;
		};

		// Its frame.
		/** Flown: kept to the view's far side until its flamethrower is down. */
		void FlownFrame();
		/** Its height above the floor kept, its tackle's trail raised and let go, its shield and warriors. */
		void KeepHeight();
		void TrailTackle();
		void BreakShield();
		void CallWarriors();
		/** A sprite of its own set in an animation from a time; only on a change. */
		void SetSprite(int32 Index, int32 Animation, float Time = 0.0f);
		void ChangeSprite(int32 Index, int32 Animation);
		/** Only one of a sprite's tracks shown; all shown or hidden. */
		static void ShowOnly(Simulation::FSprite& Sprite, int32 Track);
		static void ShowAll(Simulation::FSprite& Sprite, bool bShown);
		/** A corner of a sprite's first posed box of a kind. */
		std::optional<std::array<float, 2>> SpriteCorner(int32 Index, uint32 Kind, uint32 Corner) const;
		/** A sprite of its own placed where the stage draws it, mirrored or not. */
		void PlaceSprite(int32 Index, std::array<float, 2> Place, bool bMirrored);
		/** Damage on one side or the other of it: half its hit points lost, the balloon of the side struck more bursts. */
		void TallyDamage(float X, int32 Damage);

		// Its fittings' frames.
		void GyroHatchStep();
		void DwarfHatchStep(FDwarfHatch& Hatch, bool bOpensAlone);
		void BalloonStep(FFitting& Balloon, int32 Offset);
		void CannonStep();
		void CannonHeld();
		void CannonTrained();
		/** Where its cannon aims, its aim brought nearer. */
		void TrainCannon(std::array<float, 2> From, const FRefinedObject& At);
		void FireCannon();
		/** Its line and marker shown more of, or less, as it may fire; a picture of the marker's set. */
		void ShadeCannonLine(bool bMayFire);
		void SetMarker(int32 Animation);
		void PlayAimSprite(FAimSprite& Aim, int32 Animation);
		/** The blasts about a place in the air: a row either side of it. */
		void BurstInAir(std::array<float, 2> Place);

		// Its actions.
		/** Flown on the way it faces, faster each frame up to its fastest. */
		void FlyOn();
		/** Flown on until it has left the view: true once gone from it. */
		bool FlyAway();
		/** Its captain told to point as it begins: true once it goes on. */
		bool CaptainOrders(uint16 As, int32 Line = BattleshipSound::Orders);
		/** A call of the crew's, while the captain is aboard. */
		void SpeakOf(int32 Sound);
		void BombRunSteps();
		void DropBomb();
		void RaiseShieldSteps();
		void RaiseShield();
		void LightningSteps();
		void RaiseSign(int32 Frames);
		void PressSteps();
		void SlowPressSteps();
		/** Landed: the ground shaken, a wave either side. */
		void PressLanding();
		/** The player standing on it as it lands is struck. */
		void StrikeRider();
		void MissileSteps();
		void SendDwarvesSteps();
		void CloseInSteps();
		/** Flown: its choices, and its own ways. */
		bool ChooseFlown();
		void ThunderShotsSteps();
		void ShieldRoundSteps();
		/** Eased toward a place by shares of the view's breadth and the stage's height, 200 below. */
		void FlyToward(float Across, float Down);
		/** Its speed held to a most. */
		void HoldSpeed(float Most);
		void NextStep() { Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1)); }

		FBattleshipCaptain* Captain = nullptr;
		FBattleshipFlamethrower* Flamethrower = nullptr;
		FFitting GyroHatch, RearBalloon, FrontBalloon;
		FDwarfHatch RearHatch, FrontHatch;
		FCannon Cannon;
		bool bFitted = false;

		/** The places its body's tracks give its sprites, and whether each has one; its lightning's. */
		std::array<std::optional<std::array<float, 2>>, 15> Points{};
		std::array<float, 2> LightningPoint{};
		/** Where each of its sprites was drawn last. */
		std::array<std::array<float, 2>, 15> SpritePlaces{};

		std::weak_ptr<FStageEffect> Sign, Trail, CannonLine;
		std::array<FRefinedShot*, 3> Bolts{};
		FRefinedShot* Shield = nullptr;

		EPhase Phase = EPhase::Begun;
		/** Choices made in its phase; frames it has not faced the player, and she has been near under it. */
		int32 Choices = 0;
		uint32 UnfacedFrames = 0, NearFrames = 0;
		/** Frames before its next warriors (none: 0), and the calls made. */
		int32 CallFrames = 0;
		uint32 Calls = 0;
		/** Its bounds or shots so far in its action; it attacks next from where it is, not flying out first. */
		int32 Bounds = 0;
		bool bFromWhereItIs = false;
		/** The damage taken behind and ahead of it. */
		int32 RearDamage = 0, FrontDamage = 0;
		float LastSpeed = 0.0f;
		bool bShieldToBreak = false, bFlyingAway = false, bFelledWhole = false;
		/** Flown: its flamethrower once down, it goes its own ways; its choices made since. */
		bool bOwnWays = false;
		int32 FlownChoices = 0;
	};
}
