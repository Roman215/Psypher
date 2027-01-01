#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The mages' actions above the common ones, by the game's own numbers. */
	namespace MageAction
	{
		/** It rises to its flying height; it comes down to the ground. */
		constexpr uint16 FlyUp = 100, Land = 101;
		/** Its teleport: sunk out of sight, then risen at its point; the same with its flight changed as it sinks (from
		 * the ground into the air, or from the air down to the ground). */
		constexpr uint16 Teleport = 102, TeleportAcross = 103;
		/** The spell it keeps; then each of its spells by number (105 spell 0 to 115 spell 10). */
		constexpr uint16 CastKept = 104, FirstSpell = 105, LastSpell = 115;
		/** Its spells' actions: the firebolts, the icebolts, the swords loosed up and loosed up ahead (spells 0, 1, 4,
		 * 5). */
		constexpr uint16 Firebolts = 105, Icebolts = 106, Swords = 109, SwordsAhead = 110;
	}

	/** The mages' spells, by the game's own numbers. */
	namespace MageSpell
	{
		constexpr int32 Firebolts = 0, Icebolts = 1, Spark = 2, Tornado = 3, Swords = 4, SwordsAhead = 5;
		constexpr int32 SwordCircle = 6, Wall = 7, FrogCurse = 8, PoisonBlast = 9;
	}

	/** The shots the mages loose, by the game's own numbers. */
	namespace MageShot
	{
		constexpr int32 Firebolt = 0x1D2, Icebolt = 0x1D3;
		/** A sword that flies to its point and hangs there; a blade one looses at a target; the blade a sword drops as
		 * it goes; a blade a guard turns back. */
		constexpr int32 Sword = 0x1D4, Blade = 0x1D5, FallenBlade = 0x1D6, TurnedBlade = 0x1D7;
		/** The frog curse's shot; a burst of the poison blast's row along the ground. */
		constexpr int32 FrogCurse = 0x1DA, PoisonBlast = 0x1DB;
	}

	/**
	 * What the mages share (the mage and the sorsal, and Skulldy): on the ground or in the air, each chooses by a choice
	 * of its own class; they teleport beside their target or away from it (the one across taking them into the air or
	 * down from it), keep their distance, and cast their spells through the enemies' cast sequence, chanting for each
	 * spell's frames: the firebolts, the icebolts, the swords, the frog curse and the poison blast are the family's, the
	 * rest each class's own. Up from a down, or after a flinch or a guard, one of a class that does teleports beside its
	 * target or away.
	 */
	class FMageBase : public FRefinedEnemy
	{
	public:
		/** In the air it floats; on the ground it stands. */
		bool Floats() const override { return bFlying; }

	protected:
		FMageBase(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		bool ChooseHeldBack() override;
		bool MayChooseAfter(uint16 Action) const override;
		/** A mage never guards by its stance. */
		bool CanGuard() const override { return false; }
		void ActionChanging(uint16 Next) override;
		void ClassAction(uint16 Action) override;
		int32 CounterAttack() const override { return 0x58C; }
		bool CastSpell(uint32 Level, int32 Spell) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool DownPhases(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		uint16 HiddenParts() const override { return Hidden; }

		// The family's own parts, which each class gives.
		/** Whether it teleports beside its target after a flinch, its guard or its counter, and away up from a down. */
		virtual bool TeleportsAfterStruck() const { return true; }
		/** Its choice on the ground, by its target's measure and the action it ended: an action, or none (-1). */
		virtual int32 ChooseOnGround(const FTargetMeasure& /*Of*/, uint16 /*Ended*/) { return -1; }
		/** Its choice in the air: an action, a walk (8), or none (-1). */
		virtual int32 ChooseFlying(const FTargetMeasure& /*Of*/) { return -1; }
		/** The frames it chants a spell for. */
		virtual int32 ChantFrames(int32 /*Spell*/) const { return 30; }

		/** A place to teleport to: a draw of a side and of a distance between its middle and long ranges from a place, on
		 * the floor there (none: where it stands), its flying height above it in the air or when asked. */
		std::array<float, 2> TeleportPoint(std::array<float, 2> From, bool bIntoAir);

		// The family's spells.
		/** A spell's bolts: on the frame its hand is posed one ahead, then pairs turned a further angle up and down;
		 * true once its frames are out. */
		bool Bolts(uint32 Level, int32 Kind, int32 Frames, int32 Pairs, int32 Degrees);
		/** A spell's swords: on the frame its hand is posed one along a way, then pairs turned a further angle each way,
		 * each pair later; each flies to a point a distance along its way. True once its frames are out. */
		bool LaunchSwords(uint32 Level, std::array<float, 2> Way);
		/** Its sword circle: on the frame its hand is posed, swords evenly about an ellipse round its hand from a drawn
		 * start, each a delay after the last, flying out to their places on it, then waiting and searching as given.
		 * True once its frames are out. */
		bool SwordCircle(uint32 Level, int32 Frames, int32 Wait, float SearchRange, float Radius, int32 Count,
			int32 Interval);
		/** Its frog curse: on the frame its hand is posed, the curse loosed ahead of it. True once its frames are out. */
		bool FrogCurse(uint32 Level, int32 Frames);
		/** Its poison blast: on the frame its hand is posed, a row of bursts along the ground ahead of it. True once its
		 * frames are out. */
		bool PoisonBlast(uint32 Level, int32 Frames);

		/** It flies (it rose into the air, or teleported into it). */
		bool bFlying = false;
		/** The spell it casts (the one it keeps, for its action 104). */
		int32 Spell = 0;

	private:
		/** Its rise to its flying height, and its landing at a level of its action; true once done. */
		bool FlyUpSteps();
		bool LandSteps(uint32 Level);
		/** Its teleport at a level of its action, its flight changed as it sinks when asked: it sinks out of sight, then
		 * rises at its point. True once risen. */
		bool PlayTeleport(uint32 Level, bool bChangeFlight);
		/** Its spell's cast: its poses by the spell, its parts hidden, its chant's frames. True once played out. */
		bool CastAction();
		/** One sword from its hand along a way after a delay, its point the sword's distance along it. */
		void LaunchSword(std::array<float, 2> Hand, std::array<float, 2> Way, int32 Delay);

		/** The part groups its spell hides. */
		uint16 Hidden = 0;
	};
}
