#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Pi = std::numbers::pi_v<float>, Quarter = Pi / 2.0f, Degree = 0.017453292f;
		constexpr float Degrees(float Many) { return Pi * (Many / 180.0f); }
		/** How high over whoever stands somewhere it looks. */
		constexpr float AtHer = -50.0f;
	}

	/** The fire a gargoyle spits: it flies on until it meets somebody or is met, or dies out. */
	class FClassicGargoyleFire final : public FClassicFoe
	{
	public:
		FClassicGargoyleFire(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, ItsKind)
		{
			constexpr uint8 LayerOfFire = 5;
			bOtherWay = bNoShadow = bLeavesArea = bHidesLife = true;
			SetLayer(LayerOfFire);
			SetState(Burns);
		}

		enum EState : uint8 { Burns = 4 };

	private:
		enum EShows : int16 { Burning = 0x14, Bursting = 0x15 };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Gargoyle, {100, 100, 10, 60, 13, 0}, {"GARGOYLE.MBS", "GARGOYLE.FTX"}};

		bool Carry(uint8) override;
		void Choose() override {}
		void Struck(FClassicCharacter*) override { bHasMet = true; }
		void HasMet(FClassicCharacter&) override { bHasMet = true; }

		bool bHasMet = false;
	};

	bool FClassicGargoyleFire::Carry(uint8)
	{
		enum : uint8 { Flies, Bursts };
		constexpr int32 BurnsFor = 180;
		constexpr float Fades = 0.1f;
		Stance.bPassesThrough = bGroundless = true;
		if (Beat() == Flies)
		{
			if (BeatBegins()) { Restart(Burning); }
			if (bHasMet) { EnterBeat(Bursts); }
			else if (BurnsFor <= BeatSteps())
			{
				Stance.bUntouched = true;
				if (FadeAway(Fades)) { bGone = true; }
			}
		}
		if (Beat() == Bursts)
		{
			Stance.bUntouched = true;
			if (BeatBegins())
			{
				Restart(Bursting);
				Rest();
			}
			if (AnimationOver()) { bGone = true; }
		}
		StrikeWith(GargoyleFire[0]);
		return false;
	}

	/**
	 * A gargoyle: it perches until she comes before it, then flies to one place after another beside her, turns to her at each
	 * and spits its fire.
	 */
	class FClassicGargoyle final : public FClassicFoe
	{
	public:
		enum EVariant : uint8 { Either, Upright, Crouched, IsUpAlready, ItsFire };

		FClassicGargoyle(FClassicWorld& World, const FClassicFlags& Flags, uint8 InVariant) : FClassicFoe(World, Flags, Gargoyles[0]), Variant(InVariant)
		{
			constexpr uint8 LayerOverGround = 4;
			// Its art looks left.
			bOtherWay = true;
			Press(SlowsAloft);
			SetMeets(PlayersBody, FoesBody);
			SetLayer(LayerOverGround);
			SetState(Perches);
			if (Variant != IsUpAlready) { return; }
			LooksDown();
			Choose();
		}

	private:
		enum EPlan : uint8 { FliesAbout, Perches };
		enum EMove : uint8 { Flies = 2, SpitsFire, IsStruck = 5 };
		enum EShows : int16
		{
			Upstanding = 0x00, Crouching = 0x01, Leaving = 0x02, LeavingCrouched = 0x03, FlyingLevel = 0x04, FlyingUp = 0x0C,
			LastFlying = 0x0D, Dying = 0x0E, IsFrozen = 0x0F, FireLevel = 0x11, FireAside = 0x12, FireUp = 0x13,
		};

		EComes ComesBy() const override { return EComes::FromAbove; }
		void Reflect() override
		{
			// Its body strikes nobody; only its fire does.
			bNear = Stance.bHarmless = true;
			bFloats = bIsUp;
		}
		bool Carry(uint8 Number) override;
		void Choose() override { SetState(FliesAbout); }
		void Struck(FClassicCharacter* By) override { Hurt(By, IsStruck, IsStruck); }
		void ShowsFrozen() override { Play(IsFrozen); }

		bool FliesAboutHer();
		bool PerchesThere();
		bool FliesOn();
		bool SpitsAtHer();
		bool IsHit();
		/** It is drawn by its heading: turned to that side, and its wings at once as far in their beat as before. */
		bool HoldsWings();
		/** Looking down before it, as it is after its fire. */
		void LooksDown() { Heading = Side * Degrees(-50.0f) + Quarter; }
		void HeadsTo(const FPoint& Way) { Heading = TurnedTo(Heading, -Atan2f(-Way[1], Way[0]), 4.0f * Degree, Degree); }

		uint8 Variant;
		/** The ground does not draw it to itself. */
		bool bIsUp = false;
		/** Where it flies, an angle from the right; and until which step it goes to its goal. */
		float Heading = 0.0f;
		int32 GoesUntil = 0;
	};

	bool FClassicGargoyle::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FliesAbout: return FliesAboutHer();
			case Perches: return PerchesThere();
			case Flies: return FliesOn();
			case SpitsFire: return SpitsAtHer();
			case IsStruck: return IsHit();
			default: return false;
		}
	}

	bool FClassicGargoyle::FliesAboutHer()
	{
		static constexpr uint8 Moves[]{Flies, SpitsFire};
		static constexpr FZone Beside{200.0f, -180.0f, 700.0f, 50.0f};
		constexpr float OverGround = 100.0f, LowerFrom = 200.0f, Within = 1.0f, Mouth = -130.0f, Before = Pi / 4.0f;
		constexpr int32 TurnsFor = 60;
		constexpr uint32 Ways = AnyWay | GoesUp | GoesDown;
		if (Her() == nullptr) { return true; }
		if (Part() == 0)
		{
			if (Begins())
			{
				GoesUntil = Draw() % 13 * 10 + 240;
				const bool bBeyondHer = (Draw() & 7) == 0;
				const FPoint About = NearGround(Her()->Place, Her()->Ground, LowerFrom, OverGround);
				const float OnSide = Her()->SideOf(Place[0]);
				Goal = PlaceIn(Beside, bBeyondHer ? -OnSide : OnSide, About);
				Hold((Place[0] < Goal[0] ? GoesRight : Goal[0] < Place[0] ? GoesLeft : 0u) | (Place[1] < Goal[1] ? GoesDown : Goal[1] < Place[1] ? GoesUp : 0u)
					| GoesStraight | GoesOn);
			}
			if (Presses(Ways))
			{
				LetGoOf((Goal[0] <= Place[0] + Within ? GoesRight : 0u) | (Place[0] - Within <= Goal[0] ? GoesLeft : 0u)
					| (Goal[1] <= Place[1] + Within ? GoesDown : 0u) | (Place[1] - Within <= Goal[1] ? GoesUp : 0u));
				if (!Presses(Ways)) { GoesUntil = Steps(); }
			}
			if (Steps() < GoesUntil) { HeadsTo({Goal[0] - Place[0], Goal[1] - Place[1]}); }
			else
			{
				bool bFaces = true;
				if (Steps() < GoesUntil + TurnsFor)
				{
					const FPoint Way{Her()->Place[0] - Place[0], Her()->Place[1] + AtHer - (Place[1] + Mouth)};
					HeadsTo(Way);
					bFaces = std::fabs((-Atan2f(-Way[1], Way[0]) - Quarter) * Side + Quarter) <= Before;
				}
				if (bFaces) { Enter(1); }
			}
		}
		return Row(Moves);
	}

	bool FClassicGargoyle::PerchesThere()
	{
		enum : uint8 { Waits, SetsOff };
		constexpr float SeesAhead = 300.0f, SeesBehind = 50.0f;
		bool bOver = false;
		if (Beat() == Waits)
		{
			if (BeatBegins())
			{
				bIsUp = false;
				Rest();
				if (Variant == Crouched) { Play(Crouching); }
				else if (Variant == Upright) { Play(Upstanding); }
				else if (Variant == Either) { RestartEither(Upstanding, Crouching, 2); }
				Place[1] = World.Floors.At(World.Within(Place[0])).value_or(0.0f);
			}
			if (IsWithin(SeesAhead, SeesBehind)) { EnterBeat(SetsOff); }
		}
		if (Beat() == SetsOff)
		{
			if (BeatBegins()) { Play(Animation() == Upstanding ? Leaving : LeavingCrouched); }
			if (AnimationOver())
			{
				bOver = true;
				if (Animation() == LeavingCrouched) { LooksDown(); }
				else if (Animation() == Leaving) { Heading = Side * Degrees(-130.0f) + Quarter; }
			}
		}
		MoveBy(GargoyleMoves);
		return bOver;
	}

	bool FClassicGargoyle::HoldsWings()
	{
		/** From up over ahead to down, in as many equal parts. */
		static constexpr std::array<int16, 5> Beating{FlyingUp, 0x0A, 0x08, 0x06, FlyingLevel};
		float Off = std::fmod(Heading + Quarter, 2.0f * Pi);
		if (Pi < Off) { Off = -(2.0f * Pi - Off); }
		const float Towards = Off < 0.0f ? -1.0f : 1.0f;
		std::size_t Which = 0;
		while (Which + 1 < Beating.size() && Pi / static_cast<float>(Beating.size()) * static_cast<float>(Which + 1) <= Off * Towards) { ++Which; }
		const bool bOver = AnimationOver();
		const bool bAnew = Side != Towards || bOver;
		if (Side != Towards) { Face(Towards); }
		if (bAnew || Animation() != Beating[Which])
		{
			const bool bBeatsOn = FlyingLevel <= Animation() && Animation() <= LastFlying;
			Restart(Beating[Which], bBeatsOn ? Picture.Sprite.Time : 0.0f);
		}
		return bAnew && bOver;
	}

	bool FClassicGargoyle::FliesOn()
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			const bool bBegun = BeatBegins();
			if (bBegun) { bIsUp = true; }
			bOver = HoldsWings() && !bBegun;
			GoBy(GargoyleMoves);
			RiseBy(GargoyleMoves);
			if (bOver && Presses(GoesOn))
			{
				EnterBeat(0);
				return false;
			}
		}
		MoveBy(GargoyleMoves);
		return bOver;
	}

	bool FClassicGargoyle::SpitsAtHer()
	{
		constexpr int32 SpitsAt = 2;
		constexpr std::ptrdiff_t MostFire = 15;
		constexpr float Fast = 5.0f, Widest = Pi / 4.0f;
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				const int32 Before = Animation();
				Restart(Before == FlyingUp || Before == FlyingUp + 1 ? FireUp : Before == FlyingLevel || Before == FlyingLevel + 1 ? FireLevel : FireAside);
			}
			if (KeyBegins(SpitsAt))
			{
				const auto IsFire = [](FClassicActor* const Actor)
				{
					const FClassicCharacter* const Each = Actor->AsCharacter();
					const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
					return Foe != nullptr && Foe->Kind() == ClassicFoeKinds::Gargoyle && Foe->State() == FClassicGargoyleFire::Burns;
				};
				if (std::ranges::count_if(World.Listed(), IsFire) < MostFire)
				{
					auto Fire = std::make_unique<FClassicGargoyleFire>(World, Flags);
					Fire->Face(Side);
					Fire->Place = {Side * 55.0f + Place[0], Place[1] - 145.5f};
					if (Her() != nullptr)
					{
						float Angle = (Atan2f(Her()->Place[1] + AtHer - Fire->Place[1], Her()->Place[0] - Fire->Place[0]) - Quarter) * Side + Quarter;
						if (Pi <= Angle) { Angle -= 2.0f * Pi; }
						// Whatever is behind it, it spits straight ahead.
						Angle = -Quarter < Angle && Angle < Quarter ? std::clamp(Angle, -Widest, Widest) : 0.0f;
						Fire->Throw(Cosf(Angle) * Fast, Sinf(Angle) * Fast);
					}
					World.Add(std::move(Fire));
				}
				LooksDown();
			}
			bOver = AnimationOver();
		}
		MoveBy(GargoyleMoves);
		return bOver;
	}

	bool FClassicGargoyle::IsHit()
	{
		enum : uint8 { Begun, Reels, Dies };
		constexpr FPoint MoreOrLess{0.2f, 0.5f};
		constexpr float Across = 0.5f, Down = 0.1f;
		if (Beat() == Begun) { EnterBeat(IsDead() ? Dies : Reels); }
		bool bOver = false;
		if (Beat() == Reels)
		{
			ThrowByBlow(Across, Down, true, true, MoreOrLess);
			bOver = true;
		}
		if (Beat() == Dies)
		{
			if (BeatBegins())
			{
				FaceStriker();
				ThrowByBlow(Across, Down, false, true, MoreOrLess);
				Restart(Dying);
			}
			else if (AnimationOver())
			{
				LeaveAtOnce(1, 1);
				bOver = true;
			}
		}
		MoveBy(GargoyleMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicGargoyle(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		if (Variant == FClassicGargoyle::ItsFire) { return std::make_unique<FClassicGargoyleFire>(World, Flags); }
		return std::make_unique<FClassicGargoyle>(World, Flags, static_cast<uint8>(Variant));
	}
}
