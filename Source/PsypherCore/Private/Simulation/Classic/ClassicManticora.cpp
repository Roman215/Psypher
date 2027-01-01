#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <memory>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/** What the manticora lets go: it flies in a bow until it comes down and bursts there, or is struck away. */
	class FClassicManticoraShot final : public FClassicFoe
	{
	public:
		FClassicManticoraShot(FClassicWorld& World, const FClassicFlags& Flags, const FPoint& At, const FPoint& Goes) : FClassicFoe(World, Flags, Manticoras[1])
		{
			constexpr FClassicIconFiles EffectIcon{{"EFFECT_ICON.MBS", "EFFECT_ICON.FTX"}, 0};
			SetIcon(EffectIcon);
			Place = At;
			Speed = Goes;
		}

	private:
		enum EState : uint8 { Flies, Bursts, IsStruck };
		enum EShows : int16 { Flying = 0x65, Bursting = 0x66 };

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter*) override { SetState(IsStruck); }
	};

	void FClassicManticoraShot::Do()
	{
		constexpr float Gravity = 0.4f, MostFall = 10.0f, QuarterTurn = std::numbers::pi_v<float> / 2.0f;
		if (State() != IsStruck) { StrikeWith(ManticoraBlows[4]); }
		if (State() == Flies)
		{
			if (!bStands) { Play(Flying); }
			if (Fall(Gravity, MostFall)) { return SetState(Bursts); }
			TurnToFlight();
			Tilt -= QuarterTurn;
			return;
		}
		Tilt = 0.0f;
		Stop();
		if (State() == Bursts) { Play(Bursting); }
		bGone = State() == IsStruck || AnimationOver();
	}

	/**
	 * A manticora: it stands before her, walks up to her and bites, lets a fan of shots go, or leaps and shakes the ground she
	 * stands on; the less is left of its life, the sooner it goes on. She dizzy, it shoots or comes for her.
	 */
	class FClassicManticora final : public FClassicFoe
	{
	public:
		FClassicManticora(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Manticoras[0])
		{
			constexpr uint8 LayerOverGround = 2;
			constexpr std::array<float, 4> Shade{0.0f, 100.0f / 255.0f, 250.0f / 255.0f, 1.0f};
			// Its art looks left.
			bOtherWay = true;
			bLeavesArea = true;
			SetLayer(LayerOverGround);
			ShadeIcon(Shade);
		}

	private:
		enum EState : uint8 { StandsAbout, WalksUp, Bites, LetsShotsGo, Leaps, Staggers = 6, IsDown };
		enum EShows : int16
		{
			Standing, Stopping, Turning, Walking, Swinging, BitingAgain = 0x07, Biting, Reeling, Steadying, Dropping, DroppingDead, IsFrozen, Rising,
			Crouching, Leaping, Landing,
		};
		enum EBlow : uint8 { FirstBite, SecondBite, Swing, Leap };
		static constexpr int32 Quarters = 4;

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsDown); }
		void ShowsFrozen() override { Play(IsFrozen); }

		void StandAbout();
		void WalkUp();
		void Bite();
		void LetShotsGo();
		void LetShotGo(int32 Number);
		void LeapAt();
		/** Down from its leap, it strikes her wherever it did not come down on her, if only she stands near. */
		void ShakeGround();
		void Stagger();
		void LieDown();

		bool FallsDown() { return Fall(1.0f, 32.0f); }
		bool StandsStill() { return Slow(1.0f); }
		/** The whole quarters left of its life but the last, by which it goes: on the easiest level it is always as whole. */
		int32 Calmness() const { return Word(ClassicWord::Difficulty) == 0 ? Quarters - 1 : std::min(Life() * Quarters / MostLife(), Quarters - 1); }

		int32 ShotsGone = 0;
	};

	void FClassicManticora::Do()
	{
		Stance.bHeavy = true;
		switch (State())
		{
			case StandsAbout: return StandAbout();
			case WalksUp: return WalkUp();
			case Bites: return Bite();
			case LetsShotsGo: return LetShotsGo();
			case Leaps: return LeapAt();
			case Staggers: return Stagger();
			case IsDown: return LieDown();
			default: return;
		}
	}

	void FClassicManticora::Choose()
	{
		constexpr float Nearby = 400.0f, NotFar = 1200.0f;
		const float Off = OffHer();
		const int32 From = Off < Nearby ? 0 : Off < NotFar ? 1 : 2;
		const uint32 Drawn = World.Luck.Next();
		if (Her() != nullptr && 0 < Her()->Ailment(EClassicAilment::Dizzy)) { return SetState((Drawn & 8) == 0 ? LetsShotsGo : WalksUp); }
		SetState(PlanOf(static_cast<std::size_t>(Calmness() + From * Quarters), Drawn));
	}

	void FClassicManticora::StandAbout()
	{
		constexpr int32 StandsForEach = 60;
		AimsAtHer();
		if (!FallsDown()) { return; }
		StandsStill();
		if (!TurnsToGoal(Turning)) { return; }
		Play(Animation() == Walking ? Stopping : Standing);
		if (Calmness() * StandsForEach < Steps()) { Choose(); }
	}

	void FClassicManticora::WalkUp()
	{
		constexpr float StopsWithin = 300.0f;
		constexpr int32 BitesUntil = 60;
		AimsAtHer();
		if (!FallsDown() || !TurnsToGoal(Turning)) { return; }
		Play(Walking);
		Push(1.0f, 4.0f);
		if (OffHer() < StopsWithin && StandsStill()) { Choose(); }
		// Whatever it chose as it stopped, it goes on to this.
		if (BitesUntil < Steps()) { Choose(); }
		else if (IsWithin(StopsWithin, 0.0f)) { SetState(Bites); }
	}

	void FClassicManticora::Bite()
	{
		FallsDown();
		StandsStill();
		if (Part() == 0)
		{
			if (Begins()) { Restart(Biting); }
			StrikeWith(ManticoraBlows[FirstBite]);
			if (AnimationOver()) { Next(); }
		}
		if (Part() != 1) { return; }
		StrikeWith(ManticoraBlows[SecondBite]);
		Play(BitingAgain);
		if (AnimationOver()) { SetState(StandsAbout); }
	}

	void FClassicManticora::LetShotsGo()
	{
		constexpr int32 Shots = 5, From = 0x1A, To = 0x2F, Every = 4;
		FallsDown();
		StandsStill();
		StrikeWith(ManticoraBlows[Swing]);
		if (Begins())
		{
			ShotsGone = 0;
			// It draws how much they are to stray, and lets them go as they are.
			Draw();
		}
		Play(Swinging);
		if (AnimationOver()) { return SetState(StandsAbout); }
		const int32 Shows = AnimationSteps();
		if (From <= Shows && Shows <= To && (Shows - From) % Every == 0 && ShotsGone < Shots) { LetShotGo(ShotsGone++); }
	}

	void FClassicManticora::LetShotGo(int32 Number)
	{
		constexpr float Degree = 0.017453292f, QuarterTurn = std::numbers::pi_v<float> / 2.0f, Ahead = 223.0f, Up = 331.0f;
		float Angle = static_cast<float>(Number * -10 - 35) * Degree;
		// To the left the game turns them a quarter round where it means the other way: they rise in another fan.
		if (Side <= 0.0f) { Angle -= QuarterTurn; }
		const float Fast = static_cast<float>((4 - Number) * 4) + 7.0f;
		World.AddTo(*this, std::make_unique<FClassicManticoraShot>(World, Flags, FPoint{Ahead * Side + Place[0], Place[1] - Up},
			FPoint{Cosf(Angle) * Fast, Sinf(Angle) * Fast}));
	}

	void FClassicManticora::LeapAt()
	{
		enum : uint8 { Crouches, IsAloft, Settles };
		constexpr float Nearby = 400.0f, NotFar = 1200.0f, Slowly = 5.0f, Fast = 10.0f, Upward = 50.0f, MostFall = 999.0f;
		StrikeWith(ManticoraBlows[Leap]);
		if (Beat() == Crouches)
		{
			FallsDown();
			if (BeatBegins())
			{
				SetAcross(0.0f);
				Play(Crouching);
			}
			if (AnimationOver())
			{
				ShakeView({0.0f, 8.0f, 8.0f, 0.9f, 4});
				Lift(-Upward, Upward);
				const float Off = OffHer();
				if (Nearby <= Off && Off < NotFar) { Push(Slowly, Slowly); }
				else if (NotFar <= Off || (Draw() & 1) != 0) { Push(Fast, Fast); }
				EnterBeat(IsAloft);
			}
		}
		if (Beat() == IsAloft)
		{
			if (BeatBegins()) { Play(Leaping); }
			if (!Fall(1.0f, MostFall)) { Stance.bKeepsLast = true; }
			else
			{
				StandsStill();
				SetAcross(0.0f);
				ShakeGround();
				EnterBeat(Settles);
			}
		}
		if (Beat() == Settles)
		{
			StandsStill();
			FallsDown();
			Play(Landing);
			if (AnimationOver()) { return SetState(StandsAbout); }
		}
		Stance.bHarmless = true;
	}

	void FClassicManticora::ShakeGround()
	{
		constexpr float Reach = 600.0f;
		constexpr FCameraShakeWave Quake{0.0f, 32.0f, 32.0f, 0.95f, 0xB4}, Tremor{0.0f, 16.0f, 16.0f, 0.9f, 0x78};
		if (Her() != nullptr) { Face(SideOf(HerX())); }
		if (Her() == nullptr || Reach <= OffHer() || Her()->IsOffGround()) { return ShakeView(Tremor); }
		ShakeView(Quake);
		StrikeAtOnce(ManticoraBlows[Leap], *Her());
	}

	void FClassicManticora::Stagger()
	{
		if (FallsDown()) { StandsStill(); }
		if (Part() == 0)
		{
			Play(Reeling);
			if (AnimationOver()) { Next(); }
		}
		if (Part() != 1) { return; }
		Play(Steadying);
		if (AnimationOver()) { Choose(); }
	}

	void FClassicManticora::LieDown()
	{
		constexpr int32 Phozons = 15;
		if (FallsDown()) { StandsStill(); }
		if (Part() == 0)
		{
			if (Begins()) { Play(IsDead() ? DroppingDead : Dropping); }
			if (AnimationOver())
			{
				if (IsDead()) { return Leave(Phozons, Phozons); }
				Next();
			}
		}
		if (Part() != 1) { return; }
		Play(Rising);
		if (AnimationOver()) { SetState(StandsAbout); }
	}

	std::unique_ptr<FClassicFoe> MakeClassicManticora(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicManticora>(World, Flags);
	}
}
