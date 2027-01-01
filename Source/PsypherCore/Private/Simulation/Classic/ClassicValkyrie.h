#pragma once

#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <cmath>
#include <vector>

namespace Psypher::Simulation
{
	/**
	 * A valkyrie: she walks and slashes with her spear, guards herself, takes off to glide about, and dives from there. One
	 * leads the others: where there are any she tells each what to do next and for how long, by how far they are from her and
	 * from the one they are after.
	 */
	class FClassicValkyrie : public FClassicFoe
	{
	public:
		FClassicValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant);

	protected:
		/** One of another kind, who stands under nobody's orders. */
		FClassicValkyrie(FClassicWorld& World, const FClassicFlags& Flags, const FClassicFoeKind& Of) : FClassicFoe(World, Flags, Of) {}

		static constexpr int32 Leader = 1;
		enum EPlan : uint8
		{
			StandsBy, GoesNear, GoesAbout, GoesAtHer, GlidesAbout, KeepsGuard, GivesOrders, GoesFar,
			/** As she was told. */
			StandsAsTold, GoesAsTold, GlidesAsTold, GoesAtHerAsTold, DivesAtHer, GuardsAsTold,
		};
		enum EMove : uint8 { ComesDown = 0x10, Stands, Turns, Walks, ChangesStance, Reels, IsBlocked, IsThrown, TakesOff, Commands, Slashes, Dives };
		/** The beats of standing: on the ground, on her guard, and in the air. */
		enum EBeat : uint8 { Idles, RaisesGuard, IsOnGuard, LowersGuard, Glides = 10, Lands, FlapsFirst, Flaps, FlapsLast };
		/** Most of what she shows is there twice, for either stance. */
		enum EShows : int32
		{
			Idling = 0, SlashesFirst = 8, SlashesOver, SlashesBack, SlashesLast, Guarding = 0x15, GuardsAhead, GuardsBack, ShowsBlocked, Gliding = 0x1C,
			FlapsBegin, Flapping, FlapsEnd, TurnsGliding, TurnsFlapping, Sinks, LandsSo, DiveBegins = 0x25, Diving, DiveEnds, ShowsReeling = 0x29,
			ShowsThrown = 0x2B, ShowsCommanding = 0x43, IsFrozen = 0x48,
		};
		/** What she can be told: the plan, for so long; or one after another. */
		enum EOrder : uint8 { AsShePleases, Attack = 1, Glide = 2, Dive = 3, Guard = 7, GoToLeader, GoToHer, GoAhead, GoBehind, StayAbout, StandStill, TheSame };
		struct FOrders { uint8 First = AsShePleases, Then = AsShePleases; };
		/** How far she is with them. */
		enum EHeed : uint8 { HeedsFirst, HeedsSecond, IsTold, HeedsNone };
		/** Beside another, as they face or as she stands to them. */
		static constexpr FZone Near{250.0f, -Boundless, 400.0f, Boundless}, RightAtHer{-80.0f, -Boundless, -20.0f, Boundless},
			About{-300.0f, -Boundless, 300.0f, Boundless}, Far{350.0f, -Boundless, 1200.0f, Boundless}, Beside{0.0f, -Boundless, 100.0f, Boundless},
			InReach{130.0f, -200.0f, 350.0f, 50.0f};
		static constexpr int32 GoesFor = 300;

		EComes ComesBy() const override { return EComes::FromBelow; }
		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override { ChooseFrom(-1); }
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(IsFrozen); }
		int32 RestsFor() override;

		/** The next plan: as she was told, or from a range's (below 0: by how far she is). */
		virtual void ChooseFrom(int32 From);
		/** What she shows, by the numbers of the valkyries' own drawing. */
		virtual int32 Showing() const { return Animation(); }
		/** Struck where she stands she may tumble there and then; and thrown she lets go of what she has. */
		virtual bool MayTumble() const { return true; }
		virtual void DropsWhatSheHas() {}
		bool HeedsOrders();
		uint8 PlanAsTold(uint8 Order);
		void ForgetOrders();
		void IsToldTo(const FOrders& What, int32 For);
		bool JustTold() const { return Heeds == IsTold; }
		bool CanBeTold() const { return Heeds == HeedsNone || !bWontHear; }
		/** She and the others there are, as they came. */
		std::vector<FClassicValkyrie*> Band() const;
		void TellsOthers();

		bool StandBy();
		bool GoNear();
		bool GoAbout();
		bool GoAtHer();
		bool GlideAbout();
		bool KeepGuard();
		bool GiveOrders();
		bool GoFar();
		bool GlideAsTold();
		bool DiveAtHer();

		/** As a part of her plan begins: toward her goal. */
		void TurnsToIt(uint8 InPart)
		{
			if (Part() == InPart && Begins()) { Press(WayTo(Goal[0])); }
		}
		/** On her way to it, no longer than she wants. */
		void GoesThere(uint8 InPart, bool bHeeds);
		/** A place in a zone about the one she is after, on the side she stands on (or the other). */
		FPoint BesideHer(const FZone& Zone, bool bOtherSide = false);
		bool HasHerInReach() const { return Her() != nullptr && InReach.Holds(Place, Side, Her()->Place); }
		/** A part in which she takes a rest, and then the row goes on. */
		bool RestsIn(uint8 InPart);
		float FastAcross() const { return std::fabs(Speed[0]); }
		bool PressesAhead() const { return (Presses() & AnyWay) == WayAhead(); }
		bool PressesBehind() const { return (Presses() & AnyWay) == WayBack(); }
		int32 InStance(int32 Animation) const { return Animation + (bOtherStance ? 1 : 0); }
		void PushBy(const FClassicFoeMotion& Motion, float Share = 1.0f) { Push(Share * Motion.Gain, Motion.Most); }
		void LiftBy(const FClassicFoeMotion& Motion, float Share = 1.0f) { Lift(Share * Motion.Lifts, Share * Motion.MostLift); }
		const FClassicFoeMotion& OwnMotion() const { return bGlides ? ClassicFoeData::ValkyrieGlides : ClassicFoeData::ValkyrieMoves; }

		bool Stand();
		bool StandsGuarding();
		bool HoldsHerselfAloft();
		bool Walk();
		bool ChangeStance();
		bool Reel(bool bBlocked);
		bool FallsToGround();
		bool TakeOff();
		bool Command();
		bool Slash();
		bool DiveDown();
		/** Down at where she will be, or nearly. */
		float AimsDive();

		bool bLeads = false;
		/** Her spear in the other hand; and gliding, not on the ground. */
		bool bOtherStance = false;
		bool bGlides = false;
		/** How steep she dives (radians). */
		float Steep = 0.2617994f;
		/** How many beats of her wings until she dives. */
		int32 Passes = 0;

		/** What she was told, where to and for how much longer (-1: for good). */
		FOrders Orders;
		uint8 Heeds = HeedsNone;
		bool bWontHear = false;
		int32 Left = -1;
		FPoint Told{};
		/** How far she is from the leader and from the one they are after, in steps of 300. */
		int32 FromLeader = 0;
		int32 FromHer = 0;
		/** Until a leader gives orders again. */
		int32 UntilOrders = 0;
	};
}
