#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** The goblin, the stronger one, and the knife each of them throws. */
		enum EGoblin : uint8 { Plain, Stronger, PlainKnife, StrongerKnife };
		/** Of the knives: thrown at her, let fall as its goblin falls, and struck away. */
		enum EKnifeState : uint8 { Thrown = 0xF, Dropped = 0x10, StruckAway = 0x11 };

		std::unique_ptr<FClassicFoe> MakeKnife(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, uint8 Variant, uint8 State,
			const FClassicActor::FPoint& Beside);
	}

	/**
	 * A goblin: it idles about, walks to a place near her, stabs, or throws a knife at her and is glad of it; thrown down it
	 * lets its knife fall.
	 */
	class FClassicGoblin final : public FClassicFoe
	{
	public:
		FClassicGoblin(FClassicWorld& World, const FClassicFlags& Flags, uint8 InVariant)
			: FClassicFoe(World, Flags, Goblins[InVariant]), Variant(InVariant)
		{
			constexpr uint8 LayerOverGround = 4;
			// Its art looks left.
			bOtherWay = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetState(Lands);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { Idles, WalksUp, Stabs, Throws };
		enum EMove : uint8 { Stands = 4, Gloats, Turns, Walks, Lands = 9, Stab, ThrowsKnife, Staggers, IsBlown, Falls };
		enum EShows : int16
		{
			Idle = 0x00, IdleOther = 0x01, IdleRunning = 0x02, IdleBoth = 0x03, Glad = 0x04, SetsOff = 0x05, Walking = 0x06, Stops = 0x07,
			TurnsRound = 0x08, Descends = 0x09, Landing = 0x0A, Reels = 0x0B, StabsOut = 0x0C, ThrowsOut = 0x0D, BlownOff = 0x0E,
			BlownDead = 0x0F, BlownFlies = 0x10, BlownLands = 0x11, BlownLies = 0x12, GetsUp = 0x13, Lies = 0x16, LiesOn = 0x17,
			FallsBack = 0x18, FallsDead = 0x19, IsFrozen = 0x1D,
		};

		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override;
		void ShowsFrozen() override { Play(IsFrozen); }
		int32 Shown(int32 Animation) const override;

		bool WalksNear();
		bool Goes();
		bool StabsHer();
		bool ThrowsAtHer();
		bool IsStaggered();
		bool IsThrownDown();
		bool Topples();
		/** Down from the part given on: it lies, and dies or gets up again. */
		bool LiesFrom(uint8 Down);
		/** Its knife let fall beside it as it is thrown. */
		void LetsKnifeFall(int32 AtKey);
		uint8 OwnKnife() const { return Variant == Stronger ? StrongerKnife : PlainKnife; }

		uint8 Variant;
	};

	bool FClassicGoblin::Carry(uint8 Number)
	{
		switch (Number)
		{
			case Idles:
			{
				static constexpr uint8 Moves[]{Turns, Stands, Stands, Stands, Stands, Gloats};
				TurnsToHer(0);
				// It idles in other ways by what it presses as each part begins, and at last is glad only by chance.
				if (Part() == 2 && Begins() && (Draw() & 1) == 0) { Hold(Runs); }
				if (Part() == 3 && Begins() && Presses(Runs) && (Draw() & 1) == 0) { HoldToo(Strikes); }
				if (Part() == 4 && Begins() && (Draw() & 1) == 0) { HoldToo(Strikes); }
				if (Part() == 5 && Begins() && (Presses(Runs | Strikes) || (Draw() & 1) != 0)) { return true; }
				return Row(Moves);
			}
			case WalksUp: return WalksNear();
			case Stabs:
			{
				static constexpr uint8 Moves[]{Turns, Stab, Stands};
				TurnsToHer(0);
				return Row(Moves);
			}
			case Throws:
			{
				static constexpr uint8 Moves[]{Turns, ThrowsKnife, Gloats};
				TurnsToHer(0);
				return Row(Moves);
			}
			case Stands:
			case Gloats:
			{
				bool bOver = false;
				if (!BeatBegins()) { bOver = AnimationOver(); }
				else if (Number == Gloats) { Restart(Glad); }
				else { Restart(Presses(Runs) ? (Presses(Strikes) ? IdleBoth : IdleRunning) : Presses(Strikes) ? IdleOther : Idle); }
				MoveBy(GoblinMoves);
				return bOver;
			}
			case Turns:
				MoveBy(GoblinMoves);
				return TurnsAbout(TurnsRound);
			case Walks: return Goes();
			case Lands:
			{
				static constexpr std::array<int16, 4> Comes{Idle, Idle, Descends, Landing};
				enum : uint8 { Falls = 2 };
				if (Beat() == 0 && BeatBegins()) { EnterBeat(Falls); }
				const bool bOver = Blown(Comes);
				MoveBy(GoblinMoves);
				return bOver;
			}
			case Stab: return StabsHer();
			case ThrowsKnife: return ThrowsAtHer();
			case Staggers: return IsStaggered();
			case IsBlown: return IsThrownDown();
			case Falls: return Topples();
			default: return false;
		}
	}

	bool FClassicGoblin::WalksNear()
	{
		static constexpr uint8 Moves[]{Turns, Walks, Turns, Stands};
		constexpr int32 AndUpTo = 100, GoesFor = 0xB3;
		constexpr float Off = 50.0f;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins())
			{
				const float More = static_cast<float>(Draw() % AndUpTo) + Off;
				Goal[0] = static_cast<float>((Draw() & 1) * 2 - 1) * More + HerX();
				Hold(WayAhead());
			}
			if (!IsAhead(Goal[0]) || GoesFor < Steps()) { Hold(0); }
		}
		TurnsToHer(2);
		return Row(Moves);
	}

	bool FClassicGoblin::Goes()
	{
		enum : uint8 { SetsOut, IsOff, Halts };
		bGrips = true;
		if (Beat() == SetsOut)
		{
			if (BeatBegins()) { Play(SetsOff); }
			else if (AnimationOver()) { EnterBeat(IsOff); }
		}
		if (Beat() == IsOff)
		{
			if (BeatBegins()) { Play(Walking); }
			else if (Presses(AnyWay)) { GoBy(GoblinMoves); }
			else { EnterBeat(Halts); }
		}
		bool bOver = false;
		if (Beat() == Halts)
		{
			if (BeatBegins()) { Play(Stops); }
			else { bOver = AnimationOver(); }
		}
		MoveBy(GoblinMoves);
		return bOver;
	}

	bool FClassicGoblin::StabsHer()
	{
		constexpr int32 Lunges = 7;
		constexpr float Lunge = 5.0f;
		StrikeWith(GoblinBlows[Variant == Stronger ? 2 : 0]);
		const bool bOver = PlaysOut({StabsOut});
		if (KeyBegins(Lunges)) { Push(Lunge, Lunge); }
		MoveBy(GoblinMoves);
		return bOver;
	}

	bool FClassicGoblin::ThrowsAtHer()
	{
		constexpr int32 LetsGo = 9;
		const bool bOver = PlaysOut({ThrowsOut});
		if (Beat() == 0 && KeyBegins(LetsGo)) { World.Add(MakeKnife(World, Flags, *this, OwnKnife(), Thrown, {90.0f, -75.0f})); }
		MoveBy(GoblinMoves);
		return bOver;
	}

	bool FClassicGoblin::IsStaggered()
	{
		const bool bOver = PlaysOut({Reels});
		if (Beat() == 0 && BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(0.7f, 0.0f, true, true, {0.2f, 0.0f});
		}
		MoveBy(GoblinMoves);
		return bOver;
	}

	void FClassicGoblin::LetsKnifeFall(int32 AtKey)
	{
		if (KeyBegins(AtKey)) { World.Add(MakeKnife(World, Flags, *this, OwnKnife(), Dropped, {0.0f, -90.0f})); }
	}

	bool FClassicGoblin::IsThrownDown()
	{
		static constexpr std::array<int16, 4> Thrown{BlownOff, BlownFlies, BlownFlies, BlownLands};
		enum : uint8 { Lying = 4, LiesDown };
		constexpr int32 KnifeFalls = 1;
		Press(KeepsFlying);
		if (Beat() == 0)
		{
			if (!BeatBegins()) { LetsKnifeFall(KnifeFalls); }
			else
			{
				FaceStriker();
				ThrowByBlow(0.75f, 0.5f, false, true, {0.1f, 0.3f});
			}
		}
		if (Beat() < Lying && Blown(Thrown)) { EnterBeat(Lying); }
		if (Beat() == Lying)
		{
			if (BeatBegins()) { Play(BlownLies); }
			if (AnimationOver()) { EnterBeat(LiesDown); }
		}
		const bool bOver = LiesFrom(LiesDown);
		MoveBy(GoblinMoves);
		return bOver;
	}

	bool FClassicGoblin::Topples()
	{
		enum : uint8 { Falling, LiesDown };
		constexpr int32 KnifeFalls = 4;
		if (Beat() == Falling)
		{
			if (!BeatBegins()) { LetsKnifeFall(KnifeFalls); }
			else
			{
				FaceStriker();
				ThrowByBlow(0.7f, 1.0f, true, true, {0.2f, 0.0f});
				Play(FallsBack);
			}
			if (AnimationOver()) { EnterBeat(LiesDown); }
		}
		const bool bOver = LiesFrom(LiesDown);
		MoveBy(GoblinMoves);
		return bOver;
	}

	bool FClassicGoblin::LiesFrom(uint8 Down)
	{
		constexpr int32 RisesWithin = 30;
		if (Beat() == Down)
		{
			if (BeatBegins()) { Play(Lies); }
			if (AnimationOver()) { EnterBeat(static_cast<uint8>(Down + 1)); }
		}
		if (Beat() == Down + 1)
		{
			if (BeatBegins()) { Play(LiesOn); }
			else if (IsDead())
			{
				const int32 Phozons = Variant == Stronger ? 2 : 1;
				Leave(Phozons, Phozons);
			}
			// The longer it lies the likelier it gets up.
			else if (Draw() % RisesWithin <= BeatSteps()) { EnterBeat(static_cast<uint8>(Down + 2)); }
		}
		if (Beat() != Down + 2) { return false; }
		if (BeatBegins()) { Play(GetsUp); }
		return AnimationOver();
	}

	void FClassicGoblin::Choose()
	{
		constexpr float NearBy = 300.0f, NotFar = 700.0f;
		Range = IsWithin(NearBy, NearBy) ? IsNear : IsWithin(NotFar, NotFar) ? IsMiddling : IsFar;
		NextPlan();
	}

	void FClassicGoblin::Struck(FClassicCharacter* By)
	{
		constexpr int16 Hard = 10;
		const FClassicSkill* With = BlowTaken();
		const bool bLight = With == nullptr || ((With->Ways & FClassicSkill::Throws) == 0 && With->Rate < Hard);
		Hurt(By, Staggers, bLight ? Falls : IsBlown);
	}

	int32 FClassicGoblin::Shown(int32 Index) const
	{
		if (!IsDead()) { return Index; }
		return Index == FallsBack ? FallsDead : Index == BlownOff ? BlownDead : Index;
	}

	/** A goblin's knife: thrown at her it flies on and falls, let fall it tumbles away; struck, it flies off at the goblins. */
	class FClassicGoblinKnife final : public FClassicFoe
	{
	public:
		FClassicGoblinKnife(FClassicWorld& World, const FClassicFlags& Flags, uint8 InVariant)
			: FClassicFoe(World, Flags, ItsKind), Variant(InVariant)
		{
			constexpr uint8 LayerOfKnives = 6;
			bOtherWay = true;
			bLeavesArea = bHidesLife = true;
			SetState(Thrown);
			SetLayer(LayerOfKnives);
		}

	private:
		enum EShows : int16 { Flies = 0x1B, Lands = 0x1C };
		/** A blow on it always sounds the same. */
		static constexpr int16 SoundsStruck = 0xFC;
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Goblin, {100, 100, 10, 60, 13, 0, false, SoundsStruck}, {"GOBLIN.MBS", "GOBLIN.FTX"}};

		bool Carry(uint8 Number) override;
		void Choose() override { SetState(Thrown); }
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter&) override { bGone = true; }

		uint8 Variant;
		/** How far it turns in a step as it tumbles. */
		float Spin = 0.0f;
	};

	bool FClassicGoblinKnife::Carry(uint8 Number)
	{
		enum : uint8 { Flying, Landed };
		constexpr float MostFall = 100.0f;
		if (Owner == nullptr || Owner->bGone)
		{
			bGone = true;
			return true;
		}
		Stance.bPassesThrough = true;
		StrikeWith(GoblinBlows[Variant == StrongerKnife ? 3 : 1]);
		if (Beat() == Flying)
		{
			float Gravity = 0.0f;
			if (Number == StruckAway)
			{
				constexpr float Falls = 0.5f;
				if (BeatBegins())
				{
					Push(static_cast<float>(Draw() % 50) * 0.1f + 10.0f);
					Lift(-5.0f - static_cast<float>(Draw() % 30) * 0.1f);
					Play(Flies);
					Turn = 0.0f;
				}
				Gravity = Falls;
			}
			else if (Number == Dropped)
			{
				constexpr float Falls = 0.15f, Degree = std::numbers::pi_v<float> / 180.0f;
				if (BeatBegins())
				{
					Push(static_cast<float>(Draw() % 20) * 0.1f - 1.0f);
					Lift(-5.5f - static_cast<float>(Draw() % 30) * 0.1f);
					Play(Flies);
					Spin = static_cast<float>(Draw() % 10 + 20) * Degree;
				}
				// Rising, nothing meets it.
				if (Speed[1] < 0.0f) { Stance.bUntouched = true; }
				Turn = Spin * static_cast<float>(BeatSteps());
				Gravity = Falls;
			}
			else
			{
				constexpr float Goes = 10.0f, Slows = 0.075f;
				if (BeatBegins())
				{
					Play(Flies);
					Push(Goes);
				}
				Slow(Slows, 0.0f);
				Gravity = Slows;
			}
			if (Fall(Gravity, MostFall)) { EnterBeat(Landed); }
		}
		if (Beat() != Landed) { return false; }
		if (BeatBegins())
		{
			Rest();
			Turn = 0.0f;
			Play(Lands);
		}
		if (AnimationOver()) { bGone = true; }
		return false;
	}

	void FClassicGoblinKnife::Struck(FClassicCharacter* By)
	{
		if (By == nullptr)
		{
			bGone = true;
			return;
		}
		Face(By->Side);
		bStands = false;
		// Struck away it strikes the goblins, and nobody strikes it again.
		SetMeets(FoesBody, 0);
		Rest();
		SetState(StruckAway);
	}

	namespace
	{
		std::unique_ptr<FClassicFoe> MakeKnife(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, uint8 Variant, uint8 State,
			const FClassicActor::FPoint& Beside)
		{
			auto Made = std::make_unique<FClassicGoblinKnife>(World, Flags, Variant);
			Made->Owner = &By;
			Made->Face(By.Side);
			Made->Place = {By.Side * Beside[0] + By.Place[0], Beside[1] + By.Place[1]};
			Made->SetState(State);
			return Made;
		}
	}

	std::unique_ptr<FClassicFoe> MakeClassicGoblin(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		if (Variant == PlainKnife || Variant == StrongerKnife) { return std::make_unique<FClassicGoblinKnife>(World, Flags, static_cast<uint8>(Variant)); }
		return std::make_unique<FClassicGoblin>(World, Flags, static_cast<uint8>(Variant == Stronger ? Stronger : Plain));
	}
}
