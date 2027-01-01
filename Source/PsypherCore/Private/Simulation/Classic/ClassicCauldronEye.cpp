#include "Simulation/Classic/ClassicCauldron.h"

#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <cmath>
#include <memory>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		using FPart = FClassicCauldronPart;
		enum EKinds : std::size_t { OfShots = 6, OfSign, OfFallen };

		/** Her last lines about it: it is about to burst, and there it is. */
		constexpr int32 BurstsSoon = 4, ThereItIs = 5;
		constexpr int32 SignOfBurst = 0x4A;
		constexpr uint8 LightView = 0x26;
	}

	void FClassicCauldronEye::Reflect()
	{
		FClassicCauldronPart::Reflect();
		if (IsDead() || (State() != IsAbout && (State() < Rests || ShootsFive < State()))) { return; }
		const std::optional<FPoint> Marked = MarkedPoint();
		bDrawsPhozons = bDrawsPhozons || Marked.has_value();
		Draws = Marked.value_or(Place);
	}

	FClassicCauldronEye::FPoint FClassicCauldronEye::PhozonsGoTo() const
	{
		if (World.Mends.bPhozonsMeetEye) { return Draws; }
		// Where it is counts from the eye as if that always looked to the left.
		return {(Draws[0] - Place[0]) * Side + Place[0], Draws[1] - Place[1] + Place[1]};
	}

	void FClassicCauldronEye::Struck(FClassicCharacter* By)
	{
		const int32 Before = Life();
		Hurt(By, NoState, NoState);
		Of.Loses(Before - Life());
		const bool bLetsBe = Of.LiesOnBack() ? State() == Bursts : State() == IsBroken || State() == ComesBack;
		if (!bLetsBe && IsDead()) { IsBeaten(); }
	}

	void FClassicCauldronEye::Forget(const FClassicCharacter& Gone)
	{
		FClassicCauldronPart::Forget(Gone);
		if (Fallen == &Gone) { Fallen = nullptr; }
	}

	void FClassicCauldronEye::IsBeaten()
	{
		if (!Of.LiesOnBack()) { Of.SetState(FClassicCauldron::Falls); }
		Of.BreakArms();
		SetState(IsBroken);
	}

	void FClassicCauldronEye::BeAbout()
	{
		enum EStage : uint8 { Begun, Watches, TurnsAbout };
		constexpr int32 About = 0x13, Turning = 0x34;
		constexpr int32 RoundsUntilRest = 4, StepsOfEach = 60;
		constexpr std::array<uint8, 4> NextOf{Shoots, Shoots, Shoots, ShootsFive};
		AimsAtHer();
		if (IsDead())
		{
			IsBeaten();
			return;
		}
		if (Part() == Begun)
		{
			if (Begins() && !bWasShown)
			{
				SetState(IsShown);
				return;
			}
			if (RoundsUntilRest < ++Rounds)
			{
				Rounds = 0;
				SetState(Rests);
				return;
			}
			Waits = StepsOfEach * (1 + Of.ArmsLeft());
			Enter(Watches);
		}
		if (Part() == Watches)
		{
			if (Begins()) { Play(About); }
			if (Side != -SideOf(HerX())) { Enter(TurnsAbout); }
			else
			{
				if (Waits-- < 1) { SetState(NextOf[World.Luck.Next() & 3]); }
				return;
			}
		}
		if (Part() != TurnsAbout) { return; }
		if (Begins()) { Face(-Side); }
		Play(Turning);
		if (AnimationOver()) { Enter(Watches); }
	}

	void FClassicCauldronEye::ComeBack()
	{
		constexpr int32 Mending = 0x37;
		Play(Mending);
		if (AnimationOver()) { SetState(IsAbout); }
	}

	void FClassicCauldronEye::BeElse(uint8 What)
	{
		switch (What)
		{
			case Rests: Rest(); break;
			case Shoots: Shoot(); break;
			case ShootsFive: ShootFive(); break;
			case Bursts: Burst(); break;
			case Dies: Die(); break;
			case IsShown: IsSeen(); break;
			default: break;
		}
	}

	void FClassicCauldronEye::Rest()
	{
		constexpr int32 DrawsIn = 0x38, HasEnough = 0x39;
		constexpr uint32 PhozonsEvery = 128;
		constexpr int32 For = 1200;
		if (Part() == 0)
		{
			bDrawsPhozons = true;
			Play(DrawsIn);
			if (Steps() % PhozonsEvery == 0) { CallsPhozon(); }
			if (Steps() < For) { return; }
			Next();
		}
		Play(HasEnough);
		if (AnimationOver()) { SetState(Bursts); }
	}

	void FClassicCauldronEye::CallsPhozon()
	{
		constexpr float Rises = 2.0f, Left = 512.0f, Over = 500.0f;
		FClassicPhozon* const Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Fight);
		if (Phozon == nullptr) { return; }
		Phozon->Speed = {Phozon->Speed[0] + static_cast<float>((Draw() & 7) - 4), Phozon->Speed[1] - Rises};
		Phozon->Place = {World.Around(static_cast<float>(Draw() & 0xFF) + Place[0] - Left), Place[1] - Over};
	}

	void FClassicCauldronEye::Gathers()
	{
		constexpr uint32 Every = 32;
		constexpr float Over = 137.0f;
		if (BeatSteps() % Every == 0) { World.Rings.push_back({{Place[0], Place[1] - Over}, true}); }
	}

	void FClassicCauldronEye::Shoot()
	{
		enum EStage : uint8 { TakesAim, LetsGo, IsDone };
		constexpr int32 Aiming = 0x3F, Shooting = 0x40, Done = 0x41, LeavesAt = 4;
		constexpr int32 AimsFor = 0xB4, HowMany = 4, Steady = 10;
		StandsThroughFor(Steady);
		if (Part() == TakesAim)
		{
			if (Beat() == 0)
			{
				if (Steps() < AimsFor) { return; }
				EnterBeat(1);
			}
			Gathers();
			Play(Aiming);
			if (!AnimationOver()) { return; }
			Shots = 0;
			Enter(LetsGo);
		}
		if (Part() == LetsGo)
		{
			if (Begins()) { Restart(Shooting); }
			if (Her() != nullptr && AnimationSteps() == LeavesAt) { LetsShotGo(); }
			if (!AnimationOver()) { return; }
			Enter(++Shots < HowMany ? LetsGo : IsDone);
			if (Part() == LetsGo) { return; }
		}
		Play(Done);
		if (AnimationOver()) { SetState(IsAbout); }
	}

	void FClassicCauldronEye::LetsShotGo()
	{
		constexpr float Fast = 8.0f, Under = 50.0f, Ahead = 255.0f, Least = 1.1920929e-07f;
		const std::optional<FPoint> Marked = MarkedPoint();
		FClassicActor& Shot = World.Add(std::make_unique<FClassicCauldronShot>(World, Flags));
		Shot.Place = Marked.value_or(FPoint{Place[0], Place[1] - Under});
		World.Rings.push_back({Marked.value_or(FPoint{}), false});
		FPoint To;
		if (Side == -SideOf(HerX()))
		{
			const float Aside = static_cast<float>((Draw() & 0x1F) << 3);
			To = {Aside * ((Shots & 1) != 0 ? 1.0f : -1.0f) + Her()->Place[0], Her()->Place[1]};
		}
		else { To = {Side * Ahead + Shot.Place[0], static_cast<float>(Draw() & 0x1FF) + Shot.Place[1] - 256.0f}; }
		const FPoint Way{To[0] - Shot.Place[0], To[1] - Shot.Place[1]};
		const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		if (Length < Least) { return; }
		const float Share = Fast / Length;
		Shot.Speed = {Way[0] * Share, Way[1] * Share};
	}

	void FClassicCauldronEye::ShootFive()
	{
		enum EStage : uint8 { Cracks, Opens, TakesAim, LetsGo, IsDone };
		constexpr int32 Cracking = 0x3A, Opening = 0x3B, Aiming = 0x3F, Shooting = 0x40, Done = 0x41;
		constexpr int32 HowOften = 4, Steady = 10;
		StandsThroughFor(Steady);
		if (Part() == Cracks)
		{
			Play(Cracking);
			if (!AnimationOver()) { return; }
			Next();
		}
		if (Part() == Opens)
		{
			Play(Opening);
			if (!AnimationOver()) { return; }
			Shots = 0;
			Next();
		}
		if (Part() == TakesAim)
		{
			Gathers();
			Play(Aiming);
			if (!AnimationOver()) { return; }
			World.LetOthersGo();
			Next();
		}
		if (Part() == LetsGo)
		{
			if (Begins())
			{
				Restart(Shooting);
				LetsFiveGo();
			}
			if (!AnimationOver()) { return; }
			Enter(++Shots < HowOften ? TakesAim : IsDone);
			if (Part() == TakesAim) { return; }
		}
		Play(Done);
		if (AnimationOver()) { SetState(IsAbout); }
	}

	void FClassicCauldronEye::LetsFiveGo()
	{
		constexpr float Apart = 0.2591814f, TurnsBy = 0.7853982f, Fast = 6.0f;
		constexpr int32 HowMany = 5;
		const std::optional<FPoint> Marked = MarkedPoint();
		if (!Marked) { return; }
		World.Rings.push_back({*Marked, false});
		for (int32 Which = 0; Which < HowMany; ++Which)
		{
			FClassicActor& Shot = World.Add(std::make_unique<FClassicCauldronShot>(World, Flags));
			const float Angle = Fan + static_cast<float>(Which) * Apart;
			Shot.Place = *Marked;
			Shot.Speed = {Cosf(Angle) * Fast, std::fabs(Sinf(Angle)) * Fast};
		}
		Fan += TurnsBy;
	}

	void FClassicCauldronEye::Burst()
	{
		constexpr int32 Bursting = 0x45;
		constexpr int32 At = 0x1EE, OverAfter = 300;
		constexpr float Within = 1800.0f;
		Stance.bUnhurt = true;
		if (Part() == 0)
		{
			if (Begins())
			{
				Of.SendFeetAway();
				Of.LetFeetCome(false);
				ShakeView({0.0f, 4.0f, 32.0f, 1.005f, 600});
				FClassicEffect& Shown = World.Effects.emplace_back();
				Shown.Of = this;
				Shown.bOnView = true;
				Shown.Picture.Use(World.FindArt(Cauldrons[OfSign].Art));
				Shown.Picture.Set(SignOfBurst);
				Shown.Picture.Sprite.DisplayList = LightView;
				Play(Bursting);
			}
			const bool bInReach = Her() != nullptr && OffHer() <= Within;
			Warns(bInReach ? BurstsSoon : 0);
			if (Steps() <= At) { return; }
			ShakeView({0.0f, 32.0f, 32.0f, 0.99f, 300});
			Lights();
			if (bInReach) { StrikeNow(CauldronBlows[FClassicCauldron::OfBlast], *Her()); }
			Warns(0);
			Next();
		}
		if (Steps() < OverAfter) { return; }
		Of.LetFeetCome(true);
		SetState(IsAbout);
	}

	void FClassicCauldronEye::Lights()
	{
		constexpr int32 Blast = 8, Comes = 10, Shines = 0xB4;
		FClassicEffect Light = World.EffectOf(Blast);
		Light.Of = this;
		Light.bOnView = true;
		Light.bEndsAtMark = false;
		Light.bMirrored = 0.0f <= World.Camera[0] - Place[0];
		Light.Shines = Comes + Shines + FClassicEffect::GoesOutIn;
		Light.FadeLight(true, Comes);
		World.Effects.push_back(std::move(Light));
	}

	void FClassicCauldronEye::EndsSign()
	{
		std::erase_if(World.Effects, [this](const FClassicEffect& Each) { return Each.Of == this && Each.Picture.Sprite.Animation == SignOfBurst; });
	}

	void FClassicCauldronEye::Warns(int32 Message) const
	{
		if (World.Fight != nullptr) { World.Fight->Warns(Message); }
	}

	void FClassicCauldronEye::Die()
	{
		enum EStage : uint8 { PutsOut, Cracks, Drops, HasDropped };
		constexpr int32 Cracking = 0x3A, Dropping = 0x3C, DropsAt = 0x45;
		constexpr float Over = 113.0f;
		if (Part() == PutsOut)
		{
			EndsSign();
			Warns(0);
			Next();
		}
		if (Part() == Cracks)
		{
			LooksAt(World, Place);
			Play(Cracking);
			if (!AnimationOver()) { return; }
			Next();
		}
		if (Part() == Drops)
		{
			if (Fallen == nullptr) { LooksAt(World, Place); }
			if (AnimationSteps() == DropsAt)
			{
				Fallen = static_cast<FClassicFallenEye*>(&World.AddTo(*this, std::make_unique<FClassicFallenEye>(World, Flags)));
				Fallen->Place = {Place[0], Place[1] - Over};
			}
			Play(Dropping);
			if (!AnimationOver()) { return; }
			Next();
		}
		if (Fallen == nullptr || Fallen->IsDown()) { Of.EndsForGood(); }
	}

	void FClassicCauldronEye::IsSeen()
	{
		enum EStage : uint8 { Waits, IsLookedAt, IsLeft };
		constexpr int32 About = 0x13;
		constexpr int32 Each = 0xB4;
		constexpr float Share = 0.05f;
		if (Part() == Waits)
		{
			Play(About);
			if (Steps() < Each) { return; }
			Next();
		}
		if (Part() == IsLookedAt)
		{
			if (Begins())
			{
				Play(About);
				World.HoldAll(-1);
				if (World.Fight != nullptr) { World.Fight->LookAside(Place, Share); }
				Of.bGoesOnHeld = bGoesOnHeld = true;
				Warns(ThereItIs);
			}
			if (Steps() <= Each) { return; }
			Next();
		}
		if (World.Fight != nullptr && !World.Fight->LooksBack()) { return; }
		bWasShown = true;
		World.LetOthersGo();
		Of.bGoesOnHeld = bGoesOnHeld = false;
		Warns(0);
		SetState(IsAbout);
	}

	void FClassicCauldronEye::LooksAt(FClassicWorld& World, const FPoint& At)
	{
		if (World.Fight != nullptr) { World.Fight->LookTo({At, 0.1f, true, true}); }
	}

	FClassicFallenEye::FClassicFallenEye(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Cauldrons[OfFallen])
	{
		bLeavesArea = bHidesLife = true;
		SetLayer(3);
	}

	bool FClassicFallenEye::Carry(uint8)
	{
		constexpr int32 Falling = 0x3D, Down = 0x3E;
		constexpr float Gravity = 0.7f, MostFall = 2.0f;
		Stance.bUntouched = true;
		World.ShutWindows();
		FClassicCauldronEye::LooksAt(World, Place);
		if (Part() == 0)
		{
			Play(Falling);
			Fall(Gravity, MostFall);
			if (!JustStood() && !Landed()) { return false; }
			bDown = true;
			Next();
		}
		Play(Down);
		return false;
	}

	FClassicCauldronShot::FClassicCauldronShot(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Cauldrons[OfShots])
	{
		Name = "cdnbeam";
		bLeavesArea = bNoShadow = bHidesLife = true;
		SetLayer(7);
	}

	bool FClassicCauldronShot::Carry(uint8 What)
	{
		constexpr int32 Flying = 0x42, Bursting = 0x43, BurstingBelow = 0x44;
		constexpr int32 FliesFor = 300;
		Stance.bPassesThrough = true;
		StrikeWith(CauldronBlows[FClassicCauldron::OfShot]);
		if (What == Flies)
		{
			Play(Flying);
			if (JustStood() || Landed())
			{
				ShakeView({0.0f, 8.0f, 8.0f, 0.9f, 30});
				SetState(BurstsBelow);
			}
			if (bHit || bHitGuard || FliesFor <= Steps()) { SetState(BurstsHere); }
			return false;
		}
		if (What == BurstsHere) { Stance.bUntouched = Stance.bUnhurt = true; }
		Stop();
		Play(What == BurstsHere ? Bursting : BurstingBelow);
		if (AnimationOver()) { LeaveAtOnce(0, 0); }
		return false;
	}

	void FClassicCauldronShot::Struck(FClassicCharacter*)
	{
		if (State() != BurstsHere) { SetState(BurstsHere); }
	}
}
