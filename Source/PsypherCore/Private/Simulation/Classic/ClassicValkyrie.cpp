#include "Simulation/Classic/ClassicValkyrie.h"

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	FClassicValkyrie::FClassicValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
		: FClassicFoe(World, Flags, Valkyries[Variant == Leader ? 1 : 0]), bLeads(Variant == Leader)
	{
		constexpr uint8 LayerOverGround = 4;
		SetLayer(LayerOverGround);
		Press(FallsDown | SlowsDown | SlowsAloft);
		bOtherStance = (Draw() & 1) != 0;
		SetState(ComesDown);
	}

	void FClassicValkyrie::Reflect()
	{
		if (0 < Left) { --Left; }
		if (0 < UntilOrders) { --UntilOrders; }
	}

	void FClassicValkyrie::Struck(FClassicCharacter* By)
	{
		if (bGuards && By != nullptr && SideOf(By->Place[0]) * Side < 0.0f) { bGuards = false; }
		Hurt(By, bGuards ? IsBlocked : Reels, IsThrown);
	}

	int32 FClassicValkyrie::RestsFor()
	{
		constexpr float Close = 300.0f, NotFar = 600.0f, Shorter = 0.3f;
		const bool bClose = IsWithin(Close, Close);
		const int32 Drawn = Draw();
		int32 Long = bClose ? Drawn % 6 * 5 + 10 : Drawn % 10 * 10 + 30;
		if (bLeads) { Long /= IsWithin(NotFar, NotFar) ? 4 : 2; }
		const bool bAsTold = StandsAsTold <= State() && State() <= GuardsAsTold;
		return TruncateToInt32((bAsTold ? Shorter : 1.0f) * static_cast<float>(Long));
	}

	void FClassicValkyrie::ForgetOrders()
	{
		Orders = {};
		Heeds = HeedsNone;
		Left = -1;
		bWontHear = false;
	}

	void FClassicValkyrie::IsToldTo(const FOrders& What, int32 For)
	{
		Orders = What;
		Heeds = IsTold;
		Left = For;
		bWontHear = false;
	}

	bool FClassicValkyrie::HeedsOrders()
	{
		if (Heeds == IsTold)
		{
			Heeds = HeedsFirst;
			return true;
		}
		if (Heeds == HeedsNone) { return false; }
		if (Left == 0)
		{
			ForgetOrders();
			return false;
		}
		if (Heeds == HeedsFirst)
		{
			if (Orders.First != StayAbout && Orders.First != StandStill) { Heeds = HeedsSecond; }
			return true;
		}
		if (StayAbout <= Orders.Then && Orders.Then <= TheSame) { return true; }
		Heeds = HeedsNone;
		return false;
	}

	uint8 FClassicValkyrie::PlanAsTold(uint8 Order)
	{
		constexpr float StepsOff = 300.0f;
		const auto FarOff = [this] { return TruncateToInt32(OffTo(Told[0]) / StepsOff * 3.0f + 0.0f); };
		switch (Order)
		{
			case Attack: return GoesAtHerAsTold;
			case Glide: return GlidesAbout;
			case Dive: return DivesAtHer;
			case Guard: return GuardsAsTold;
			case GoToLeader:
			case GoToHer:
			case GoAhead:
			case GoBehind:
			{
				const int32 OnFoot = 6, Off = FarOff() + (Order == GoBehind ? 5 : 0);
				return Draw() % (Off + OnFoot) < OnFoot ? GoesAsTold : GlidesAsTold;
			}
			case StayAbout:
			{
				const int32 Drawn = Draw() % (FarOff() + 6);
				return Drawn < 3 ? StandsAsTold : Drawn < 5 ? GuardsAsTold : Drawn < 6 ? GoesAsTold : GlidesAsTold;
			}
			case StandStill: return StandsAsTold;
			default: return StandsBy;
		}
	}

	void FClassicValkyrie::ChooseFrom(int32 From)
	{
		enum : uint8 { AfterReeling = 3, LeadsNear = 5, LeadsFar = 6 };
		const bool bHeeds = HeedsOrders();
		Told[0] = World.Around(Told[0]);
		if (bHeeds)
		{
			const uint8 Order = Heeds == HeedsSecond && Orders.Then != TheSame ? Orders.Then : Orders.First;
			if (Order != AsShePleases) { return SetState(PlanAsTold(Order)); }
		}
		if (const std::size_t There = bLeads ? Band().size() : 0; 1 < There)
		{
			constexpr float AtHand = 400.0f;
			if (OffTo(HerX()) < AtHand) { From = LeadsNear; }
			else if (UntilOrders == 0) { From = LeadsFar; }
			else if (2 < There) { return SetState(StandsBy); }
		}
		if (From < 0)
		{
			constexpr float Close = 600.0f, NotFar = 1200.0f;
			Range = IsWithin(Close, Close) ? IsNear : IsWithin(NotFar, NotFar) ? IsMiddling : IsFar;
			From = Range;
		}
		NextPlan(static_cast<uint8>(From));
	}

	std::vector<FClassicValkyrie*> FClassicValkyrie::Band() const
	{
		std::vector<FClassicValkyrie*> There;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Each = Actor->AsCharacter();
			const FClassicFoe* Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe != nullptr && !Foe->bGone && Foe->Kind() == ClassicFoeKinds::Valkyrie) { There.push_back(static_cast<FClassicValkyrie*>(Actor)); }
		}
		return There;
	}

	bool FClassicValkyrie::Carry(uint8 Number)
	{
		switch (Number)
		{
			case StandsBy: return StandBy();
			case GoesNear: return GoNear();
			case GoesAbout: return GoAbout();
			case GoesAtHer: return GoAtHer();
			case GlidesAbout: return GlideAbout();
			case KeepsGuard: return KeepGuard();
			case GivesOrders: return GiveOrders();
			case GoesFar: return GoFar();
			case StandsAsTold:
				if (Part() == 0) { Enter(1); }
				return StandBy();
			case GoesAsTold:
				if (Part() == 0)
				{
					Enter(1);
					Goal = Told;
					Until = GoesFor;
				}
				return GoNear();
			case GlidesAsTold: return GlideAsTold();
			case GoesAtHerAsTold: return GoAtHer();
			case DivesAtHer: return DiveAtHer();
			case GuardsAsTold:
				if (Part() == 0)
				{
					Until = Left;
					Enter(1);
				}
				return KeepGuard();
			case ComesDown:
				if (!Presses(IsDown))
				{
					constexpr uint8 Sinking = 3;
					SetState(TakesOff);
					EnterBeat(Sinking);
				}
				return true;
			case Stands: return Stand();
			case Turns:
			{
				const bool bOver = TurnsAbout(!bGlides ? InStance(6) : Showing() == Flapping ? TurnsFlapping : TurnsGliding);
				MoveBy(OwnMotion());
				return bOver;
			}
			case Walks: return Walk();
			case ChangesStance: return ChangeStance();
			case Reels: return Reel(false);
			case IsBlocked: return Reel(true);
			case IsThrown: return FallsToGround();
			case TakesOff: return TakeOff();
			case Commands: return Command();
			case Slashes: return Slash();
			case Dives: return DiveDown();
			default: return false;
		}
	}

	FClassicActor::FPoint FClassicValkyrie::BesideHer(const FZone& Zone, bool bOtherSide)
	{
		if (Her() == nullptr) { return PlaceIn(Zone, 1.0f, {}); }
		const float OwnSide = Her()->SideOf(Place[0]);
		return PlaceIn(Zone, bOtherSide ? -OwnSide : OwnSide, Her()->Place);
	}

	void FClassicValkyrie::GoesThere(uint8 InPart, bool bHeeds)
	{
		if (Part() != InPart) { return; }
		if (Begins()) { Hold(WayAhead()); }
		if (!IsAhead(Goal[0]) || Until <= Steps() || (bHeeds && JustTold())) { Hold(0); }
	}

	bool FClassicValkyrie::RestsIn(uint8 InPart)
	{
		if (Part() != InPart) { return false; }
		if (HasRested()) { Next(); }
		return JustTold();
	}

	bool FClassicValkyrie::StandBy()
	{
		static constexpr uint8 Moves[] = {0, Turns, Stands, ChangesStance};
		constexpr int32 ChangesOnceIn = 16;
		if (Part() == 0)
		{
			if (JustTold()) { return true; }
			Enter(1);
		}
		TurnsToHer(1);
		if (Part() == 2)
		{
			if (JustTold()) { return true; }
			if (HasRested()) { Next(); }
		}
		if (Part() == 3 && Begins() && Draw() % ChangesOnceIn != 0) { return true; }
		return Row(Moves);
	}

	bool FClassicValkyrie::GoNear()
	{
		static constexpr uint8 Moves[] = {0, Turns, Walks, Turns, Stands};
		if (Part() == 0)
		{
			Enter(1);
			Goal = BesideHer(Draw() % 3 == 0 ? RightAtHer : Near);
			Until = GoesFor;
		}
		TurnsToIt(1);
		GoesThere(2, true);
		TurnsToHer(3);
		if (Part() == 4 && (HasRested() || JustTold())) { return true; }
		return Row(Moves);
	}

	bool FClassicValkyrie::GoFar()
	{
		if (Part() == 0)
		{
			Enter(1);
			const bool bPast = Draw() % 4 == 0;
			Goal = BesideHer(Far, bPast);
			Until = GoesFor;
		}
		return GoNear();
	}

	bool FClassicValkyrie::GoAbout()
	{
		static constexpr uint8 Moves[] = {0, Turns, TakesOff, Stands, TakesOff, Stands};
		if (Part() == 0)
		{
			if (bGlides) { Enter(4); }
			else
			{
				Enter(1);
				Goal = BesideHer(About);
				Until = GoesFor;
			}
			if (JustTold()) { return true; }
		}
		TurnsToIt(1);
		if (Part() == 2 && Begins())
		{
			if (bGlides) { Enter(3); }
			Hold(WayAhead());
		}
		if (Part() == 3)
		{
			constexpr float SlipsFor = -15.0f, PastBy = 100.0f;
			if (Beat() != Glides) { return Row(Moves); }
			// She slips on for a while as she comes down.
			const float Before = Speed[0] * SlipsFor + Goal[0];
			if (!IsAhead(Before))
			{
				if (PastBy < OffTo(Before))
				{
					Enter(1);
					return false;
				}
				Next();
			}
			else if (Until <= Steps()) { Next(); }
			if (JustTold()) { Next(); }
		}
		if (Part() == 4 && Begins() && !bGlides) { Enter(5); }
		return RestsIn(5) || Row(Moves);
	}

	bool FClassicValkyrie::GlideAsTold()
	{
		static constexpr uint8 Moves[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, Turns, Walks, Turns, Stands};
		constexpr uint8 OnFoot = 10;
		if (Part() < OnFoot)
		{
			if (Part() == 0)
			{
				Enter(1);
				Goal = Told;
				Until = GoesFor;
			}
			if (!Carry(GoesAbout)) { return false; }
			Enter(OnFoot);
		}
		TurnsToIt(OnFoot);
		GoesThere(OnFoot + 1, false);
		TurnsToHer(OnFoot + 2);
		if (Part() == OnFoot + 3 && HasRested()) { Next(); }
		return Row(Moves);
	}

	bool FClassicValkyrie::GoAtHer()
	{
		static constexpr uint8 Moves[] = {Turns, Walks, Slashes, Slashes, Stands};
		TurnsToHer(0);
		if (Part() == 1)
		{
			constexpr float Close = 300.0f;
			if (Begins())
			{
				if (SideOf(HerX()) * Side < 0.0f || IsWithin(Close, 0.0f) || (Draw() & 1) != 0) { Enter(2); }
				else
				{
					Hold(WayAhead());
					Until = 0xB4;
				}
			}
			if (Presses(AnyWay) && HasHerInReach()) { Enter(2); }
			if (Until <= Steps() || JustTold()) { Hold(0); }
		}
		if (Part() == 2)
		{
			if (Begins())
			{
				if (JustTold()) { return true; }
				const int32 Drawn = Draw() % 10;
				if (Drawn == 9) { HoldToo(Strikes | WayAhead()); }
				else
				{
					if (Drawn < 6) { HoldToo(Strikes); }
					Next();
				}
			}
			// The first slash is far enough along for the next.
			if (Beat() == 1)
			{
				Next();
				Hold(Runs);
				if ((Draw() & 1) != 0) { HoldToo(Strikes); }
				HoldToo(WayAhead());
			}
		}
		if (Part() == 3 && Begins())
		{
			if (JustTold()) { return true; }
			if (!Presses(Runs) && Draw() % 3 == 0 && HasHerInReach()) { HoldToo(WayAhead()); }
		}
		return RestsIn(4) || Row(Moves);
	}

	bool FClassicValkyrie::GlideAbout()
	{
		static constexpr uint8 Moves[] = {0, Turns, TakesOff, Stands, Stands, TakesOff, Dives, Stands};
		if (Part() == 0)
		{
			Enter(1);
			Goal = BesideHer(About);
			Passes = Draw() % 20 * 2 + 10;
		}
		TurnsToIt(1);
		if (Part() == 2 && Begins())
		{
			if (bGlides) { Enter(3); }
			Hold(WayAhead());
		}
		if (Part() == 3)
		{
			constexpr float SlipsFor = -15.0f, NoLongerFast = 5.0f, Fast = 10.0f, NearlyStill = 7.0f;
			constexpr int32 LooksEvery = 30;
			const float Slips = Speed[0] * SlipsFor + Goal[0];
			const auto FlapsNext = [this] { return Draw() % 24 * 5; };
			const auto GoesOn = [&] { return IsAhead(Slips + Goal[0]); };
			if (Begins()) { Until = FlapsNext(); }
			if (Beat() == Glides)
			{
				if (Steps() % LooksEvery == LooksEvery - 1 && (NoLongerFast < FastAcross() || !GoesOn())) { Goal = BesideHer(About); }
				if (!GoesOn())
				{
					Enter(1);
					return false;
				}
				if (Fast < FastAcross() && Until <= Steps())
				{
					HoldToo(Strikes);
					Until = FlapsNext();
					CountAnew();
				}
				if (Passes == 0) { Enter(0.0f <= SideOf(Slips) * Side ? 6 : 5); }
				else { Passes = std::max(Passes - 1, 0); }
			}
			if (Beat() == Flaps && Until <= Steps())
			{
				if (FastAcross() < NearlyStill) { LetGoOf(Strikes); }
				if (!GoesOn())
				{
					Enter(1);
					return false;
				}
			}
		}
		if (Part() == 6)
		{
			constexpr float Flattest = 0.34906584f, Steepest = 1.0471976f, Past = 150.0f;
			if (Begins())
			{
				if (bGlides) { Steep = Between(Flattest, Steepest); }
				else { Enter(7); }
			}
			if (0.0f < SideOf(Side * Past + HerX()) * Side) { Press(Runs); }
		}
		else if (Part() == 5)
		{
			if (Begins() && !bGlides) { Enter(7); }
		}
		else if (Part() == 4 && Begins())
		{
			Enter(bGlides ? 1 : 7);
			if (bGlides) { return false; }
		}
		return RestsIn(7) || Row(Moves);
	}

	bool FClassicValkyrie::KeepGuard()
	{
		static constexpr uint8 Moves[] = {0, Turns, Stands, Slashes, Stands};
		if (Part() == 0)
		{
			Until = Draw() % 10 * 30 + 0x78;
			Next();
			if (JustTold()) { return true; }
		}
		TurnsToHer(1);
		if (Part() == 2 && !JustTold() && Steps() <= Until)
		{
			constexpr int32 StaysFor = 0x77, LooksEvery = 30;
			Press(StrikesElse);
			if (StaysFor < Steps() && Steps() % LooksEvery == 0)
			{
				if (Presses(AnyWay))
				{
					if (Draw() % 11 == 0) { Hold(0); }
				}
				else if (const int32 Drawn = Draw() % 7; 5 <= Drawn) { Hold(Drawn == 5 ? GoesLeft : GoesRight); }
			}
		}
		if (Part() == 3 && Begins() && !Presses(Runs)) { Enter(4); }
		return RestsIn(4) || Row(Moves);
	}

	bool FClassicValkyrie::GiveOrders()
	{
		static constexpr uint8 Moves[] = {Turns, Commands, Stands};
		if (Part() == 0) { TurnsToHer(0); }
		if (Part() == 1 && Begins()) { TellsOthers(); }
		if (Part() == 2 && HasRested()) { Next(); }
		return Row(Moves);
	}

	void FClassicValkyrie::TellsOthers()
	{
		/** What she does herself, by how far she is from the one they are after: guards herself, the same for longer, or dives; of so many. */
		struct FOwn { int32 Guards, Stays, All; };
		static constexpr FOwn Owns[] = {{4, 8, 10}, {2, 4, 6}, {0, 2, 4}, {0, 2, 2}, {2, 6, 8}, {2, 4, 6}};
		/** What another is told: nothing, one thing, or the second one time in three. */
		enum EHow : uint8 { Nothing, One, Either };
		struct FTold { EHow How = Nothing; FOrders What, Else; };
		static constexpr FTold ToldBy[3][2][4] = {
			{{{One, {Guard, TheSame}}, {One, {GoToHer, Guard}}, {One, {GoToLeader, StayAbout}}, {One, {GoBehind, StayAbout}}},
				{{One, {GoToHer, StayAbout}}, {One, {GoToLeader, StayAbout}}, {One, {GoToLeader, StayAbout}}, {}}},
			{{{One, {Attack, TheSame}}, {Either, {GoToHer, Attack}, {Glide, Attack}}, {}, {One, {GoToLeader, StayAbout}}},
				{{One, {Attack, TheSame}}, {Either, {Attack, TheSame}, {Glide, Attack}}, {One, {GoToLeader, StayAbout}}, {One, {GoToLeader, StayAbout}}}},
			{{{Either, {Dive, StayAbout}, {Attack, TheSame}}, {Either, {Dive, StayAbout}, {Glide, Attack}}, {One, {Glide, StayAbout}}, {One, {Dive, StayAbout}}},
				{{One, {Dive, StayAbout}}, {Either, {Dive, StayAbout}, {Attack, TheSame}}, {One, {Attack, TheSame}}, {One, {Dive, StayAbout}}}}};
		constexpr int32 AgainAfter = 0xB4;
		const auto StepsOff = [](float Off)
		{
			static constexpr float Marks[] = {300.0f, 600.0f, 900.0f, 1200.0f, 1500.0f};
			return static_cast<int32>(std::ranges::count_if(Marks, [Off](float Each) { return Each < Off; }));
		};

		const std::vector<FClassicValkyrie*> There = Band();
		for (FClassicValkyrie* const Each : There)
		{
			if (!Each->CanBeTold()) { continue; }
			Each->FromLeader = StepsOff(OffTo(Each->Place[0]));
			Each->FromHer = StepsOff(Each->OffTo(HerX()));
		}

		enum : std::size_t { GuardsItself, StaysSo, Joins };
		const FOwn& Own = Owns[FromHer];
		const int32 Drawn = Draw() % Own.All;
		const std::size_t Does = Drawn < Own.Guards ? GuardsItself : Drawn < Own.Stays ? StaysSo : Joins;
		const bool bAsShePleases = 6 - FromHer <= Draw() % 7;
		int32 For = 600;
		if (Does == Joins)
		{
			For = TruncateToInt32(OffTo(HerX()) / 10.0f + 240.0f);
			IsToldTo({Dive, AsShePleases}, For);
			bWontHear = true;
		}
		else
		{
			if (Does == GuardsItself) { For = 480; }
			else if (bAsShePleases) { For = 300; }
			if (bAsShePleases) { ForgetOrders(); }
			else { IsToldTo({Guard, Does == GuardsItself ? AsShePleases : TheSame}, Does == GuardsItself ? 0xB4 : For); }
		}
		Told = PlaceIn(Beside, Side, Place);

		const auto Twice = [](float Of) { return TruncateToInt32(Of + Of); };
		for (FClassicValkyrie* const Each : There)
		{
			if (Each == this || !Each->CanBeTold()) { continue; }
			const int32 Lasts = Does == Joins ? For : Draw() % 20 + For;
			const int32 First = Twice(ShareOfLife() * 3.0f + static_cast<float>(Each->FromLeader + 1));
			const int32 Second = First + (6 - Each->FromLeader) * 2;
			const int32 Third = Second + Twice((1.0f - ShareOfLife()) * 3.0f + 1.0f);
			const auto OneOf = [&]
			{
				const int32 Number = Draw() % (Third + 1);
				return Number < First ? 0 : Number < Second ? 1 : Number < Third ? 2 : 3;
			};
			const int32 How = OneOf(), Which = OneOf();
			if (How < 2)
			{
				const FTold& What = ToldBy[Does][How][Which];
				if (What.How != Nothing) { Each->IsToldTo(What.How == Either && Draw() % 3 == 2 ? What.Else : What.What, Lasts); }
			}
			else
			{
				// A number is drawn here for what is told anew at once.
				if (How == 2 && Does != Joins) { Draw(); }
				const bool bTold = Draw() % 4 == 3;
				Each->IsToldTo(bTold ? FOrders{GoToLeader, StayAbout} : FOrders{}, Lasts);
				if (!bTold) { Each->Heeds = HeedsNone; }
			}
			if (Each->Orders.First == Dive) { Each->bWontHear = true; }
		}
		UntilOrders = AgainAfter;
	}

	bool FClassicValkyrie::DiveAtHer()
	{
		static constexpr uint8 Moves[] = {0, Turns, TakesOff, Stands, Stands, TakesOff, Dives, Stands};
		if (Her() != nullptr) { Goal = Her()->Place; }
		const float FromTold = OffTo(Told[0]);
		if (Part() == 0) { Enter(1); }
		TurnsToIt(1);
		if (Part() == 2 && Begins())
		{
			if (bGlides) { Enter(3); }
			Hold(WayAhead());
		}
		if (Part() == 3)
		{
			constexpr float NotFar = 600.0f, Low = 150.0f, High = 350.0f, Fast = 10.0f;
			(void)Begins();
			const float Over = Ground - Place[1], Ahead = SideOf(Goal[0]) * Side;
			if (Beat() == Glides)
			{
				if (Over < Low || (FromTold <= NotFar && Over < High && Fast < FastAcross())) { HoldToo(Strikes); }
				else if (Ahead <= 0.0f && !IsAhead(Goal[0]))
				{
					Enter(0);
					return false;
				}
				if (Left == 0 && 0.0f < Ahead) { Enter(6); }
			}
			else if (Beat() == Flaps && Speed[1] != 0.0f)
			{
				if (FastAcross() < (FromTold <= NotFar ? 1.0f : 7.0f)) { LetGoOf(Strikes); }
				if (Ahead <= 0.0f && Presses(Strikes) && !IsAhead(Goal[0]))
				{
					Enter(0);
					return false;
				}
			}
		}
		if (Part() == 6)
		{
			constexpr int32 Aims = 9;
			if (Begins() && !bGlides) { Enter(7); }
			if (KeyBegins(Aims)) { Steep = AimsDive(); }
			Press(Runs);
		}
		else if (Part() == 5)
		{
			if (Begins() && !bGlides) { Enter(7); }
		}
		else if (Part() == 4 && Begins())
		{
			Enter(bGlides ? 0 : 7);
			if (bGlides) { return false; }
		}
		if (Part() == 7 && HasRested()) { Next(); }
		return Row(Moves);
	}

	float FClassicValkyrie::AimsDive()
	{
		constexpr float NoLength = 1.1920929e-07f, ComesIn = 20.0f, FromOver = 100.0f, More = 0.08726646f, Flattest = 0.2617994f, Steepest = 1.3089969f;
		const FPoint At = Her() != nullptr ? Her()->Middle() : FPoint{};
		const float Meets = OffTo(At[0]) / ComesIn * (Her() != nullptr ? Her()->Speed[0] : 0.0f) + At[0];
		const FPoint Way{Meets - Place[0], At[1] - (Place[1] - FromOver)};
		const float Off = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		const FPoint Straight = Off < NoLength ? FPoint{} : FPoint{Way[0] * (1.0f / Off), Way[1] * (1.0f / Off)};
		const float Down = Atan2f(Straight[1], std::fabs(Straight[0]));
		return std::clamp(Between(-More, More) + Down, Flattest, Steepest);
	}

	bool FClassicValkyrie::Stand()
	{
		if (Beat() == Idles && bGlides) { EnterBeat(Glides); }
		const bool bOver = Beat() < Glides ? StandsGuarding() : HoldsHerselfAloft();
		MoveBy(OwnMotion());
		return bOver;
	}

	bool FClassicValkyrie::StandsGuarding()
	{
		constexpr int32 OtherOnceIn = 5;
		bool bOver = false;
		if (Beat() == Idles)
		{
			const int32 Own = bOtherStance ? 4 : 0;
			if (Presses(StrikesElse)) { EnterBeat(RaisesGuard); }
			else
			{
				if (Showing() != 0 && Showing() != 4) { Play(Own); }
				else if (AnimationOver()) { RestartEither(Own, Own + 1, OtherOnceIn); }
				bOver = !BeatBegins() && AnimationOver();
			}
		}
		if (Beat() == RaisesGuard)
		{
			if (BeatBegins())
			{
				if (Showing() == ShowsBlocked)
				{
					Play(Guarding);
					EnterBeat(IsOnGuard);
				}
				else { Restart(InStance(0x13)); }
			}
			if (AnimationOver()) { EnterBeat(IsOnGuard); }
		}
		if (Beat() == IsOnGuard)
		{
			if (Presses(StrikesElse))
			{
				if (PressesAhead())
				{
					Play(GuardsAhead);
					if (TrackKey() == 1) { PushBy(ValkyrieGuards); }
				}
				else if (PressesBehind())
				{
					Play(GuardsBack);
					if (TrackKey() == 1) { PushBy(ValkyrieGuards, -1.0f); }
				}
				else { Play(Guarding); }
				bGuards = true;
			}
			else { EnterBeat(LowersGuard); }
		}
		if (Beat() == LowersGuard)
		{
			if (BeatBegins()) { Restart(InStance(0x19)); }
			else if (AnimationOver()) { bOver = true; }
		}
		return bOver;
	}

	bool FClassicValkyrie::HoldsHerselfAloft()
	{
		bool bOver = false;
		if (Beat() != Lands && Presses(IsDown)) { EnterBeat(Lands); }
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Play(InStance(LandsSo)); }
			else if (AnimationOver())
			{
				bGlides = false;
				bOver = true;
			}
		}
		if (Beat() == Glides)
		{
			if (Presses(Strikes)) { EnterBeat(FlapsFirst); }
			else
			{
				if (AnimationOver()) { Play(Showing() == Flapping || Showing() == TurnsFlapping ? FlapsEnd : Gliding); }
				PushBy(ValkyrieGlides);
			}
		}
		if (Beat() == FlapsFirst)
		{
			if (BeatBegins())
			{
				if (Showing() == TurnsFlapping)
				{
					Play(Flapping);
					EnterBeat(Flaps);
				}
				else { Play(FlapsBegin); }
			}
			if (AnimationOver()) { EnterBeat(Flaps); }
			else { LiftBy(ValkyrieGlides); }
		}
		if (Beat() == Flaps)
		{
			if (BeatBegins()) { Play(Flapping); }
			if (!Presses(Strikes)) { EnterBeat(FlapsLast); }
		}
		if (Beat() == FlapsLast)
		{
			if (BeatBegins()) { Play(FlapsEnd); }
			if (AnimationOver()) { bOver = true; }
		}
		return bOver;
	}

	bool FClassicValkyrie::Walk()
	{
		enum : uint8 { Goes, Stops, IsStopping };
		constexpr int32 SetsOut = 0xC, GoesOn = 0xE, ComesToRest = 0xF;
		bool bOver = false, bGoes = false;
		if (Beat() == Goes)
		{
			const bool bStarts = BeatBegins();
			if (PressesAhead())
			{
				if (Showing() == SetsOut || Showing() == SetsOut + 1)
				{
					if (AnimationOver()) { Play(GoesOn); }
				}
				else if (Showing() != GoesOn) { Restart(InStance(SetsOut)); }
				bGoes = true;
			}
			else if (bStarts) { bOver = true; }
			else { EnterBeat(Stops); }
		}
		if (Beat() == Stops)
		{
			Restart(InStance(ComesToRest));
			EnterBeat(IsStopping);
		}
		if (Beat() == IsStopping && AnimationOver()) { bOver = true; }
		if (bGoes) { PushBy(ValkyrieMoves); }
		MoveBy(OwnMotion());
		return bOver;
	}

	bool FClassicValkyrie::ChangeStance()
	{
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(InStance(2)); }
			else if (AnimationOver()) { EnterBeat(1); }
		}
		const bool bOver = Beat() == 1;
		if (bOver) { bOtherStance = !bOtherStance; }
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	bool FClassicValkyrie::Command()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(ShowsCommanding); }
			if (AnimationOver())
			{
				bOtherStance = false;
				bOver = true;
			}
		}
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	bool FClassicValkyrie::Reel(bool bBlocked)
	{
		enum : int32 { StillGliding = 4, BackOnFeet = 3 };
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				if (bBlocked) { Restart(ShowsBlocked); }
				else { RestartEither(ShowsReeling, ShowsReeling + 1, 2); }
				FaceStriker();
				ThrowByBlow(0.7f, 0.7f, true, true, {0.3f, 0.3f});
			}
			else if (AnimationOver())
			{
				bOver = true;
				bGlides = !Presses(IsDown);
				if (bGlides || !bBlocked) { ChooseFrom(bGlides ? StillGliding : BackOnFeet); }
			}
			if (bBlocked) { bGuards = true; }
		}
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	bool FClassicValkyrie::FallsToGround()
	{
		enum : uint8 { Flies, Falls, Rebounds, Tumbles, Lies, GetsUp };
		enum : int32 { FallsSo = 0x2C, FallsElse = 0x35, TumblesFirst = 0x3B, TumblesSecond, TumblesThird, TumblesFourth };
		bool bOver = false;
		if (Beat() == Flies)
		{
			const bool bStarts = BeatBegins();
			// Struck where she stands she may fall there and then.
			if (bStarts && MayTumble() && 4 <= Draw() % (Landed() ? 8 : 4)) { EnterBeat(Tumbles); }
			else
			{
				if (bStarts)
				{
					FaceStriker();
					ThrowByBlow(0.7f, 0.5f, false, true, {0.3f, 0.1f});
					DropsWhatSheHas();
					Play(ShowsThrown);
				}
				if (AnimationOver()) { EnterBeat(Falls); }
				else { Press(KeepsFlying); }
			}
		}
		if (Beat() == Falls)
		{
			if (BeatBegins()) { RestartEither(FallsSo, FallsElse, 2); }
			if (Landed()) { EnterBeat(Rebounds); }
			else { Press(KeepsFlying); }
		}
		if (Beat() == Rebounds)
		{
			if (BeatBegins())
			{
				if (Showing() == FallsElse) { RestartEither(0x36, 0x38, 2); }
				else if (Showing() == FallsSo)
				{
					if (IsDead()) { Restart(0x31); }
					else { RestartEither(0x2D, 0x31, 2); }
				}
			}
			if (AnimationOver())
			{
				if (Showing() == 0x38) { Restart(0x39); }
				else { EnterBeat(Lies); }
			}
		}
		if (Beat() == Tumbles)
		{
			if (BeatBegins())
			{
				FaceStriker();
				const int32 Shown = TumblesFirst + Draw() % 4;
				Play(Shown);
				if (Shown == TumblesThird) { ThrowByBlow(0.7f, 0.5f, true, true, {0.3f, 0.2f}); }
			}
			switch (Showing())
			{
				case TumblesFirst: Stride(ValkyrieFallsFirst); break;
				case TumblesSecond: Stride(ValkyrieFallsSecond); break;
				case TumblesThird: Stride(ValkyrieFallsThird); break;
				case TumblesFourth: Stride(ValkyrieFallsFourth); break;
				default: break;
			}
			if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins())
			{
				switch (Showing())
				{
					case 0x2D: Play(0x2E); break;
					case 0x31:
					case TumblesThird: Play(0x32); break;
					case 0x36:
					case TumblesFirst: Play(0x37); break;
					case 0x39:
					case TumblesSecond:
					case TumblesFourth: Play(0x3A); break;
					default: break;
				}
				bGlides = false;
			}
			if (ShareOfLife() * -90.0f + 100.0f <= static_cast<float>(BeatSteps()))
			{
				if (IsDead()) { Leave(bLeads ? 4 : 1, bLeads ? 4 : 1); }
				else { EnterBeat(GetsUp); }
			}
		}
		if (Beat() == GetsUp)
		{
			if (BeatBegins())
			{
				switch (Showing())
				{
					case 0x2E: Play(InStance(0x2F)); break;
					case 0x32: Play(InStance(0x33)); break;
					case 0x37: Play(InStance(0x3F)); break;
					case 0x3A: Play(InStance(0x41)); break;
					default: break;
				}
			}
			bOver = AnimationOver();
		}
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	bool FClassicValkyrie::TakeOff()
	{
		enum : uint8 { Crouches, Leaps, Spreads, Sinking, LandsAgain };
		constexpr int32 WingsSpread = 4;
		bool bOver = false;
		const auto FliesUp = [this]
		{
			if (PressesAhead()) { GoBy(ValkyrieTakesOff); }
			Press(KeepsFlying);
		};
		if (Beat() == Crouches)
		{
			if (BeatBegins())
			{
				if (bGlides) { EnterBeat(Sinking); }
				Restart(0x11);
			}
			else if (AnimationOver()) { EnterBeat(Leaps); }
		}
		if (Beat() == Leaps)
		{
			if (BeatBegins())
			{
				Restart(0x12);
				LiftBy(ValkyrieTakesOff, Between(0.75f, 1.0f));
			}
			if (AnimationOver()) { EnterBeat(Spreads); }
			else { FliesUp(); }
		}
		if (Beat() == Spreads)
		{
			if (BeatBegins()) { Restart(0x1B); }
			else if (AnimationOver()) { bOver = bGlides = true; }
			if (TrackKey() < WingsSpread) { FliesUp(); }
			else { PushBy(ValkyrieGlides); }
		}
		if (Beat() == Sinking)
		{
			if (BeatBegins()) { Play(Sinks); }
			if (Presses(IsDown)) { EnterBeat(LandsAgain); }
		}
		if (Beat() == LandsAgain)
		{
			if (BeatBegins())
			{
				Play(InStance(LandsSo));
				bGlides = false;
			}
			bOver = AnimationOver();
		}
		MoveBy(ValkyrieTakesOff);
		return bOver;
	}

	bool FClassicValkyrie::Slash()
	{
		constexpr int32 AtOnce = 7;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				ForgetMet();
				// After another her spear is on its way already.
				const float From = !Presses(Runs) ? 0.0f : bOtherStance ? 8.0f : 6.0f;
				const bool bCrosses = Presses(Strikes);
				Restart((bOtherStance ? SlashesBack : SlashesFirst) + (bCrosses ? 1 : 0), From);
				bOtherStance = bOtherStance != bCrosses;
			}
			else if (SlashesFirst <= Showing() && Showing() <= SlashesLast && KeyBegins(AtOnce)) { EnterBeat(1); }
		}
		if (Beat() == 1) { bOver = AnimationOver(); }
		const int32 AtKey = TrackKey();
		const bool bFirst = Showing() == SlashesFirst || Showing() == SlashesOver, bBack = Showing() == SlashesBack || Showing() == SlashesLast;
		if (PressesAhead())
		{
			constexpr float Most = 8.0f;
			if (bBack && 3 <= AtKey && AtKey <= 5) { Push(1.0f, Most); }
			if (bFirst && 2 <= AtKey && AtKey <= 3) { Push(2.0f, Most); }
		}
		if ((bBack && !KeyBegins(5)) || (bFirst && !KeyBegins(6))) { Stance.bHarmless = true; }
		if (!bOver) { StrikeWith(ValkyrieBlows[0]); }
		MoveBy(ValkyrieMoves);
		return bOver;
	}

	bool FClassicValkyrie::DiveDown()
	{
		enum : uint8 { Poises, Falls, Recovers };
		constexpr int32 Poised = 9;
		if (Beat() == Poises)
		{
			if (BeatBegins()) { Play(DiveBegins); }
			if (Poised < TrackKey() && !Presses(Runs)) { EnterBeat(Falls); }
			if (2 <= TrackKey() && TrackKey() <= 5)
			{
				LiftBy(ValkyrieDives);
				PushBy(ValkyrieDives);
			}
			if (KeyBegins(Poised)) { Speed = {Cosf(Steep) * ValkyrieDives.MostFall * Side, Sinf(Steep) * ValkyrieDives.MostFall}; }
			if (Landed()) { EnterBeat(Recovers); }
			Press(Aloft);
			MoveBy(ValkyrieDives);
		}
		if (Beat() == Falls)
		{
			if (BeatBegins()) { Play(Diving); }
			if (Presses(IsDown)) { EnterBeat(Recovers); }
			else { MoveBy(ValkyrieTakesOff); }
		}
		bool bOver = false;
		if (Beat() == Recovers)
		{
			if (BeatBegins())
			{
				bGlides = false;
				Play(InStance(DiveEnds));
			}
			bOver = AnimationOver();
			if (!bOver) { MoveBy(ValkyrieMoves); }
		}
		StrikeWith(ValkyrieBlows[1]);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicValkyrie(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicValkyrie>(World, Flags, Variant);
	}
}
