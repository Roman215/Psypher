#pragma once

#include "Simulation/Classic/ClassicFoe.h"

#include <algorithm>

namespace Psypher::Simulation
{
	/** One that beats its wings to stay as high as it wants to be. */
	class FClassicFlier : public FClassicFoe
	{
	protected:
		using FClassicFoe::FClassicFoe;

		void WantsToBeAt(float Over)
		{
			constexpr float Highest = -400.0f;
			Height = 0.0f < Over ? 0.0f : std::max(Over, Highest);
		}
		void WantsToBeAbout(float Over, int32 AndUpTo) { WantsToBeAt(static_cast<float>(Draw() % AndUpTo) + Over); }
		bool IsTooLow() const { return Height <= Place[1] - Ground; }
		/** At a beat of its wings: up when it is too low, and the way it presses. */
		void Flaps(const FClassicFoeMotion& Motion)
		{
			if (IsTooLow()) { Lift(Motion.Lifts, Motion.MostLift); }
			if (Presses(AnyWay)) { GoBy(Motion); }
		}

		/** How high it wants to be over its ground: 0 or less. */
		float Height = 0.0f;
	};

	/** What one holds up against blows: a drawing of its own, there only while it is held. */
	class FClassicWard final : public FClassicCharacter
	{
	public:
		enum EState : uint8 { IsAway, IsHeld };

		FClassicWard(FClassicWorld& World, const FClassicFlags& Flags, const FClassicArtFiles& Files, int32 Shows = -1);

		void HeldAt(const FPoint& At, float Towards)
		{
			Face(Towards);
			Place = At;
			SetState(IsHeld);
		}

	private:
		void Do() override
		{
			bGuards = Stance.bHeavy = bGroundless = true;
			bHidden = State() != IsHeld;
		}
	};

