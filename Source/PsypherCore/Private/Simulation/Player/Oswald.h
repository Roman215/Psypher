#pragma once

#include "Simulation/Effects/LightTrail.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	class FOswaldKnife;

	/** Oswald's own actions, by the game's numbers (his class's). */
	namespace OswaldAction
	{
		/** The charged slash, the up attack, the side attack (the knife, or the berserk's dash), the dive, the warp; the
		 * berserk's call. */
		constexpr uint16 ChargedSlash = 103, UpAttack = 104, SideAttack = 105, Dive = 106, Warp = 107, Berserk = 121;
	}

	/** Oswald's skills, by the game's numbers: his strikes, his spells, his blessings. */
	namespace OswaldSkill
	{
		constexpr int32 VerticalDive = 0x43, PhantomKiller = 0x44, FatalSlash = 0x45, EvilRush = 0x46, CrazyGrip = 0x47;
		constexpr int32 GroundWave = 0x48, RisingVoid = 0x49, BoundGrief = 0x4A, Eclipse = 0x4B, Shade = 0x4C,
			PulserShade = 0x4D, GouacheBane = 0x4E;
		constexpr int32 SecondBerserk = 0x4F, Mark = 0x50;
		constexpr int32 Dainsleif = 0x51;
	}

	/** Oswald's shots his moves loose: the absorb's (the charged slash's draws), his knife, the berserk's flash. */
	namespace OswaldShot
	{
		constexpr int32 Absorb = 0x194, Knife = 0x1A0, BerserkFlash = 0x1A9;
		/** His spells' shots: the ground wave and its eruption; the rising void's pillars (the berserk's after); the
		 * bound grief's bound; the eclipse's shot and its burst; the shade; the pulser shade; the bane and its flame. */
		constexpr int32 GroundWave = 0x1A7, Eruption = 0x1A8, VoidPillar = 0x195, VoidPillarBack = 0x196,
			BVoidPillar = 0x197, BVoidPillarBack = 0x198, Grief = 0x199, EclipseShot = 0x1A5, EclipseBurst = 0x1A6,
			Shade = 0x19C, PulserShade = 0x19A, Bane = 0x19E, BaneFlame = 0x19F;
		/** His finishing art's: the darkness it plays in; its blows, the last another. */
		constexpr int32 Darkness = 0x1A1, Dainsleif = 0x1A2, DainsleifLast = 0x1A3;
	}

	/**
	 * Oswald: his sword's combos, his charged slash that seizes a body and draws on it, his up attack, his knife thrown
	 * and followed, his dive and his warp; and his berserk, a power his strikes, guards and wounds fill, called when full,
	 * which quickens him and changes his moves until it drains away.
	 */
	class FOswald final : public FRefinedPlayer
	{
	public:
		FOswald(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/** His berserk holds, and its power out of its most. */
		bool Berserk() const { return bBerserk; }
		float BerserkPower() const { return Power; }
		float BerserkMost() const { return PowerMost; }
		/** His skill's second berserk, and its power. */
		bool SecondBerserk() const { return bSecondBerserk; }
		float SecondPower() const { return Power2; }
		/** The power set, held between none and its most. */
		void SetBerserkPower(float Value);
		FPowerUps PowerUps() const override { return {bBerserk, Power, bSecondBerserk, Power2}; }
		void SetPowerUpPower(float Value) override { SetBerserkPower(Value); }
		void SetPowerUps(const FPowerUps& Stood) override;

		void Forget(const FRefinedObject& Gone) override;
		/** His logic pass: the phantom stance let go before the action takes it up again. */
		void LogicPass() override;
		/** Powered up, his sprite is posed anew after his logic. */
		void AfterLogic() override;

	protected:
		bool RunCharacterAction(uint16 Action) override;
		bool RunCharacterSkill(int32 Skill, bool bEntered) override;
		int32 CharacterChargeLevel() const override;
		int32 FirstChargeTime() const override;
		int32 ChargeGlowAnimation(int32 Level) const override { return Level == 0 ? 0x78 : 0x79; }
		int32 FallAnimation() override;
		bool RecognizeOwnCommand(int32 Slot) override;
		int32 MapAnimation(int32 Request) override;
		int32 FrontMark() const override;
		int32 TimePassingPose(uint32 Count) const override { return 0x1CE + 2 * static_cast<int32>(Count % 3 + (Count % 3 != 0 ? 1 : 0)); }
		int32 TimePassedPose(uint32 Count) const override { return TimePassingPose(Count) + 1; }
		/** In either berserk every pose is its berserk twin. */
		int32 RemapPose(int32 Index) const override;
		/** In either berserk his attacks are the berserk's. */
		int32 CharacterAttack(int32 Attack) const override;
		/** His drawn turn let go; after the request, a body he holds thrown off. */
		void Request(uint16 Action) override;
		/** The dash's flags (the berserk's strikes), the action, then the berserk's drain. */
		bool StepAction() override;
		/** Both his berserks are let go. */
		void ComeToRound(int32 Number, bool bAtHome) override;
		/** A strike of his outside the berserk fills its power. */
		void AfterStrike(FHitRecord& Hit) override;
		/** Struck: killed, the berserk is let go; outside it, a guard or a wound fills its power. */
		void AfterHit(FHitRecord& Hit) override;
		/** His shots: the knife and the absorb's (his own body's), the berserk's flash (the common effects'). */
		void DressShot(int32 Kind, FShotLook& Look) override;
		/** His knife, once made, waits for him while he stays in his side attack; his shades lead their trails. */
		void ShotLoosed(FRefinedShot& Shot) override;
		/** The eclipse's shot gone, it bursts where it was. */
		void ShotEnded(FRefinedShot& Shot, bool bLanded) override;
		/** The eclipse's drain fills his berserk's power a measure and, alive, heals him a share of his most. */
		void DrainReturned(int32 Kind, int32 Value) override;
		/** The phantom stance turns away a strike from ahead and remembers its striker. */
		bool AdmitsStrike(FHitRecord& Hit) override;
		bool IsCrouchPoseOwn() const override;

		/** Either berserk holds: his moves and his speeds are the berserk's. */
		bool PoweredUp() const override { return bBerserk || bSecondBerserk; }
		float SlideLaunch() const override;
		float SlideFriction() const override;
		float MoveAcceleration() const override;
		float MoveTopSpeed() const override;
		float JumpCarry() const override;
		float JumpLift() const override;
		float JumpRiseGravity() const override;
		float JumpFallGravity() const override;

	private:
		/** A parameter, or the berserk's own in its place while powered. */
		float Pick(std::size_t Plain, std::size_t Berserk) const;

		/** His blade's light as he fights powered up. */
		FLedTrail BladeTrail{{255, 0, 55, 255}, 0.95f};

		// His berserk (Oswald.cpp).
		/** The berserk set or let go; the second's the same. */
		void SetBerserk(bool bOn);
		void SetSecondBerserk(bool bOn);
		void SetSecondPower(float Value);
		void BecameFrog() override;
		/** Each frame: the power drained while it holds, and, spent, the call asked so that it ends. */
		void DrainBerserk();
		/** A burst about him as his berserk's power comes to its most. */
		void BurstAsPowerFills();
		/** The call at a level of the action: its gathering, then the berserk set (with its power full) or refused, or
		 * let go; true once played. */
		bool CallBerserk(uint32 Level, bool bSecond);
		/** Let go before he holds a find up, and called back after. */
		void BeginHoldingUp() override;
		bool ReadyToHoldUp() override;
		bool DoneHoldingUp() override;
		/** The berserk called at the action's third level; true once played (at once while powered). */
		bool CallBerserkBack();
		bool bBerserkLaidAside = false;
		void BerserkAction();

		// His combos, up attack and dive (OswaldAttacks.cpp).
		void GroundAttack();
		void BerserkGroundAttack();
		void AirAttack();
		void UpAttack();
		void Dive();

		// His other moves (OswaldMoves.cpp).
		/** Down and square charged, let go: a slash, or at its second level a thrust that seizes a body, draws on it
		 * and throws it off. */
		void ChargedSlash();
		/** The berserk's: a slash, or a dash steered by the stick that runs along walls and floors. */
		void BerserkChargedSlash();
		/** That dash's frame: slowed to its held speed, steered, turned along walls and floors, its trail left. */
		void BerserkChargeDash(float StartSpeed, float StartSlowing, float HeldSpeed, float DashTime, bool bLanded);
		/** A direction and square: his knife thrown ahead, and once it strikes he flies to it. */
		void KnifeAttack();
		/** The berserk's: a dash at an angle through the enemies ahead. */
		void BerserkDash();
		/** Cross held after a double jump: he vanishes and reappears a little ahead. */
		void Warp();
		/** The frames the berserk's void pillars stand: the plain void's, or the berserk's own with the port's fix. */
		int32 BerserkPillarFrames() const;
		/** The body he holds thrown off at a speed across and up; none held, nothing. */
		void Release(std::array<float, 2> Launch);

		// His strikes (OswaldSkills.cpp).
		/** A parameter's frames, or the berserk's own while powered. */
		uint32 PickFrames(std::size_t Plain, std::size_t Berserk) const;
		/** A leap from the ground, a dive back, a plunge forward to the floor. */
		void VerticalDive();
		/** A stance that turns away a strike from ahead and strikes from behind its striker; none comes, it gives up. */
		void PhantomKiller();
		/** Behind the phantom's striker (or its shot's owner): placed beyond its body, turned about, the camera brought
		 * to him. */
		void PhantomStrike();
		/** The images of him left where he leaves from, to drift after him to where he strikes. */
		void LeavePhantoms(std::array<float, 2> To);
		/** A slash that leaps up from where he stands. */
		void FatalSlash();
		/** A run that quickens as it goes, then a lunge to finish. */
		void EvilRush();
		/** A lunge that draws the bodies ahead in and seizes one, then slams and throws it. */
		void CrazyGrip();

		// His spells and blessings (OswaldSpells.cpp).
		/** Gathering, the hostile bodies about him drawn in; then the void's pillars, which draw them in further. */
		void RisingVoid();
		/** The blessing's pose, and as it shows the mark (effect 0x3A) for the skill's first value's frames. */
		void MarkBlessing();
		/** His spells' cast, held for some frames: the step it is loosed at (3), else -1 (the action ended as it ends). */
		int32 CastOwnSpell(int32 HoldFrames);
		/** A wave along the floor, which erupts under an enemy. */
		void GroundWave();
		/** A bound ahead that bounds on three times. */
		void BoundGrief();
		/** A shot up at an angle, which bursts where it goes. */
		void Eclipse();
		/** A shade that flies out and back, its trail behind it. */
		void Shade();
		/** Two shades spiralling, one behind and one over the enemy ahead. */
		void PulserShade();
		/** A row of fires along the floor ahead. */
		void GouacheBane();

		// His finishing art (FinishingArts.cpp).
		/** In berserk (called for it, and let go after, unless he is), the view goes dark; gone from it he strikes across it
		 * time after time, and comes down again. */
		void Dainsleif();
		/** The darkness gathered as he is in berserk already. */
		void GatherDarkness(std::array<float, 2> Middle);
		void LooseDarkness(std::array<float, 2> Middle);
		void EndDarkness();
		/** A blow across the view as his pose strikes one, each of its own look. */
		void StrikeAcrossView(std::array<float, 2> Middle);
		FRefinedShot* LooseForArt(int32 Kind, std::array<float, 2> Middle);
		FRefinedShot* Darkness = nullptr;
		bool bArtPowered = false;
		int32 Blows = 0;

		bool bBerserk = false;
		float Power = 0.0f, PowerMost = 100.0f;
		/** It was short of its most when last looked at outside the berserk. */
		bool bPowerToFill = false;
		bool bSecondBerserk = false;
		float Power2 = 0.0f, Power2Most = 100.0f;
		/** The combo's fourth hit was played to the side (its own pose). */
		bool bSideFourth = false;
		/** The air combo has taken the struck body's rise. */
		bool bRideTaken = false;
		/** Which of the absorb shot's five looks the next wears. */
		int32 AbsorbLook = 0;
		/** Where his side attack leads his camera's sample (it eases there). */
		std::array<float, 2> CameraLead{};
		/** His knife while it flies, which he follows. */
		FOswaldKnife* Knife = nullptr;
		/** The berserk's charged dash's way, kept while it moves. */
		std::array<float, 2> DashWay{};
		/** Where the warp began (his box's corner) and how far he has come from it. */
		std::array<float, 2> WarpStart{}, WarpOffset{};
		/** The phantom stance holds this frame; a strike was turned away; the striker it was turned from. */
		bool bPhantomStance = false, bPhantomCaught = false;
		FRefinedObject* PhantomStriker = nullptr;
	};
}
