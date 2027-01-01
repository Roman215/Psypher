#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr std::array<float, 4> IconShade{0.0f, 1.0f, 1.0f, 1.0f};
	}

	/** A bee: it comes out of its hive, goes for her, back to the hive, and flies off; without a hive it dies. */
	class FClassicBee final : public FClassicFoe
	{
	public:
		FClassicBee(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Bees[1])
		{
			constexpr uint8 LayerOverAll = 5;
			SetAnimation(Rises);
			SetState(ComesOut);
			bLeavesArea = bHidesLife = true;
			SetLayer(LayerOverAll);
			ShadeIcon(IconShade);
		}

	private:
		enum EState : uint8 { ComesOut = 1, GoesForHer = 4, GoesHome, FliesOff, Dies };
		/** Its first four by how far its heading is from straight up. */
		enum EShows : int16 { Rises, Climbs, Sinks, Dives, Appears, Falls, IsFrozen = 0x1B };
		static constexpr int32 AimsEvery = 20;

		EComes ComesBy() const override { return EComes::FromAbove; }
		const FClassicLeavings* Leavings() const override { return nullptr; }
		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter* By) override
		{
			if (Ailment(EClassicAilment::Freeze) < 1) { SetState(Dies); }
			else { LoseLife(By, Dies); }
		}
		void HasMet(FClassicCharacter&) override { SetState(Dies); }
		void ShowsFrozen() override { Play(IsFrozen); }

		/** Its hive while there is one: the nearest, until that one goes. */
		bool HasHive();
		void ComeOut();
		/** Each true once over. */
		bool GoForHer();
		bool GoHome();
		void FlyOff();
		void Die();

		FPoint WayToGoal() const { return {Goal[0] - Place[0], Goal[1] - Place[1]}; }
		/** The way to its goal, gone the faster the longer it has been under way. */
		FPoint Hastening() const;
		/** Faster that way, up or down by so much more, and turned to it. */
		void FlyTo(const FPoint& Way, float SteeperBy);

		const FClassicFoe* Hive = nullptr;
		std::weak_ptr<const void> HiveThere;
		/** Where it heads: 0 straight up, to the right over 0. */
		float Heading = 0.0f;
	};

	bool FClassicBee::HasHive()
	{
		if (!HiveThere.expired()) { return true; }
		Hive = nullptr;
		float Nearest = std::numeric_limits<float>::max();
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Each = Actor->AsCharacter();
			const FClassicFoe* Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe == nullptr || Foe->bGone || Foe->Kind() != ClassicFoeKinds::Beehive) { continue; }
			const float Off = OffTo(Foe->Place[0]);
			if (Nearest <= Off) { continue; }
			Nearest = Off;
			Hive = Foe;
		}
		if (Hive == nullptr) { return false; }
		HiveThere = Hive->Presence();
		return true;
	}

	void FClassicBee::Do()
	{
		StrikeWith(BeeSting[0]);
		Stance.bPassesThrough = true;
		bNear = HasHive() || State() == Dies;
		if (!bNear) { return SetState(Dies); }
		switch (State())
		{
			case ComesOut: return ComeOut();
			case GoesForHer:
				if (GoForHer()) { SetState(GoesHome); }
				return;
			case GoesHome:
				if (GoHome()) { SetState(FliesOff); }
				return;
			case FliesOff: return FlyOff();
			case Dies: return Die();
			default: return;
		}
	}

	void FClassicBee::ComeOut()
	{
		constexpr float Slows = 0.5f, SlowsAloftBy = 0.4f;
		if (Begins()) { return Play(Appears); }
		Slow(Slows);
		Hover(SlowsAloftBy);
		if (AnimationOver()) { SetState(GoesForHer); }
	}

	bool FClassicBee::GoForHer()
	{
		constexpr int32 GathersFor = 300, Spread = 200;
		if (BeatSteps() % AimsEvery == 0)
		{
			const FPoint At = Her() != nullptr ? Her()->Middle() : FPoint{};
			Goal = {At[0], static_cast<float>(Draw() % (Spread * 2 + 1) - Spread) + At[1]};
			// Past her it does not turn back.
			if (SideOf(Goal[0]) * Side < 0.0f) { return true; }
		}
		const bool bAtOnce = GathersFor <= BeatSteps();
		FlyTo(bAtOnce ? WayToGoal() : Hastening(), 1.0f);
		return bAtOnce;
	}

	bool FClassicBee::GoHome()
	{
		constexpr int32 Spread = 160;
		constexpr float UnderIt = 80.0f, IsThereWithin = 60.0f, Steeper = 2.0f;
		if (BeatSteps() % AimsEvery == 0)
		{
			Goal = {Hive->Place[0], static_cast<float>(Draw() % (Spread * 2 + 1) - Spread) + Hive->Place[1] + UnderIt};
		}
		const FPoint Way = WayToGoal();
		const bool bThere = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]) <= IsThereWithin;
		FlyTo(bThere ? Way : Hastening(), Steeper);
		return bThere;
	}

	void FClassicBee::FlyOff()
	{
		constexpr float FarUp = 1000.0f, Steeper = 2.0f;
		Stance.bUntouched = true;
		if (BeatSteps() % AimsEvery == 0) { Goal = {Place[0], Place[1] - FarUp}; }
		FlyTo(IsOutOfSight() ? WayToGoal() : Hastening(), Steeper);
		if (IsOutOfSight()) { bGone = true; }
	}

	void FClassicBee::Die()
	{
		if (BeatBegins()) { return Play(Falls); }
		Slow(1.0f);
		Hover(1.0f);
		if (AnimationOver()) { bGone = true; }
	}

	FClassicActor::FPoint FClassicBee::Hastening() const
	{
		constexpr float NoLength = 1.1920929e-07f;
		const FPoint Way = WayToGoal();
		const float Off = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		if (Off < NoLength) { return {}; }
		const float Share = static_cast<float>(BeatSteps()) * 0.1f / 60.0f / Off;
		return {Way[0] * Share, Way[1] * Share};
	}

	void FClassicBee::FlyTo(const FPoint& Way, float SteeperBy)
	{
		constexpr float Fastest = 3.0f, Degree = 0.017453292f, TurnsBy = 0.08726646f;
		constexpr float Quarter = std::numbers::pi_v<float> / 4.0f;
		Push(std::fabs(Way[0]), Fastest);
		Lift(Way[1] * SteeperBy, Fastest);
		Heading = TurnedTo(Heading, Atan2f(Way[0], -Way[1]), TurnsBy, Degree);

		const float Towards = Heading < 0.0f ? -1.0f : 1.0f, Off = Towards * Heading;
		const int32 Shows = Off < Quarter ? Rises : Off < Quarter * 2.0f ? Climbs : Off < Quarter * 3.0f ? Sinks : Dives;
		if (Side == Towards && Animation() == Shows) { return; }
		Face(Towards);
		Restart(Shows);
	}

	/**
	 * A beehive: it hangs where it came, lets a bee out now and then while she is near, and often one more as it is struck;
	 * the less is left of it, the more it is torn. One of them has no bees and looks the same to its end.
	 */
	class FClassicBeehive final : public FClassicFoe
	{
	public:
		FClassicBeehive(FClassicWorld& World, const FClassicFlags& Flags, bool bInEmpty)
			: FClassicFoe(World, Flags, Bees[0]), bEmpty(bInEmpty)
		{
			constexpr uint8 LayerOverGround = 3;
			// Its art looks left.
			bOtherWay = true;
			SetLayer(LayerOverGround);
			ShadeIcon(IconShade);
		}

	private:
		enum EPlan : uint8 { Hangs, Reels };
		enum ELook : uint8 { IsWhole, IsDented, IsTorn };
		enum EShows : int16
		{
			Whole = 0x06, StruckWhole = 0x0C, NewlyDented = 0x0D, Dented = 0x0E, StruckDented = 0x11, NewlyTorn = 0x12, Torn = 0x13,
			StruckTorn = 0x19, FallsApart = 0x1A, IsFrozen = 0x1C,
		};

		EComes ComesBy() const override { return EComes::FromHigher; }
		void Choose() override { SetState(Hangs); }
		bool Carry(uint8 Number) override
		{
			Stance.bHeavy = true;
			return Number == Hangs ? Hang() : Number == Reels && Reel();
		}
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(static_cast<int32>(IsFrozen) + static_cast<int32>(Look)); }

		bool Hang();
		bool Reel();
		/** What it shows as it is struck, by how torn it is and was. */
		int32 ShowsStruck() const;
		int32 NextWait() { return Draw() % 30 + 150; }
		void LetBeeOut(bool bAtHer);

		bool bEmpty;
		ELook Look = IsWhole;
		ELook LookBefore = IsWhole;
		/** The steps until it lets a bee out, and how many times in one more it does as it is struck. */
		int32 UntilBee = 0;
		int32 Swarms = 0;
	};

	bool FClassicBeehive::Hang()
	{
		constexpr float NearBy = 300.0f;
		Stance.bPassesThrough = true;
		bool bOver = false;
		if (!BeatBegins()) { bOver = AnimationOver(); }
		else
		{
			struct FManner { int16 First; int32 Ways, Swarms; };
			static constexpr std::array<FManner, 3> Manners{{{Whole, 5, 1}, {Dented, 2, 2}, {Torn, 5, 1}}};
			if (bEmpty) { Restart(Whole); }
			else
			{
				const FManner& How = Manners[Look];
				Swarms = How.Swarms;
				Restart(How.First + Draw() % How.Ways);
			}
			if (UntilBee == 0) { UntilBee = NextWait(); }
		}
		if (bEmpty) { return bOver; }
		if (UntilBee != 0) { --UntilBee; }
		else
		{
			if (IsWithin(NearBy, NearBy)) { LetBeeOut(true); }
			UntilBee = NextWait();
		}
		return bOver;
	}

	int32 FClassicBeehive::ShowsStruck() const
	{
		if (IsDead()) { return FallsApart; }
		switch (Look)
		{
			case IsTorn: return LookBefore == IsTorn ? StruckTorn : NewlyTorn;
			case IsDented: return LookBefore == IsDented ? StruckDented : NewlyDented;
			default: return StruckWhole;
		}
	}

	bool FClassicBeehive::Reel()
	{
		if (!BeatBegins())
		{
			constexpr int32 Phozons = 2;
			if (!AnimationOver()) { return false; }
			if (!IsDead()) { return true; }
			LetPhozonsGo(Phozons, Phozons, Place);
			bGone = true;
			return false;
		}
		FaceStriker();
		Restart(ShowsStruck());
		if (Swarms != 0 && Draw() % (Swarms + 1) != 0) { LetBeeOut(false); }
		return false;
	}

	void FClassicBeehive::LetBeeOut(bool bAtHer)
	{
		auto Bee = std::make_unique<FClassicBee>(World, Flags);
		const float Across = static_cast<float>(Draw() % 101 - 50), Down = static_cast<float>(Draw() % 101 + 30);
		Bee->Face(Side);
		Bee->Place = {Side * Across + Place[0], Down + Place[1]};
		if (bAtHer) { Bee->Face(Bee->SideOf(HerX())); }
		const float Back = (static_cast<float>(Draw() % 801) - 400.0f) / 100.0f + 10.0f;
		Bee->Throw(-Back, (static_cast<float>(Draw() % 1201) - 600.0f) / 100.0f - 2.0f);
		World.Add(std::move(Bee));
	}

	void FClassicBeehive::Struck(FClassicCharacter* By)
	{
		constexpr float DentedUnder = 0.6f, TornUnder = 0.3f;
		Hurt(By, Reels, Reels);
		if (bEmpty) { return; }
		const float Left = ShareOfLife();
		LookBefore = std::exchange(Look, DentedUnder <= Left ? IsWhole : TornUnder <= Left ? IsDented : IsTorn);
	}

	std::unique_ptr<FClassicFoe> MakeClassicBeehive(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicBeehive>(World, Flags, Variant == 1);
	}

	std::unique_ptr<FClassicFoe> MakeClassicBee(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicBee>(World, Flags);
	}
}