	/** The elf knight (0), the paladin (1) and the light knight (2). */
	std::unique_ptr<FClassicFoe> MakeClassicElfKnight(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** The elves that fly: the one that shoots, and the one that breathes clouds and mends the others. */
	std::unique_ptr<FClassicFoe> MakeClassicElfHunter(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicElfWitch(FClassicWorld& World, const FClassicFlags& Flags);
	/** A cloud that makes dizzy, as she breathes them. */
	std::unique_ptr<FClassicFoe> MakeClassicCloud(FClassicWorld& World, const FClassicFlags& Flags);
	/** The butterfly that gives phozons to who draws them. */
	std::unique_ptr<FClassicFoe> MakeClassicButterfly(FClassicWorld& World, const FClassicFlags& Flags);
	/** Belial the dragon, the first chapter's last foe. */
	std::unique_ptr<FClassicFoe> MakeClassicBelial(FClassicWorld& World, const FClassicFlags& Flags);
	/** The knight who rides a unicorn, and fights alone. */
	std::unique_ptr<FClassicFoe> MakeClassicUnicornKnight(FClassicWorld& World, const FClassicFlags& Flags);
	/** The sheep that falls off a tree, and the hen. */
	std::unique_ptr<FClassicFoe> MakeClassicSheep(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicHen(FClassicWorld& World, const FClassicFlags& Flags);
	/** A mandragora of one of five sorts, hidden in the ground where it is put. */
	std::unique_ptr<FClassicFoe> MakeClassicMandragora(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** The ooze: a foe's (0), hers (3), or a piece of one (4). */
	std::unique_ptr<FClassicFoe> MakeClassicOoze(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** The goblin (0), the stronger one (1), and the knife each throws (2, 3). */
	std::unique_ptr<FClassicFoe> MakeClassicGoblin(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicFrogger(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicGrizzly(FClassicWorld& World, const FClassicFlags& Flags);
	/** The beehive (1: the one without bees), and a bee. */
	std::unique_ptr<FClassicFoe> MakeClassicBeehive(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicBee(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicManticora(FClassicWorld& World, const FClassicFlags& Flags);
	/** Velvet as a foe, the second chapter's last. */
	std::unique_ptr<FClassicFoe> MakeClassicVelvetFoe(FClassicWorld& World, const FClassicFlags& Flags);

	/** The troll (another variant is the ball it throws), and one of the small ones. */
	std::unique_ptr<FClassicFoe> MakeClassicTroll(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicSmallTroll(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicGriffon(FClassicWorld& World, const FClassicFlags& Flags);
	/** The flinge; another variant than 0 leaves no phozons. */
	std::unique_ptr<FClassicFoe> MakeClassicFlinge(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicBugbear(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicBerserker(FClassicWorld& World, const FClassicFlags& Flags);
	/** The knight with the great axe, who fights alone. */
	std::unique_ptr<FClassicFoe> MakeClassicAxeKnight(FClassicWorld& World, const FClassicFlags& Flags);
	/** The valkyrie, and the one who tells the others what to do (1). */
	std::unique_ptr<FClassicFoe> MakeClassicValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** The brigand, the third chapter's last foe; and the valkyries that serve it: one brings it drink (2) or a piece of its
	 * armour (3), and a jug lies about where she fell (5). */
	std::unique_ptr<FClassicFoe> MakeClassicBrigand(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicBrigandValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** The dwarf that throws bombs. */
	std::unique_ptr<FClassicFoe> MakeClassicDwarf(FClassicWorld& World, const FClassicFlags& Flags);

	/** The gargoyle: it perches in either way (0), upright (1) or crouched (2), or flies already (3); and the fire it spits (4). */
	std::unique_ptr<FClassicFoe> MakeClassicGargoyle(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** The warrior with its axe (0) and without (1), and that axe: thrown (2), or fallen from its hand (3). */
	std::unique_ptr<FClassicFoe> MakeClassicWarrior(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** Creeps: in wait (0), lashing about all the time (1), come out of one that died (2), or raised (3): those come up where they are put. */
	constexpr int32 RaisedCreeps = 3;
	std::unique_ptr<FClassicFoe> MakeClassicCreeps(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** Creeps raised anew by whoever made them: of any sort, either way round. */
	void RaiseClassicCreeps(FClassicFoe& Creeps);

	/** A ghoul, a dog, a bird or a fish: the area's own (0), or one made in the course of play: as it is (1), a shadow at first (2),
	 * and with an aim of its own (3, 4). */
	std::unique_ptr<FClassicFoe> MakeClassicGhoul(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind, int32 Variant);
	/** Whether another lights up the dark where one is: a player who draws phozons, a charm that does, or a penitente. */
	bool IsClassicLightNear(const FClassicActor& It, FClassicActor& Light);

	/** The penitente, whose candlestick lights the dark. */
	std::unique_ptr<FClassicFoe> MakeClassicPenitente(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicWraith(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** Odette, the queen of the netherworld. */
	std::unique_ptr<FClassicFoe> MakeClassicOdette(FClassicWorld& World, const FClassicFlags& Flags);

	/** The skulldies, mages: the sorcerer, the weaker mage, and the stronger Verdo and Skulldy; and an eye they call (another variant than 0
	 * leaves no phozons). */
	std::unique_ptr<FClassicFoe> MakeClassicSkulldy(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind);
	std::unique_ptr<FClassicFoe> MakeClassicWizardEye(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** The darkstalker (0), the geist (1), and what the first spits (3). */
	std::unique_ptr<FClassicFoe> MakeClassicGeist(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** King Odin, the fourth chapter's last foe; and what he sends out or has about him: a ray of the slow ones (2) or the fast (3). */
	std::unique_ptr<FClassicFoe> MakeClassicOrdyne(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicOrdynePart(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** The volcane, a stone that hops at her and bursts as it dies; the burning, a flame sent after her (another variant than 0 leaves
	 * no phozon); and Vulcan, who sends them. */
	std::unique_ptr<FClassicFoe> MakeClassicVolcane(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicBurning(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	std::unique_ptr<FClassicFoe> MakeClassicVulcan(FClassicWorld& World, const FClassicFlags& Flags);
	/** Wagner, the dragon; and what he lets go: a whirlwind (0), his breath (1), and fire from the sky (2). */
	std::unique_ptr<FClassicFoe> MakeClassicWagner(FClassicWorld& World, const FClassicFlags& Flags);
	std::unique_ptr<FClassicFoe> MakeClassicWagnerThing(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** Galon, the beast with three heads. */
	std::unique_ptr<FClassicFoe> MakeClassicGalon(FClassicWorld& World, const FClassicFlags& Flags);
	/** Darkover, the dragon with three heads: all of fire, and one in what they suffer (0), or each of an element and with a life of its own (1). */
	std::unique_ptr<FClassicFoe> MakeClassicDarkover(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);
	/** Onyx, the king of the fire. */
	std::unique_ptr<FClassicFoe> MakeClassicOnyx(FClassicWorld& World, const FClassicFlags& Flags);
	/** Leavanthan, about a tower that is climbed on his coils. */
	std::unique_ptr<FClassicFoe> MakeClassicLeavanthan(FClassicWorld& World, const FClassicFlags& Flags);
	/** The Cauldron, Ragnanival's machine. */
	std::unique_ptr<FClassicFoe> MakeClassicCauldron(FClassicWorld& World, const FClassicFlags& Flags);
	/** The leavanthan's egg, which flies. */
	std::unique_ptr<FClassicFoe> MakeClassicLeavanthanEgg(FClassicWorld& World, const FClassicFlags& Flags);
	/** Mercedes as a foe, the sixth chapter's last. */
	std::unique_ptr<FClassicFoe> MakeClassicMercedesFoe(FClassicWorld& World, const FClassicFlags& Flags);

	/** Oswald as a foe, the shadow knight. */
	std::unique_ptr<FClassicFoe> MakeClassicOswaldFoe(FClassicWorld& World, const FClassicFlags& Flags);

	/** The salamander (0) and the elder (1); and what each lets go: its fire (2, 3), its ball (4, 5) and its pillar of fire (6, 7). */
	std::unique_ptr<FClassicFoe> MakeClassicSalamander(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	/** A place a curve goes through, how it goes there, and the steps from it to the next. */
	struct FClassicBend
	{
		std::array<float, 2> At{}, Goes{};
		int32 Steps = 0;
	};
	/** Where one that goes along a curve is after so many steps: past its end, at the last place. */
	std::array<float, 2> PlaceOnCurve(std::span<const FClassicBend> Bends, int32 Gone);

	/** An angle turned to another, the shorter way round and by so much at most, unless it is so near already. */
	float TurnedTo(float From, float To, float Most, float Near);
}
