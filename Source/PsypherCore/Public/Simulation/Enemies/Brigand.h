#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <optional>

namespace Psypher
{
	class FValkyrieCarrier;

	/** The brigand's actions above the common ones, by the game's own numbers. */
	namespace BrigandAction
	{
		/** Its blow; its smash raising a wave along the ground; its cup swung; its hammer thrown; its tackle (drunk, a
		 * dash); its stamp; its jumping attack (drunk, a jumping press). */
		constexpr uint16 Blow = 100, Smash = 101, CupSwing = 102, ThrowHammer = 103, Tackle = 104, Stamp = 105,
			JumpAttack = 106;
		/** Its fire breath; its liqueur thrown; its drink; its catch; sitting down sober again; waiting for its pot,
		 * for its shields. */
		constexpr uint16 FireBreath = 107, ThrowLiqueur = 108, Drink = 109, Catch = 110, SoberUp = 111, AwaitPot = 112,
			AwaitShield = 113;
	}

	/** The shots a brigand looses, by the game's own numbers. */
	namespace BrigandShot
	{
		/** Its smash's waves; its stamp's; its hammer and the hammer turned back; its fire; its liqueur thrown one way
		 * and the other; a shield knocked off it; its drunk stamp's waves; its jumping press's wave and its rows'. */
		constexpr int32 SmashWave = 0x37, StampWave = 0x38, Hammer = 0x39, TurnedHammer = 0x3A, Fire = 0x3B,
			Liqueur = 0x3C, OtherLiqueur = 0x3D, Shield = 0x3E, DrunkStampWave = 0x3F, PressWave = 0x40,
			PressRowWave = 0x41;
	}

