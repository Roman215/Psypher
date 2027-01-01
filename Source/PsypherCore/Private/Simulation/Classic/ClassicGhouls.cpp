#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	bool IsClassicLightNear(const FClassicActor& It, FClassicActor& Light)
	{
		constexpr float CharmWithin = 300.0f, PenitenteWithin = 500.0f, DrawnWithin = 600.0f, WiderBy = 10.0f;
		const auto Off = [&It](const std::array<float, 2>& From)
		{
			const float Across = It.Place[0] - From[0], Down = It.Place[1] - From[1];
			return std::sqrt(Across * Across + Down * Down);
		};
		FClassicCharacter* const By = Light.AsCharacter();
		if (By == nullptr) { return false; }
		if (const FClassicCharm* const Charm = By->AsCharm())
		{
			return Charm->Number() == ClassicCharm::LightsTheDark && Off(Charm->Place) <= CharmWithin;
		}
		if (const FClassicFoe* const Foe = By->AsFoe())
		{
			constexpr float LampBehind = -20.0f, LampUp = 200.0f;
			return Foe->Kind() == ClassicFoeKinds::Penitente && Off({By->Side * LampBehind + By->Place[0], By->Place[1] - LampUp}) <= PenitenteWithin;
		}
		return By->AsPlayer() != nullptr && By->bDrawsPhozons
			&& Off(By->PhozonsGoTo()) < std::min(DrawnWithin, static_cast<float>(By->Steps()) * WiderBy);
	}

	/**
	 * A ghoul: a dog, a bird or a fish. In the dark it is a shadow nothing strikes; where a light falls on it, of phozons being
	 * drawn or a penitente's, it takes its body. It runs or flies at her and past her, and any blow ends it.
	 */
	class FClassicGhoul final : public FClassicFoe
	{
	public:
		FClassicGhoul(FClassicWorld& World, const FClassicFlags& Flags, uint8 InSort, int32 Variant) : FClassicFoe(World, Flags, Ghouls[InSort]), Sort(InSort)
		{
			constexpr uint8 LayerOverAll = 5;
			constexpr int32 DarkForMade = 65;
			bLeavesArea = bHidesLife = true;
			bLeavesPhozon = Variant == OfItself;
			if (Variant == Shadow || Variant == ShadowWithAim)
			{
				bUnseen = true;
				StaysDark = DarkForMade;
			}
			bHasAim = Variant == ShadowWithAim || Variant == WithAim;
			SetLayer(LayerOverAll);
			SetMeets(PlayersBody, FoesBody);
			Press(Sort == Dog ? FallsDown | SlowsDown | SlowsAloft : SlowsAloft);
			bNoShadow = Sort != Dog;
			SetState(Idles);
		}

		/** A dog on its way into the ground, where creeps come up. */
		bool DigsIn() const { return bDigsIn; }

	private:
		enum ESort : uint8 { Dog, Bird, Fish };
		/** The area's own; and those made in the course of play, who leave no phozon: as it is, or a shadow at first; and with an
		 * aim of its own, the dog to dig itself in, the bird to go for Odette. */
		enum EVariant : int32 { OfItself, Made, Shadow, ShadowWithAim, WithAim };
		enum EMove : uint8 { Idles, IdlesOn, Turns, Goes, Dies, DigsItselfIn, Hunts = 8, HuntsPast, GoesForOdette };
		enum EShows : int16
		{
			DogStands = 0x00, DogGoes = 0x02, DogRunsBy = 0x04, DogWaits = 0x06, DogTurns = 0x09, DogDies = 0x0C, DogFrozen, BirdHovers = 0x10, BirdFlies = 0x12,
			BirdTurns = 0x14, BirdTurnsElse = 0x16, BirdDies = 0x1A, BirdFrozen, FishHovers = 0x1C, FishSwims = 0x1E, FishTurns = 0x20, FishDies = 0x22,
			FishFrozen, DogDigs = 0x3B,
		};
		/** What each of them shows for the same. */
		struct FShows { int16 Standing, Waiting, Going, Dying, Frozen; };
		static constexpr FShows Looks[]{{DogStands, DogWaits, DogGoes, DogDies, DogFrozen}, {BirdHovers, BirdFlies, BirdFlies, BirdDies, BirdFrozen},
			{FishHovers, FishSwims, FishSwims, FishDies, FishFrozen}};

		/** A shadow has its own picture beside each it has in the body, but as it dies or is frozen. */
		int32 Shown(int32 Number) const override
		{
			const bool bAlike = std::ranges::any_of(Looks, [Number](const FShows& Each) { return Number == Each.Dying || Number == Each.Frozen; });
			return bUnseen && !bAlike ? Number + 1 : Number;
		}
		void Reflect() override;
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter&) override { MeetsNobodyFor = 60; }
		void ShowsFrozen() override { Play(Looks[Sort].Frozen); }

		const FClassicFoeMotion& Motion() const { return Sort == Dog ? GhoulDogGoes : Sort == Bird ? GhoulBirdGoes : GhoulFishGoes; }
		/** Whose light it is in, and whether it is dark about it. */
		void LooksForLight();
		/** The other of its two pictures, from where this one is. */
		void Becomes(bool bShadow);
		bool DiesOfIt();
		bool GoAbout();
		bool DigIn();
		/** A place near whom it is after, so far off at least and at most, on its side of them or beyond. */
		float XNear(int32 Least, int32 Most, bool bBeyond);
		uint32 WaysToGoal() const { return (Place[0] <= Goal[0] ? GoesRight : GoesLeft) | (Place[1] <= Goal[1] ? GoesDown : GoesUp); }
		void LetsGoOfPast();
		/** The last two parts of a plan: it stays about where it is, for so many steps or so many more. True once they are out. */
		bool StaysAbout(int32 Least, int32 More);

		bool RunAtHer();
		bool MayDig() const;
		bool FlyAtHer(bool bAtHer, bool bPast);
		bool SwimAtHer(bool bPast);

		uint8 Sort;
		bool bUnseen = false, bLeavesPhozon = true, bHasAim = false, bDark = false, bStruck = false, bDigsIn = false, bSheIsFirm = false;
		/** For how long it is in the dark as it begins, and still in the light once she lets go of it. */
		int32 StaysDark = 0, StaysLit = 0;
		int32 MeetsNobodyFor = 0;
		/** The bird goes for her, or for an Odette for as long as that one is there. */
		bool bGoesForHer = false;
		FClassicCharacter* Odette = nullptr;
		std::weak_ptr<const void> OdetteThere;
	};

	void FClassicGhoul::LooksForLight()
	{
		constexpr int32 LitAfter = 0x78;
		FClassicCharacter* const She = Her();
		const bool bLit = Owner != nullptr && IsClassicLightNear(*this, *Owner);
		const bool bHers = Owner == She;
		if (bHers && bLit) { StaysLit = LitAfter; }
		else if (bHers && StaysLit != 0) { --StaysLit; }
		else if (!bLit)
		{
			Owner = nullptr;
			if (She != nullptr && IsClassicLightNear(*this, *She)) { Owner = She; }
			else
			{
				const auto Found = std::ranges::find_if(World.Listed(), [this](FClassicActor* const Each) { return IsClassicLightNear(*this, *Each); });
				if (Found != World.Listed().end()) { Owner = (*Found)->AsCharacter(); }
			}
		}
		bDark = StaysDark != 0 || Owner == nullptr || (Owner == She && StaysLit == 0);
	}

	void FClassicGhoul::Becomes(bool bShadow)
	{
		const int32 Number = Animation() - (bShadow ? 0 : 1);
		bUnseen = bShadow;
		if (!bShadow)
		{
			constexpr int32 TakesBody = 0x1B3;
			Sounds(TakesBody);
		}
		ChangeAnimation(Shown(Number), static_cast<float>(TruncateToInt32(Picture.Sprite.Time)));
	}

	void FClassicGhoul::Reflect()
	{
		constexpr float Pales = 0x1.24924ap-3f, PalesTo = 0.3f, Appears = 0x1.555556p-5f;
		StrikeWith(GhoulTouch[0]);
		Stance.bPassesThrough = true;
		LooksForLight();
		if ((bDark && !bStruck) == bUnseen) { Fade = std::min(1.0f, Fade + Appears); }
		else
		{
			Fade = std::max(PalesTo, Fade - Pales);
			if (Fade <= PalesTo) { Becomes(!bUnseen); }
		}
		if (bUnseen) { Stance.bUnhurt = Stance.bNeverAils = true; }
		bFloats = Sort != Dog;
		StaysDark = std::max(StaysDark - 1, 0);
		if (MeetsNobodyFor != 0)
		{
			Stance.bHarmless = true;
			--MeetsNobodyFor;
		}
		bSheIsFirm = Her() != nullptr && Her()->IsFirm();
	}

	void FClassicGhoul::Struck(FClassicCharacter* By)
	{
		if (0 < Ailment(EClassicAilment::Freeze))
		{
			LoseLife(By, Dies);
			bStruck = bStruck || State() == Dies;
			return;
		}
		bStruck = true;
		SetState(Dies);
	}

	void FClassicGhoul::Choose()
	{
		constexpr int32 GivesUpOnceIn = 5;
		if (Sort == Dog)
		{
			SetState(Hunts);
			return;
		}
		if (Sort == Bird && bHasAim)
		{
			if (Draw() % GivesUpOnceIn != 0)
			{
				SetState(GoesForOdette);
				return;
			}
			bHasAim = false;
		}
		SetState(bSheIsFirm ? HuntsPast : Hunts);
	}

	bool FClassicGhoul::Carry(uint8 Number)
	{
		switch (Number)
		{
			case Idles:
			case IdlesOn:
			{
				bool bOver = false;
				if (Beat() == 0)
				{
					if (!BeatBegins()) { bOver = AnimationOver(); }
					else if (Number == Idles) { Restart(Looks[Sort].Standing); }
					else { Play(Looks[Sort].Waiting); }
				}
				MoveBy(Motion());
				return bOver;
			}
			case Turns:
			{
				const bool bElse = Sort == Bird && (Draw() & 1) == 0;
				const bool bOver = TurnsAbout(Sort == Dog ? DogTurns : Sort == Fish ? FishTurns : bElse ? BirdTurnsElse : BirdTurns);
				if (Sort != Dog)
				{
					GoBy(Motion());
					RiseBy(Motion());
				}
				MoveBy(Motion());
				return bOver;
			}
			case Goes: return GoAbout();
			case Dies:
			{
				const bool bOver = DiesOfIt();
				MoveBy(Motion());
				return bOver;
			}
			case DigsItselfIn: return DigIn();
			case Hunts: return Sort == Dog ? RunAtHer() : Sort == Bird ? FlyAtHer(true, false) : SwimAtHer(false);
			case HuntsPast: return Sort == Bird ? FlyAtHer(true, true) : SwimAtHer(true);
			case GoesForOdette: return FlyAtHer(false, false);
			default: return false;
		}
	}

	bool FClassicGhoul::GoAbout()
	{
		const FClassicFoeMotion* By = &Motion();
		bool bOver = false;
		if (Beat() == 0)
		{
			if (Sort != Dog) { Play(Looks[Sort].Going); }
			const uint32 Across = Presses() & AnyWay;
			bOver = Sort == Dog ? Across != WayAhead() : !Presses(AnyWay | GoesUp | GoesDown) || Across == WayBack();
			if (!bOver)
			{
				if (Sort == Dog)
				{
					const bool bRuns = Presses(Strikes);
					Play(bRuns ? DogRunsBy : DogGoes);
					if (bRuns) { By = &GhoulDogRuns; }
				}
				GoBy(*By);
				if (Sort != Dog) { RiseBy(*By); }
			}
		}
		MoveBy(*By);
		return bOver;
	}

	bool FClassicGhoul::DiesOfIt()
	{
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.3f, 0.1f, false, true, {0.1f, 0.05f});
			Restart(Looks[Sort].Dying);
		}
		if (!AnimationOver()) { return false; }
		bStruck = false;
		LeaveAtOnce(bLeavesPhozon ? 1 : 0, bLeavesPhozon ? 1 : 0);
		return true;
	}

	bool FClassicGhoul::DigIn()
	{
		constexpr int32 OfTheDead = 2;
		if (Beat() != 0) { return false; }
		if (BeatBegins())
		{
			Restart(DogDigs);
			bDigsIn = true;
		}
		if (!AnimationOver()) { return false; }
		bStruck = false;
		std::unique_ptr<FClassicFoe> Made = MakeClassicCreeps(World, Flags, OfTheDead);
		Made->ChooseFirst();
		FClassicActor& Creeps = World.Add(std::move(Made));
		Creeps.Place = Place;
		Creeps.Face(-Side);
		LeaveAtOnce(0, 0);
		return true;
	}

	bool FClassicGhoul::MayDig() const
	{
		constexpr float TooNear = 200.0f;
		return std::ranges::none_of(World.Listed(), [this](FClassicActor* const Each)
		{
			const FClassicCharacter* const Fights = Each->AsCharacter();
			const FClassicFoe* const Foe = Fights != nullptr ? Fights->AsFoe() : nullptr;
			if (Foe == nullptr) { return false; }
			const bool bCounts = Foe->Kind() == ClassicFoeKinds::Odette || Foe->Kind() == ClassicFoeKinds::Creeps
				|| (Foe->Kind() == ClassicFoeKinds::GhoulDog && static_cast<const FClassicGhoul*>(Foe)->DigsIn());
			return bCounts && OffTo(Foe->Place[0]) <= TooNear;
		});
	}

	bool FClassicGhoul::RunAtHer()
	{
		enum : uint8 { FacesHer, Runs, Waits, DigsAtLast };
		static constexpr uint8 Moves[]{Turns, Goes, IdlesOn, DigsItselfIn};
		constexpr int32 NoWaitOnceIn = 5, DigsOnceIn = 8;
		TurnsToHer(FacesHer);
		if (Part() == Runs)
		{
			if (Begins())
			{
				Hold(0);
				if (Her() != nullptr && 0.0f < SideOf(HerX()) * Side) { Hold(Strikes); }
				HoldToo(WayAhead());
				const int32 Drawn = Draw();
				Until = Presses(Strikes) ? Drawn % 16 * 10 + 30 : Drawn % 61 * 10 + 60;
			}
			if (Until == 0) { Hold(0); }
			else { --Until; }
		}
		if (Part() == Waits && Begins() && Draw() % NoWaitOnceIn == 0) { return true; }
		if (Part() == DigsAtLast && Begins() && (!bHasAim || Draw() % DigsOnceIn != 0 || !MayDig())) { return true; }
		return Row(Moves);
	}

	float FClassicGhoul::XNear(int32 Least, int32 Most, bool bBeyond)
	{
		const float Off = static_cast<float>(Draw() % (Most - Least) + Least) * SideOf(HerX());
		return HerX() + (bBeyond ? Off : -Off);
	}

	void FClassicGhoul::LetsGoOfPast()
	{
		LetGoOf((Place[0] < Goal[0] ? GoesLeft : 0u) | (Goal[0] < Place[0] ? GoesRight : 0u) | (Place[1] < Goal[1] ? GoesUp : 0u)
			| (Goal[1] < Place[1] ? GoesDown : 0u));
	}

	bool FClassicGhoul::StaysAbout(int32 Least, int32 More)
	{
		constexpr uint8 First = 3, Last = 4;
		if (Part() == First && Begins()) { Until = Draw() % More + Least; }
		if (Part() != First && Part() != Last) { return false; }
		if (Until == 0) { return true; }
		--Until;
		return false;
	}

	bool FClassicGhoul::FlyAtHer(bool bAtHer, bool bPast)
	{
		enum : uint8 { FindsPlace, TurnsThere, FliesThere };
		static constexpr uint8 Moves[]{IdlesOn, Turns, Goes, IdlesOn, IdlesOn};
		if (bAtHer && !bPast && bSheIsFirm) { return true; }
		if (Part() == FindsPlace)
		{
			if (!bAtHer && !bGoesForHer && OdetteThere.expired())
			{
				for (FClassicActor* const Each : World.Listed())
				{
					FClassicCharacter* const Fights = Each->AsCharacter();
					const FClassicFoe* const Foe = Fights != nullptr ? Fights->AsFoe() : nullptr;
					if (Foe == nullptr || Foe->Kind() != ClassicFoeKinds::Odette) { continue; }
					Odette = Fights;
					OdetteThere = Foe->Presence();
				}
			}
			bGoesForHer = bGoesForHer || bAtHer || OdetteThere.expired();
			FClassicCharacter* const Whom = bGoesForHer ? Her() : Odette;
			const FPoint Middle = Whom != nullptr ? Whom->Middle() : FPoint{};
			if (bPast) { Goal[0] = XNear(300, 450, false); }
			else
			{
				constexpr float Radian = 0.017453292f, Higher = 50.0f;
				const float Way = static_cast<float>(Draw() % 360) * Radian;
				const float Across = static_cast<float>(Draw() % 200 + 200), Up = static_cast<float>(Draw() % 100 + 100);
				Goal = {Middle[0] + Across * Cosf(Way), Middle[1] - Up * Sinf(Way) - Higher};
			}
			if (bPast) { Goal[1] = Between(-50.0f, 50.0f) + Middle[1]; }
			HoldToo(WaysToGoal());
			Enter(TurnsThere);
		}
		if (Part() == TurnsThere || Part() == FliesThere)
		{
			LetsGoOfPast();
			if (Part() == FliesThere)
			{
				if (Begins()) { Until = Draw() % 61 + 120; }
				if (Until <= Steps()) { LetGoOf(AnyWay | GoesUp | GoesDown); }
			}
		}
		return StaysAbout(20, 20) || Row(Moves);
	}

	bool FClassicGhoul::SwimAtHer(bool bPast)
	{
		enum : uint8 { FindsPlace, TurnsThere, SwimsThere };
		static constexpr uint8 Moves[]{IdlesOn, Turns, Goes, IdlesOn, IdlesOn};
		if (!bPast && bSheIsFirm) { return true; }
		if (Part() == FindsPlace)
		{
			const float Middle = Her() != nullptr ? Her()->Middle()[1] : 0.0f;
			const float Off = bPast ? 50.0f : 70.0f;
			Goal[0] = bPast ? XNear(300, 450, false) : XNear(200, 400, true);
			Goal[1] = Between(-Off, Off) + Middle;
			Enter(TurnsThere);
		}
		if (Part() == TurnsThere && Begins()) { Press(WayTo(Goal[0])); }
		if (Part() == SwimsThere)
		{
			constexpr uint32 UpOrDown = GoesUp | GoesDown;
			if (Begins())
			{
				HoldToo(WaysToGoal());
				if (Place[1] <= Goal[1]) { bHasAim = true; }
			}
			LetsGoOfPast();
			// It swims in waves: once as high as its goal, and not yet there, on to one lower or higher.
			if (!Presses(UpOrDown) && Presses(AnyWay))
			{
				Goal[1] += Between(50.0f, 100.0f) * (bHasAim ? -1.0f : 1.0f);
				bHasAim = !bHasAim;
				HoldToo(WaysToGoal() & UpOrDown);
			}
		}
		return StaysAbout(30, 30) || Row(Moves);
	}

	std::unique_ptr<FClassicFoe> MakeClassicGhoul(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind, int32 Variant)
	{
		return std::make_unique<FClassicGhoul>(World, Flags, static_cast<uint8>(Kind - ClassicFoeKinds::GhoulDog), Variant);
	}
}
