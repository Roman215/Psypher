#include "Simulation/Classic/ClassicBrigand.h"
#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicValkyrie.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * A valkyrie that serves the brigand: she brings it drink for its jug, or a piece of its armour, and is off again. Struck down
	 * before, she lets it fall. The jug she had is one of her kind too.
	 */
	class FClassicBrigandValkyrie final : public FClassicValkyrie
	{
	public:
		FClassicBrigandValkyrie(FClassicWorld& InWorld, const FClassicFlags& InFlags, int32 Variant)
			: FClassicValkyrie(InWorld, InFlags, Variant == Jug ? JugKind : Brigands[1]), Has(static_cast<EHas>(Variant))
		{
			constexpr uint8 LayerBehind = 2, LayerOverGround = 4;
			SetLayer(Has == Drink || Has == Jug ? LayerBehind : LayerOverGround);
			Press(FallsDown | SlowsDown);
			if (Has == Jug) { return; }
			Press(SlowsAloft);
			SetState(ComesDown);
		}

	private:
		enum EHas : uint8 { Drink = 2, Piece, Nothing, Jug };
		enum EErrand : uint8 { BringsIt = 0xE, GoesAway, GivesIt = 0x19 };
		/** What is drawn of her alone, beside what the valkyries show. */
		enum EOwnShows : int32 { PoursFirst = 0x100, PoursOn, Laughs, WipesHerBrow, JugInTheAir, JugBreaks, HandsItOver };
		static constexpr FClassicFoeKind JugKind{ClassicFoeKinds::BrigandValkyrie, {100, 100, 10, 60, 13, 0}, {"VALKYIEANOTHER.MBS", "VALKYIEANOTHERCHEAPEDITION.FTX"}};

		void Reflect() override
		{
			if (Has == Piece || Has == Nothing) { Stance.bStandsThrough = true; }
		}
		bool Carry(uint8 Number) override;
		void ChooseFrom(int32) override;
		int32 Shown(int32 Animation) const override;
		int32 Showing() const override;
		bool MayTumble() const override { return false; }
		void DropsWhatSheHas() override;

		/** The brigand (none is there: null), found once. */
		FClassicBrigand* Whom();
		bool BringDrink();
		bool BringPiece();
		bool GoAway();
		/** Her way to where she is wanted, gliding, in the parts her errands have in common; true: the step ends with it. */
		bool IsOnHerWay(bool bGoesFar);
		/** As a part of her errand begins: toward there. */
		void TurnsFor(uint8 InPart, float X)
		{
			if (Part() == InPart && Begins()) { Press(WayTo(X)); }
		}
		/** She goes the last of it on foot, no farther than she must. */
		void WalksUp(float X);
		/** So near where she is wanted that she comes to rest there, or once she has gone so much farther. */
		bool IsThere(float Farther) const;
		/** How far she goes until she has come to rest. */
		float Brakes() const;
		bool GiveIt();
		bool FallAsJug();

		EHas Has;
		bool bHandedOver = false;
		int32 Bears = FClassicBrigand::NoPiece;
		int32 Pours = 0;
	};

	namespace
	{
		/** The valkyries' animation that each of hers is, from hers on. */
		constexpr std::array<int8, 0x48> OfValkyries{-1, 0, 1, 6, 12, 14, 15, 17, 18, 27, 28, 29, 30, 31, 32, 33, 34, 35, 41, 43, 44, 45, 46, 47, 24, -1, 72, 76, 75, 29,
			30, 31, 32, -1, 0, 1, 6, 12, 14, 15, 17, 18, 27, 28, 29, 30, 31, 32, 33, 34, 35, 41, 43, 44, 45, 46, 47, 72, 75, 76, 60, -1, 0, 1, 12, 14, 15, 43, 44, 45,
			46, 72};
	}

	int32 FClassicBrigandValkyrie::Shown(int32 Animation) const
	{
		struct FSame { int32 Theirs, Hers; };
		// She holds what she has the one way only, and falls the one way.
		static constexpr FSame AsOne[]{{4, 0}, {5, 1}, {7, 6}, {0xD, 0xC}, {0x10, 0xF}, {0x24, 0x23}, {0x2A, 0x29}, {0x31, 0x2D}, {0x35, 0x2C}};
		static constexpr std::array<int32, 7> Own{0x18, 0x19, 0x1E, 0x1D, 0x1F, 0x20, 0x3C};
		struct FHers { std::size_t First, Last; };
		constexpr FHers WithDrink{1, 0x1C}, WithPiece{0x22, 0x3B}, WithNothing{0x3E, 0x47};
		if (PoursFirst <= Animation && Animation <= HandsItOver) { return Own[static_cast<std::size_t>(Animation - PoursFirst)]; }
		if (const auto Same = std::ranges::find(AsOne, Animation, &FSame::Theirs); Same != std::end(AsOne)) { Animation = Same->Hers; }
		if (Has == Jug) { return Animation; }
		const FHers& Of = Has == Drink ? WithDrink : Has == Piece && !bHandedOver ? WithPiece : WithNothing;
		for (std::size_t Each = Of.First; Each <= Of.Last; ++Each)
		{
			if (OfValkyries[Each] == Animation) { return static_cast<int32>(Each); }
		}
		return Animation;
	}

	int32 FClassicBrigandValkyrie::Showing() const
	{
		const std::size_t Is = static_cast<std::size_t>(Animation());
		return Is < OfValkyries.size() ? OfValkyries[Is] : -1;
	}

	FClassicBrigand* FClassicBrigandValkyrie::Whom()
	{
		if (Owner == nullptr) { Owner = FindClassicBrigand(World); }
		return static_cast<FClassicBrigand*>(Owner);
	}

	void FClassicBrigandValkyrie::ChooseFrom(int32)
	{
		if (Has == Piece && bHandedOver) { Has = Nothing; }
		SetState(Has == Jug ? uint8{Stands} : Has == Nothing || bHandedOver ? uint8{GoesAway} : uint8{BringsIt});
	}

	bool FClassicBrigandValkyrie::Carry(uint8 Number)
	{
		enum : int32 { TurnsAway = 0x3E };
		Release(StrikesElse);
		LetGoOf(StrikesElse);
		if (Has == Jug) { return FallAsJug(); }
		switch (Number)
		{
			case Stands: return Stand();
			case Walks: return Walk();
			case IsThrown: return FallsToGround();
			case GoesAway: return GoAway();
			case Turns:
				if (Has != Nothing) { break; }
				if (!BeatBegins()) { return true; }
				Restart(TurnsAway);
				Face(-Side);
				return false;
			default: break;
		}
		if (Has != Nothing)
		{
			switch (Number)
			{
				case BringsIt: return Has == Drink ? BringDrink() : BringPiece();
				case ComesDown:
				case Turns:
				case Reels:
				case TakesOff: return FClassicValkyrie::Carry(Number);
				case GivesIt: return GiveIt();
				default: break;
			}
		}
		if (!BeatBegins()) { return true; }
		Stand();
		return false;
	}

	float FClassicBrigandValkyrie::Brakes() const
	{
		const float Fast = FastAcross();
		return Fast * (Fast / ValkyrieMoves.Slows - 1.0f) * 0.5f * Side;
	}

	bool FClassicBrigandValkyrie::IsThere(float Farther) const
	{
		constexpr float AtJug = 5.0f, AtPiece = 10.0f;
		if (Owner == nullptr) { return false; }
		if (Has == Drink) { return OffTo(Goal[0] - Farther) < AtJug; }
		return OffTo(Goal[0] - Farther) < AtPiece || (Place[0] - Goal[0]) * (Place[0] + Farther - Goal[0]) < 0.0f;
	}

	bool FClassicBrigandValkyrie::IsOnHerWay(bool bGoesFar)
	{
		enum : uint8 { SetsOut = 1, TakesHold, IsAloft, HasFlown, ComesDownNow, Arrives };
		constexpr int32 FlapsWithin = 0x18, FlapsEvery = 5, LooksFrom = 60;
		constexpr float TooFast = 10.0f, TooSlow = 7.0f, StepsAhead = -15.0f;
		if (Part() == TakesHold && Begins())
		{
			if (bGlides) { Enter(IsAloft); }
			Hold(WayAhead());
		}
		if (Part() == IsAloft)
		{
			if (Begins()) { Until = Draw() % FlapsWithin * FlapsEvery; }
			if (Beat() == Glides)
			{
				if (!IsAhead(Goal[0]))
				{
					Enter(SetsOut);
					return true;
				}
				if (TooFast < FastAcross() && Until <= Steps())
				{
					HoldToo(Strikes);
					Until = Draw() % FlapsWithin * FlapsEvery;
					CountAnew();
				}
				if (Passes == 0) { Enter(ComesDownNow); }
				else
				{
					--Passes;
					if (!bGoesFar && Passes < LooksFrom && SideOf(Speed[0] * StepsAhead + Goal[0]) * Side < 0.0f) { Enter(ComesDownNow); }
				}
			}
			if (Part() == IsAloft && Beat() == Flaps && Until <= Steps())
			{
				if (FastAcross() < TooSlow) { LetGoOf(Strikes); }
				if (!IsAhead(Goal[0]))
				{
					Enter(SetsOut);
					return true;
				}
			}
		}
		if (Part() == HasFlown && Begins())
		{
			if (bGlides)
			{
				Enter(SetsOut);
				return true;
			}
			Enter(Arrives);
		}
		else if (Part() == ComesDownNow && Begins() && !bGlides) { Enter(Arrives); }
		return false;
	}

	void FClassicBrigandValkyrie::WalksUp(float X)
	{
		constexpr float TooFar = 1200.0f;
		constexpr int32 WalksFor = 60, Times = 3;
		if (Begins())
		{
			if (!IsThere(0.0f)) { Hold(WayAhead()); }
			Until = Draw() % Times * WalksFor + WalksFor;
		}
		if (Holds() && (IsThere(Brakes()) || SideOf(X) * Side < 0.0f || Until < Steps() || TooFar < OffTo(X))) { Hold(0); }
	}

	bool FClassicBrigandValkyrie::BringDrink()
	{
		enum : uint8 { LooksWhere, FliesThere, Arrives = 6, GoesOn, WalksThere, TurnsToJug, PoursIt, HasDone, ComesAgain, WaitsForJug };
		static constexpr uint8 Moves[]{0, Turns, TakesOff, Stands, Stands, TakesOff, 0, Turns, Walks, Turns, GivesIt, Stands, Stands, Stands};
		constexpr float Behind = -347.0f, FliesFrom = 300.0f;
		constexpr int32 FliesFor = 300, WaitsFor = 0x3C, WaitsAgain = 10, RestsAfter = 5, MostPours = 30, MayGoOn = 10;
		FClassicBrigand* const It = Whom();
		if (It != nullptr) { Goal = {It->Side * Behind + It->Place[0], It->Place[1]}; }
		const float X = Goal[0];
		const bool bJugOut = It != nullptr && It->HoldsJugOut();
		const auto Tells = [It] { if (It != nullptr) { It->IsToldOfDrink(); } };
		if (Part() == LooksWhere)
		{
			const float Off = OffTo(X);
			if (Pick({FliesFrom < Off ? TruncateToInt32(Off / FliesFrom) : 0, 1}) == 0)
			{
				Enter(FliesThere);
				Passes = FliesFor;
			}
			else { Enter(Arrives); }
		}
		TurnsFor(FliesThere, X);
		if (IsOnHerWay(false)) { return false; }
		if (Part() == Arrives) { Enter(!IsThere(Brakes()) ? GoesOn : bJugOut ? PoursIt : WaitsForJug); }
		TurnsFor(GoesOn, X);
		if (Part() == WalksThere) { WalksUp(X); }
		if (It != nullptr) { TurnsFor(TurnsToJug, It->Place[0]); }
		if (Part() == PoursIt)
		{
			if (Begins())
			{
				if (!IsThere(Brakes())) { Enter(ComesAgain); }
				else if (!bJugOut) { Enter(WaitsForJug); }
			}
			if (Part() == PoursIt && Beat() == 0)
			{
				constexpr int32 FirstDrop = 5, Drops = 3;
				if (!bJugOut)
				{
					Press(Strikes);
					// Some may be left for another time.
					if (Pours < MostPours && Pick({Pours, MayGoOn}) != 0) { bHandedOver = false; }
				}
				else
				{
					Tells();
					if (Animation() == Shown(PoursFirst) && FirstDrop <= TrackKey() && TrackKey() < FirstDrop + Drops)
					{
						bHandedOver = true;
						++Pours;
					}
				}
			}
		}
		if (Part() == HasDone)
		{
			if (HasRested()) { return true; }
			if (bHandedOver) { Until = RestsAfter; }
		}
		if (Part() == WaitsForJug)
		{
			if (Begins()) { Until = WaitsFor; }
			if (IsThere(Brakes()))
			{
				if (bJugOut)
				{
					Enter(TurnsToJug);
					return false;
				}
				Tells();
			}
			if (Until <= Steps()) { return true; }
		}
		else if (Part() == ComesAgain)
		{
			if (Begins()) { Until = WaitsAgain; }
			if (Until <= Steps()) { return true; }
		}
		return Row(Moves);
	}

	bool FClassicBrigandValkyrie::BringPiece()
	{
		enum : uint8 { LooksWhere, FliesThere, Arrives = 6, GoesOn, WalksThere, TurnsToPlace, HandsIt, HasDone, ComesAgain };
		static constexpr uint8 Moves[]{0, Turns, TakesOff, Stands, Stands, TakesOff, 0, Turns, Walks, Turns, GivesIt, Stands, Stands};
		constexpr float Before = -30.0f, FliesFrom = 300.0f;
		constexpr int32 FliesFor = 300, WaitsAgain = 10, RestsAfter = 5, LetsGoAt = 5;
		FClassicBrigand* const It = Whom();
		float X = 0.0f;
		if (It != nullptr)
		{
			const FPoint At = Bears == FClassicBrigand::NoPiece ? It->Place : It->PlaceOf(Bears);
			X = At[0];
			Goal = {SideOf(X) * Before + X, At[1]};
		}
		const bool bMayGive = It != nullptr && It->IsBusy();
		if (Part() == LooksWhere)
		{
			if (Begins() && Bears == FClassicBrigand::NoPiece)
			{
				if (It != nullptr) { Bears = It->AsksForPiece(); }
				if (Bears == FClassicBrigand::NoPiece) { Enter(HasDone); }
			}
			if (Part() == LooksWhere)
			{
				const float Off = OffTo(Goal[0]);
				if (Pick({FliesFrom < Off ? TruncateToInt32(Off / FliesFrom) : 0, 1}) == 0)
				{
					Enter(FliesThere);
					Passes = FliesFor;
				}
				else { Enter(GoesOn); }
			}
		}
		if (Part() != HasDone)
		{
			TurnsFor(FliesThere, X);
			if (IsOnHerWay(false)) { return false; }
			if (Part() == Arrives) { Enter(IsThere(Brakes()) && bMayGive ? HandsIt : GoesOn); }
			TurnsFor(GoesOn, X);
			if (Part() == WalksThere) { WalksUp(X); }
			TurnsFor(TurnsToPlace, X);
			if (Part() == HandsIt)
			{
				if (Begins() && !(IsThere(Brakes()) && bMayGive)) { Enter(ComesAgain); }
				if (Animation() == Shown(HandsItOver) && KeyBegins(LetsGoAt))
				{
					bHandedOver = true;
					if (It != nullptr)
					{
						It->IsNotBrought(Bears);
						It->TakesPiece(Bears);
					}
					Bears = FClassicBrigand::NoPiece;
				}
			}
		}
		if (Part() == HasDone)
		{
			if (HasRested()) { return true; }
			if (bHandedOver) { Until = RestsAfter; }
		}
		if (Part() == ComesAgain)
		{
			if (Begins()) { Until = WaitsAgain; }
			if (Until <= Steps()) { return true; }
		}
		return Row(Moves);
	}

	bool FClassicBrigandValkyrie::GoAway()
	{
		enum : uint8 { FliesThere = 1, Arrives = 6 };
		static constexpr uint8 Moves[]{0, Turns, TakesOff, Stands, Stands, TakesOff, 0, Turns, Walks, Turns, Stands};
		static constexpr uint8 OnFoot[]{Walks, Stands};
		constexpr float FarOff = 1000.0f, Nearest = 1000.0f, Farthest = 6000.0f;
		constexpr int32 FliesFor = 300;
		if (IsOutOfSight() && !IsWithin(FarOff, FarOff))
		{
			bGone = true;
			return true;
		}
		if (Has == Nothing)
		{
			if (Part() == 0) { Press(WayAhead()); }
			if (Part() == 1 && HasRested()) { return true; }
			return Row(OnFoot);
		}
		if (Part() == 0)
		{
			Enter(FliesThere);
			const float Off = Between(Nearest, Farthest);
			Goal = {static_cast<float>((Draw() & 1) * 2 - 1) * Off + Place[0], Place[1]};
			Passes = FliesFor;
		}
		TurnsFor(FliesThere, Goal[0]);
		if (IsOnHerWay(true)) { return false; }
		if (Part() == Arrives && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicBrigandValkyrie::GiveIt()
	{
		enum : uint8 { BeginsToPour, IsDone, GoesOnPouring };
		bool bOver = false;
		if (Has == Piece)
		{
			if (Beat() == 0)
			{
				if (BeatBegins()) { Restart(HandsItOver); }
				else { bOver = AnimationOver(); }
			}
			MoveBy(ValkyrieMoves);
			return bOver;
		}
		if (Beat() == BeginsToPour)
		{
			if (BeatBegins()) { Restart(PoursFirst); }
			else if (AnimationOver()) { EnterBeat(IsDone); }
			if (Presses(Strikes)) { EnterBeat(GoesOnPouring); }
		}
		if (Beat() == IsDone)
		{
			if (BeatBegins())
			{
				const std::size_t Does = Pick({1, 2, 4});
				if (Does == 2) { bOver = true; }
				else { Restart(Does == 0 ? WipesHerBrow : Laughs); }
			}
			else { bOver = AnimationOver(); }
		}
		if (Beat() == GoesOnPouring)
		{
			if (BeatBegins()) { Play(PoursOn); }
			else if (AnimationOver()) { bOver = true; }
		}
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	void FClassicBrigandValkyrie::DropsWhatSheHas()
	{
		constexpr float Over = -150.0f, LeastUp = 8.0f, MostUp = 12.0f, LeastAlong = 0.3f, MostAlong = 0.6f;
		if (!IsDead() || (Has != Drink && Has != Piece)) { return; }
		std::unique_ptr<FClassicFoe> Made = Has == Drink ? MakeClassicBrigandValkyrie(World, Flags, Jug) : MakeClassicBrigandThing(World, Flags, EClassicBrigandThing::Shield);
		Made->ChooseFirst();
		FClassicActor& It = World.Add(std::move(Made));
		It.Face(Side);
		It.Place = {Place[0], Place[1] + Over};
		It.Throw(0.0f, -Between(LeastUp, MostUp));
		It.Speed[0] = Between(Speed[0] * LeastAlong, Speed[0] * MostAlong);
		if (Has == Piece && Bears != FClassicBrigand::NoPiece)
		{
			// Somebody else may bring it then.
			if (FClassicBrigand* const Its = FindClassicBrigand(World)) { Its->IsNotBrought(Bears); }
		}
		Has = Nothing;
	}

	bool FClassicBrigandValkyrie::FallAsJug()
	{
		enum : uint8 { FallsYet, Breaks, LiesThere };
		constexpr int32 LiesFor = 0x3B;
		if (Beat() == FallsYet)
		{
			if (BeatBegins()) { Restart(JugInTheAir); }
			if (Landed()) { EnterBeat(Breaks); }
		}
		if (Beat() == Breaks)
		{
			if (BeatBegins()) { Restart(JugBreaks); }
			if (AnimationOver()) { EnterBeat(LiesThere); }
		}
		if (Beat() == LiesThere && LiesFor < BeatSteps()) { bGone = true; }
		MoveBy(JugFalls);
		return false;
	}

	std::unique_ptr<FClassicFoe> MakeClassicBrigandValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicBrigandValkyrie>(World, Flags, Variant);
	}
}