	/**
	 * The brigand (type 29), a round's boss: a drinker behind four shields. Sober it blows, smashes, swings its cup,
	 * throws its hammer, tackles, stamps, leaps, breathes fire and throws its liqueur, catching a body and throwing
	 * it; it drinks from its liqueur until drunk, when it stamps, dashes and presses wildly, then sits down sober
	 * again. While it holds a shield a strike hurts it not, only knocks a shield off once enough has struck; its
	 * valkyries bring it a pot of liqueur and its shields back.
	 */
	class FBrigand final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FBrigand(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr std::string_view BodyFile = "character/REHD_Brigand.mbs";
		static constexpr int32 Type = 29;
		/** Its four shields (bits of its flags from 1); bit 0 drunk; bit 5 its shields may be called back. */
		static constexpr int32 ShieldCount = 4;

		/** Its shields it holds. */
		int32 ShieldsHeld() const;
		/** Whether it would take what a carrier of a variant brings: not drunk, not sitting down, and short of it (a
		 * shield, or its liqueur below four fifths of its most). */
		bool Wants(int32 CarrierVariant) const;
		/** Whether it stands ready for a carrier of a variant to hand over: sober, on the ground and still, waiting for
		 * it (the shield's carrier, not while it is frozen solid). */
		bool ReadyFor(int32 CarrierVariant) const;
		/** Where a carrier hands over: a shield at its place on the body, the pot behind it, else its place. */
		std::array<float, 2> HandOverPoint(int32 CarrierVariant, int32 ShieldIndex) const;
		/** The pot handed over: its liqueur raised by a share of its most; the next pot's wait begun. */
		void TakePot();
		/** A shield handed over in its place (none past the fourth, or one it holds). */
		bool TakeShield(int32 Index);
		/** A shield its felled carrier was bringing, falling from where the carrier was. */
		void DropShield(std::array<float, 2> Place);
		/** Held still beside a carrier this frame: not to be seized, weightless, neither staggered nor knocked down. */
		void HoldStillForHandOver();

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 FrontMark() const override { return 11; }
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		float ClassDamage(float Value, const FHitRecord& Hit) override;
		void HitFlashColour(FFlashColour& Colour) const override;
		void AfterHit(FHitRecord& Hit) override;
		bool DownPhases(uint32 Level) override;
		bool HoldStep(uint32 Level) override;
		void DrawPass() override;

	private:
		bool Drunk() const { return (Flags & DrunkBit) != 0; }
		bool HoldsShield(int32 Index) const { return (Flags & (1u << (Index + 1))) != 0; }
		/** Its choice sober and drunk: an action, 8 a walk, -1 none. */
		int32 ChooseSober(const FTargetMeasure& Of);
		int32 ChooseDrunk(const FTargetMeasure& Of);
		/** Whether a carrier of a variant is near it on its side. */
		bool CarrierNear(int32 CarrierVariant) const;
		/** Which carrier is near it: the pot's (112, to wait for it), else a shield's (113), else -1. */
		int32 CarrierAbout() const;
		/** Its carriers called: a pot's when its liqueur runs low, its shields' once it has lost them all. True when
		 * one was sent for. */
		bool CallPot();
		bool CallShields();
		/** A carrier of a variant made beyond the view's reach from it and sent to it (a shield's with its place). */
		FValkyrieCarrier* MakeCarrier(int32 CarrierVariant, int32 ShieldIndex);
		/** A shield knocked off it from its place on the body; with its last gone, its shields may be called back. */
		bool LoseShield(int32 Index);
		/** As its pose first carries its kind-3 box: the box's corner, or none. */
		std::optional<std::array<float, 2>> ShotPoint() const;
		/** Dust kicked up where it stands as it runs. */
		void RaiseRunDust();
		/** Rows of waves of a kind either way along the ground from a place, by its parameters for their spacing, step,
		 * count and delay. */
		void LaunchWaveRows(int32 Kind, std::array<float, 2> From, std::size_t Spacing, std::size_t Step,
			std::size_t Count, std::size_t Delay);

		// Its actions.
		void SmashAction();
		void HammerAction();
		/** Its tackle at its point, its dust kicked up as it goes. True once done. */
		bool TackleSteps(uint32 Level);
		/** Drunk, its dash: past its target by the view's reach and on, a tackle leapt when its target comes ahead
		 * within its short to middle range, landed and waited out. True once done. */
		bool DrunkDash(uint32 Level);
		void StampAction();
		/** Its stamp, a second one back when its target stands close behind it. True once done. */
		bool Stamps(uint32 Level);
		void JumpAction();
		/** Drunk, its jumping press: onto its point, then (while it is drunk, half the time) again onto its target.
		 * True once done. */
		bool JumpingPress(uint32 Level);
		/** Its fire breath, turning after its target or held at it, flames loosed every few frames. True once done. */
		bool FireSteps(uint32 Level);
		void ThrowLiqueurAction();
		/** Its liqueur thrown one way or the other: its three poses (from the first) and the shot of a kind. True once
		 * done. */
		bool ThrowLiqueurSteps(uint32 Level, int32 First, int32 Kind);
		void CatchAction();
		void SoberUpAction();
		void DrinkAction();
		void AwaitPotAction();
		void AwaitShieldAction();
		/** What it does with a body caught: drinks beside it, roars, or throws it (sober and drunk). */
		bool HoldDrink(uint32 Level);
		bool HoldRoar(uint32 Level);
		bool HoldThrow(uint32 Level, bool bAtOnce);
		bool HoldDrunkThrow(uint32 Level);
		/** The throw: the body lifted by a pose (or at once) and held up a while, then thrown as a pose lets it go. */
		bool Throw(uint32 Level, bool bAtOnce, int32 LiftPose, int32 TossPose);

		static constexpr uint32 DrunkBit = 1u << 0, CallsShieldsBit = 1u << 5;
		/** Its flags: drunk, its shields, its shields' call. */
		uint32 Flags = 0;
		/** Its liqueur, and how drunk it is. */
		float Liqueur = 0.0f, Drunkenness = 0.0f;
		/** Sips taken in this drink. */
		int32 Sips = 0;
		/** Frames it stays drunk; before it may drink again; before it calls its carriers; before the next pot and
		 * shields may be called; before it throws its hammer again. */
		int32 DrunkFrames = 0, DrinkWait = 0, CallWait = 0, PotWait = 0, ShieldWait = 0, HammerWait = 0;
		/** What strikes have struck toward knocking off a shield. */
		int32 ShieldDamage = 0;
		/** Frames its drunk dash has run with its target behind it. */
		int32 DashPastFrames = 0;
	};
}
