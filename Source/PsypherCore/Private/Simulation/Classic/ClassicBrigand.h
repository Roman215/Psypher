#pragma once

#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicFoes.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <span>

namespace Psypher::Simulation
{
	/** What the brigand lets go, by the number of each: a hammer it throws and one that comes back to it, a piece of its armour struck
	 * off, a wave of the ground it stamps on, what it lands on, and a flame. */
	enum class EClassicBrigandThing : uint8 { Hammer, HammerBack, Shield, Wave, Landing, Flame };

	/** One of them beside another, where it is told and as they look, in as many steps as it is told. */
	std::unique_ptr<FClassicFoe> MakeClassicBrigandThing(FClassicWorld& World, const FClassicFlags& Flags, EClassicBrigandThing Which, int32 Delay = 0);

	/**
	 * The brigand, the third chapter's last foe. Four pieces of armour guard it: while it has any a blow only wears on it, and what
	 * breaks through takes one off. It drinks before it breathes fire or leaps about; it catches her and holds her fast; and it
	 * calls valkyries that bring it drink and the pieces it has lost.
	 */
	class FClassicBrigand final : public FClassicFoe
	{
	public:
		static constexpr int32 AllPieces = 4, NoPiece = -1;

		FClassicBrigand(FClassicWorld& World, const FClassicFlags& Flags);

		std::span<FClassicPicture* const> Over() override { return OverIt; }

		/** Of the pieces it has lost and nobody brings yet, one to be brought (none is left: none); no longer brought by anybody; and
		 * its own again. Where each belongs. */
		int32 AsksForPiece();
		void IsNotBrought(int32 Piece) { Brought &= ~BitOf(Piece); }
		void TakesPiece(int32 Piece) { Pieces |= BitOf(Piece); }
		FPoint PlaceOf(int32 Piece) const;
		/** It holds its jug out; it is about something that keeps it where it is; and somebody with drink for it waits. */
		bool HoldsJugOut() const { return bJugOut; }
		bool IsBusy() const { return bBusy; }
		void HasHammerBack() { bHammerOut = false; }
		void IsToldOfDrink() { bToldOfDrink = true; }

	private:
		enum EPlan : uint8
		{
			DoesNothing, HasJugFilled, FightsNear, BreathesThenCatches, Tackles, ThrowsHammers, ThrowsOneHammer, GoesBreathing, LeapsAbout, CallsWithPieces,
			CallsWithDrink,
		};
		enum EMove : uint8
		{
			Idles = 0xC, Turns, Walks, Punches, Hurls, Rams, Stamps, HopsBack, Catches, Breathes, Leaps, OffersJug, LosesPiece, Collapses,
		};
		enum EShows : int16
		{
			Standing, TurningRound, Walking, StopsFirst, StopsSecond, Punching, RunBegins, Running, RunEnds, StampRises, StampFalls, ThrowsBack, CatchesBack,
			ThrowsAhead, ThrowEnds, HopBegins, HopRises, HopLands, JugComesOut, JugGoesBack, DrinkBegins, DrinkEnds, BreathBegins, Breathing, BreathEnds,
			WalksBreathing, StopsBreathing, LeapsAfterDrink, LeapBegins, Leaping, LeapLands, LeapsEnd, CatchBegins, CatchCloses, CatchBehind, CatchMisses,
			SqueezesHer, SqueezesBehind, LetsGo, LetsGoBehind, Reeling, Toppling, LiesDown, GetsUp, SinksDown, IsFrozen,
		};
		/** The blows it has, by their numbers among them. */
		enum EBlow : uint8 { Punch, Tackle, Stamp, OfWave, OfHammerBack, OfHammer, OfFlame, Leap, Catch, Squeeze, LettingGo };
		using enum FZone::EWhere;
		using FByWhere = std::array<int32, HowMany>;

		void BeginStep(bool bHeld) override;
		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		int32 HeardAsStruck(int32 Sound) const override { return bGuards ? ClassicBlowSound::Hard : Sound; }
		void HasMet(FClassicCharacter&) override { Missed = 0; }
		void ShowsFrozen() override { Play(IsFrozen); }
		void ShowUnder(bool bHeld) override;
		void ShowOver(bool bHeld) override;
		void Redden();

		static uint8 BitOf(int32 Piece) { return static_cast<uint8>(Piece < 0 ? 0 : 1 << Piece); }
		/** Its drawing looks right, as it still does while it begins to turn left. */
		bool LooksRight() const;
		/** Less drunk by so much. */
		void Sobers(int32 By) { Drunk = std::max(Drunk - By, 0); }
		/** One of its own let go beside it. */
		FClassicFoe& LetsFly(EClassicBrigandThing Which, const FPoint& At, int32 Delay = 0);

		bool HaveJugFilled();
		bool FightNear();
		bool BreatheThenCatch();
		bool TackleHer();
		bool GoBreathing();
		bool Call(uint8 Which);

		bool Idle();
		bool Walk();
		bool PunchHer();
		bool Throw();
		bool Run();
		bool StampGround();
		bool HopBack();
		bool CatchHer();
		void HoldHer();
		bool Breathe();
		/** How many leaps come before the last, the great one. */
		static constexpr int32 LastLeap = 8;
		bool LeapAbout();
		void BeginLeap();
		/** It drinks first; true once it has. */
		bool Drink(bool bThenLeaps);
		bool OfferJug();
		bool LosePiece();
		bool FallDown();
		void BeginsStruck(int16 Animation);
		void DropPiece();

		/** The pieces it has, and those somebody brings, a bit of each. */
		uint8 Pieces = (1 << AllPieces) - 1;
		uint8 Brought = 0;
		bool bJugOut = false;
		bool bBusy = false;
		bool bDrinkWaits = false;
		bool bToldOfDrink = false;
		/** It has drunk for what it does; it holds her; its hammer is on its way. */
		bool bHasDrunk = false;
		bool bHoldsHer = false;
		bool bHammerOut = false;
		/** How drunk it is: it reddens with it. */
		int32 Drunk = 0;
		int32 Count = 0;
		/** The steps it has held her, and those it will. */
		int32 HeldFor = 0;
		int32 HoldsFor = 0;
		/** How often it has missed, until it meets anyone or is struck. */
		int32 Missed = 0;
		uint8 LastPlan = DoesNothing;
		/** Its steps so far, and that from which each plan may come again. */
		int32 OwnSteps = 0;
		std::array<int32, 10> ReadyAt;
		FZone::EWhere ToPunch = OffHeight, ToStamp = OffHeight, ToBreath = OffHeight, ToCatch = OffHeight;
		/** The curve of its leap, and where on it it was. */
		std::array<FClassicBend, 2> Bends{};
		FPoint LastOnCurve{};

		/** What of it is drawn with her as it holds her, and she in its hand. */
		bool bShowsBehind = false;
		FClassicPicture Second;
		FClassicPicture Hers;
		FClassicPicture* const OverIt[2] = {&Second, &Hers};
	};

	/** The brigand that is about (none: null). */
	FClassicBrigand* FindClassicBrigand(const FClassicWorld& World);
}
