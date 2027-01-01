#include "Simulation/Classic/ClassicCauldron.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Quarter = 1.5707964f;
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float Heavily = 8.0f, DiesDown = 0.9f;

		constexpr FCameraShakeWave Quake(int32 Steps) { return {0.0f, Heavily, Heavily, DiesDown, Steps}; }

		const FClassicFoeKind& KindOf(uint8 Is)
		{
			enum EKinds : std::size_t { OfCore = 1, OfTentacle, OfEngine, OfArm, OfEye };
			using FPart = FClassicCauldronPart;
			if (Is == FPart::Eye) { return Cauldrons[OfEye]; }
			if (Is <= FPart::LastArm) { return Cauldrons[OfArm]; }
			if (Is <= FPart::LastTentacle) { return Cauldrons[OfTentacle]; }
			return Cauldrons[Is == FPart::Core ? OfCore : OfEngine];
		}
	}

	FClassicCauldronPart::FClassicCauldronPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCauldron& InOf, uint8 InIs)
		: FClassicFoe(InWorld, InFlags, KindOf(InIs)), Of(InOf), Is(InIs)
	{
		bOtherWay = bNoShadow = bLeavesArea = bHidesLife = bIsFooting = true;
		DrawnWith = &InOf;
		SetLayer(Is == Eye ? 0 : 1);
	}

	void FClassicCauldronPart::Breaks()
	{
		if (State() == IsBroken || State() == ComesBack) { return; }
		LifeLeft = 0;
		SetState(IsBroken);
	}

	void FClassicCauldronPart::Mends()
	{
		LifeLeft = MostLife();
		SetState(ComesBack);
	}

	void FClassicCauldronPart::ShowsAnew(float Towards)
	{
		Face(Towards);
		SetAnimation(Animation());
	}

	void FClassicCauldronPart::Reflect() { bGroundless = Stance.bPassesThrough = true; }

	bool FClassicCauldronPart::Carry(uint8 What)
	{
		constexpr int32 Staggering = 0x1C, Breaking = 8, Puffs = 0x43;
		switch (What)
		{
			case IsAbout: BeAbout(); break;
			case Staggers:
				Play(Staggering);
				if (AnimationOver()) { SetState(IsAbout); }
				break;
			case IsBroken:
				if (Is == Eye) { Play(Breaking); }
				else if (Begins())
				{
					FClassicEffect& Puff = World.Effects.emplace_back();
					Puff.Of = this;
					Puff.Picture.Use(World.FindArt(KindOf(Is).Art));
					Puff.Picture.Set(Puffs);
					Puff.Picture.Sprite.DisplayList = Layer;
					Puff.Place = Place;
					Play(Breaking);
				}
				break;
			case ComesBack: ComeBack(); break;
			default: BeElse(What); break;
		}
		return false;
	}

	void FClassicCauldronPart::ComeBack()
	{
		constexpr int32 Mending = 0x60;
		if (IsArm()) { Play(Mending); }
		if (!IsArm() || AnimationOver()) { SetState(IsAbout); }
	}

	int32 FClassicCauldronPart::Shown(int32 Index) const
	{
		constexpr int32 Broken = 8, About = 0x13, Staggering = 0x1C;
		constexpr int32 FirstOfArms = 0x4B, OfCore = 0x29;
		if (IsEngine()) { return Index + Is - FirstEngine; }
		if (IsArm())
		{
			const int32 Which = Is - FirstArm;
			switch (Index)
			{
				case Broken: return 0x5F;
				case About: return 4 + Which;
				case Staggering: return 0x5B + Which;
				default: return Index < FirstOfArms ? Index : Index + Which;
			}
		}
		if (Index != Broken && Index != About && Index != Staggering) { return Index; }
		if (Is == Core) { return OfCore; }
		if (Is == Eye) { return Index == Broken ? 0x36 : Index == About ? 3 : 0x35; }
		return Index + Is - FirstTentacle;
	}

	void FClassicCauldronPart::BeAbout()
	{
		if (IsArm()) { Reach(); }
		else if (IsEngine()) { Fire(); }
		else { GoWithBody(); }
	}

	void FClassicCauldronPart::GoWithBody()
	{
		constexpr int32 About = 0x13;
		if (Begins())
		{
			Play(About);
			const FSprite& Body = Of.Picture.Sprite;
			if (!Body.Tracks.empty() && Picture.Sprite.Set != nullptr)
			{
				Picture.Sprite.RestoreTrackKey(TrackKeyOf(Body, 0));
				for (int32 Gone = Body.Tracks[0].Duration - Body.Tracks[0].Remaining / 1000; 0 < Gone; --Gone) { GoOnShowing(); }
			}
		}
		Face(Of.Side);
	}

	void FClassicCauldronPart::Fire()
	{
		constexpr int32 Cold = 0x11, Smokes = 0x2E, Fires = 0x30, DiesOut = 0x32;
		constexpr int32 Each = 180;
		if (Part() == 0)
		{
			Play(Cold);
			if (Steps() < Each) { return; }
			Next();
		}
		if (Part() == 1)
		{
			Play(Smokes);
			if (Steps() < Each) { return; }
			Next();
		}
		if (Part() == 2)
		{
			StrikeWith(CauldronBlows[FClassicCauldron::OfEngine]);
			Play(Fires);
			if (Steps() < Each) { return; }
			Next();
		}
		Play(DiesOut);
		if (AnimationOver()) { Enter(0); }
	}

	void FClassicCauldronPart::Reach()
	{
		enum EStage : uint8 { Waits, TurnsAbout, Threatens, Lunges, Withdraws };
		constexpr int32 About = 0x13, Turning = 0x4B, Threatening = 0x4F, Lunging = 0x53, Withdrawing = 0x57;
		constexpr int32 AtLeast = 180;
		constexpr float Across = 300.0f, Down = 200.0f;
		AimsAtHer();
		Stance.bHarmless = Part() != Lunges;
		if (Part() == Waits)
		{
			Play(About);
			if (Side != -SideOf(HerX())) { Enter(TurnsAbout); }
			else if (AtLeast <= Steps() && Her() != nullptr && OffHer() <= Across && std::fabs(Her()->Place[1] - Place[1]) <= Down) { Enter(Threatens); }
			else { return; }
		}
		if (Part() == TurnsAbout)
		{
			if (Begins()) { Face(-Side); }
			Play(Turning);
			if (AnimationOver()) { Enter(Waits); }
			return;
		}
		if (Part() == Threatens)
		{
			Play(Threatening);
			if (Steps() < AtLeast) { return; }
			Enter(Lunges);
		}
		if (Part() == Lunges)
		{
			Stance.bHarmless = false;
			StrikeWith(CauldronBlows[FClassicCauldron::OfFirstArm + static_cast<std::size_t>(Is - FirstArm)]);
			Play(Lunging);
			if (!AnimationOver()) { return; }
			Enter(Withdraws);
		}
		Stance.bHarmless = true;
		Play(Withdrawing);
		if (AnimationOver()) { Enter(Waits); }
	}

	void FClassicCauldronPart::Struck(FClassicCharacter* By)
	{
		constexpr int32 HurtsMore = 3;
		if (IsEngine())
		{
			// It bears whatever strikes it, and begins its round anew.
			if (State() == IsAbout && Part() != 0) { Enter(0); }
			return;
		}
		const int32 Before = Life();
		Hurt(By, Staggers, NoState);
		if (Life() == 0) { SetState(IsBroken); }
		if (Is == Core) { Of.Loses((Before - Life()) * HurtsMore); }
	}

	int32 FClassicCauldronPart::HeardAsStruck(int32 Sound) const
	{
		constexpr int32 OfArm = 0xFA;
		return IsArm() ? OfArm : Is == Core ? ClassicBlowSound::Hard : FirstTentacle <= Is && Is <= LastTentacle ? OfTentacle : Sound;
	}

	FClassicCauldronFoot::FClassicCauldronFoot(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicCauldron& InOf)
		: FClassicFoe(InWorld, InFlags, Cauldrons[7]), Of(InOf)
	{
		bNoShadow = bHidesLife = true;
		SetLayer(3);
	}

	void FClassicCauldronFoot::Reflect() { bGrips = Stance.bHeavy = true; }

	bool FClassicCauldronFoot::Carry(uint8 What)
	{
		constexpr int32 Breaking = 0x66, Sinking = 0x67;
		if (What == GoesAfterHer) { GoAfterHer(); }
		else
		{
			Stance.bUnhurt = true;
			Play(What == IsStruck ? Breaking : Sinking);
			if (!AnimationOver()) { return false; }
			if (What == IsStruck) { SetState(Sinks); }
			else { LeaveAtOnce(0, 0); }
		}
		return false;
	}

	void FClassicCauldronFoot::GoAfterHer()
	{
		constexpr int32 Feigns = 2, ComesUpFor = 32, StaysFor = 300;
		constexpr int32 Standing = 0x65, Sinking = 0x67;
		constexpr float Beside = 300.0f;
		if (Part() == Aims)
		{
			Goal[0] = HerX();
			if (Feints < Feigns) { Goal[0] += (Draw() & 1) == 0 ? -Beside : Beside; }
			Enter(Creeps);
		}
		if (Part() == Creeps) { Creep(); }
		if (Part() == IsUp)
		{
			if (Begins())
			{
				bHidden = false;
				Stop();
				Play(Standing);
			}
			StrikeWith(CauldronBlows[Steps() < ComesUpFor ? FClassicCauldron::OfFootComing : FClassicCauldron::OfFoot]);
			if (Steps() < StaysFor || !Picture.Sprite.MainTrackTurnedBack()) { return; }
			Enter(GoesDown);
		}
		if (Part() != GoesDown) { return; }
		Stance.bUnhurt = true;
		Play(Sinking);
		if (!AnimationOver()) { return; }
		Feints = 0;
		Enter(Aims);
	}

	void FClassicCauldronFoot::Creep()
	{
		constexpr int32 Feigns = 2, Creeping = 4, Dusts = 0x64;
		constexpr float Faster = 1.0f, Fastest = 6.0f, IsThere = 30.0f, Apart = 100.0f;
		constexpr uint32 DustsEvery = 8;
		bHidden = true;
		Play(Creeping);
		if (IsFirstRound() && Steps() % DustsEvery == 0)
		{
			FClassicEffect& Dust = World.Effects.emplace_back();
			Dust.Of = this;
			Dust.Picture.Use(World.FindArt(Cauldrons[7].Art));
			Dust.Picture.Set(Dusts);
			Dust.Picture.Sprite.DisplayList = Layer;
			Dust.Place = Place;
		}
		if (Place[0] != Goal[0]) { Speed[0] = std::clamp(Place[0] < Goal[0] ? Speed[0] + Faster : Speed[0] - Faster, -Fastest, Fastest); }
		if (IsThere < OffTo(Goal[0])) { return; }
		if (Feints < Feigns)
		{
			Enter(Aims);
			++Feints;
			return;
		}
		if (std::ranges::any_of(Of.TheFeet(), [this](const FClassicCauldronFoot* Each) { return Each != nullptr && Each != this && OffTo(Each->Place[0]) < Apart; }))
		{
			Goal[0] += (Draw() & 1) == 0 ? -Apart : Apart;
			return;
		}
		Feints = 0;
		Enter(IsUp);
	}

	void FClassicCauldronFoot::Struck(FClassicCharacter* By) { Hurt(By, NoState, IsStruck); }

	FClassicCauldron::FClassicCauldron(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Cauldrons[0])
	{
		bOtherWay = bHidesLife = bIsFooting = true;
		SetLayer(1);
		for (FClassicPicture& Each : Halves) { Each.Use(World.FindArt(KindOf(FPart::Eye).Art)); }
		SetState(LiesThere);
	}

	void FClassicCauldron::ComesToBe()
	{
		for (uint8 Is = FPart::Eye; Is < FPart::HowMany; ++Is)
		{
			if (Is == FPart::Eye) { Parts[Is] = ItsEye = static_cast<FClassicCauldronEye*>(&World.AddTo(*this, std::make_unique<FClassicCauldronEye>(World, Flags, *this))); }
			else { Parts[Is] = static_cast<FPart*>(&World.AddTo(*this, std::make_unique<FPart>(World, Flags, *this, Is))); }
		}
		Parts[FPart::Core]->bHidden = true;
	}

	void FClassicCauldron::Reflect() { Stance.bPassesThrough = Stance.bNeverHalts = Stance.bKeepsLast = true; }

	bool FClassicCauldron::Carry(uint8 What)
	{
		switch (What)
		{
			case Runs: Run(); break;
			case RunsOpen: RunOpen(); break;
			case Falls: GoDown(); break;
			case LiesThere: LieThere(); break;
			case TurnsUp: TurnUp(); break;
			case Rises: Rise(); break;
			default: break;
		}
		PutParts();
		return false;
	}

	void FClassicCauldron::PutParts()
	{
		for (std::size_t Which = 0; Which < FPart::Core; ++Which)
		{
			const std::optional<FPoint> At = bHidden ? std::nullopt : PointOfBox(MarkedPointBox, Which);
			FPart& Its = *Parts[Which];
			Its.Place = At ? FPoint{World.Around((*At)[0]), (*At)[1]} : FPoint{};
			Its.Turn = 0.0f;
			if (!At) { continue; }
			const FPoint Along = *PointOfBox(MarkedPointBox, Which, 1);
			Its.Turn = -Atan2f(-(Along[1] - (*At)[1]), Along[0] - (*At)[0]) - Quarter;
		}
	}

	void FClassicCauldron::ShowLimbs(bool bShown)
	{
		for (std::size_t Which = FPart::FirstTentacle; Which < FPart::Core; ++Which) { Parts[Which]->bHidden = !bShown; }
	}

	void FClassicCauldron::BreakArms()
	{
		for (std::size_t Which = FPart::FirstArm; Which <= FPart::LastArm; ++Which) { Parts[Which]->Breaks(); }
	}

	void FClassicCauldron::MendArms()
	{
		if (ItsEye->IsDead() || ItsEye->State() == FPart::IsBroken) { return; }
		for (std::size_t Which = FPart::FirstArm; Which <= FPart::LastArm; ++Which) { Parts[Which]->Mends(); }
	}

	int32 FClassicCauldron::ArmsLeft() const
	{
		return static_cast<int32>(std::count_if(Parts.begin() + FPart::FirstArm, Parts.begin() + FPart::LastArm + 1, [](const FPart* Each) { return !Each->IsDead(); }));
	}

	void FClassicCauldron::SendFeetAway()
	{
		for (FClassicCauldronFoot* Each : Feet) { if (Each != nullptr) { Each->Leaves(); } }
	}

	void FClassicCauldron::Forget(const FClassicCharacter& Gone)
	{
		FClassicFoe::Forget(Gone);
		constexpr uint32 FreeAfter = 2;
		for (std::size_t Which = 0; Which < Feet.size(); ++Which)
		{
			if (Feet[Which] != &Gone) { continue; }
			Feet[Which] = nullptr;
			FreeFrom[Which] = World.Frame + FreeAfter;
		}
	}

	void FClassicCauldron::Loses(int32 Much)
	{
		// The last of it is never taken; with nothing left at all it falls once more.
		if (IsDead()) { Struck(nullptr); }
		else
		{
			Much = std::min(Much, Life() - 1);
			if (World.Fight != nullptr) { World.Fight->Harmed(*this, Much); }
			LifeLeft -= Much;
		}
		if (1 < Life()) { return; }
		if (ItsEye->State() != FClassicCauldronEye::Dies) { ItsEye->SetState(FClassicCauldronEye::Dies); }
		BreakArms();
		SetState(Falls);
	}

	void FClassicCauldron::Struck(FClassicCharacter*)
	{
		// Its body bears whatever strikes it: only its parts can be hurt.
		if (1 < Life()) { return; }
		BreakArms();
		if (State() != Falls) { SetState(Falls); }
	}

	void FClassicCauldron::AnimationSet()
	{
		enum EShows : int16 { Running = 0, Opening = 0x28, Closing = 0x2A, InStory = 0x46 };
		constexpr std::array<int32, 2> OnWheels{1, 2}, Told{0x47, 0x48};
		FClassicFoe::AnimationSet();
		const int16 Its = Animation();
		const bool bOnWheels = Its == Running || Its == Opening || Its == Closing;
		bHalvesShown = bOnWheels || Its == InStory;
		for (std::size_t Which = 0; Which < Halves.size(); ++Which)
		{
			if (bHalvesShown) { Halves[Which].Set((bOnWheels ? OnWheels : Told)[Which]); }
		}
		if (ItsEye == nullptr) { return; }
		for (std::size_t Which = FPart::FirstTentacle; Which < Parts.size(); ++Which) { Parts[Which]->ShowsAnew(Side); }
	}

	void FClassicCauldron::ShowOver(bool bHeld)
	{
		if (!bHalvesShown) { return; }
		for (std::size_t Which = 0; Which < Halves.size(); ++Which)
		{
			constexpr uint8 OfFirst = 2;
			ShowAlone(Halves[Which], Place, (Side < 0.0f) != bOtherWay, bHeld);
			Halves[Which].Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OfFirst + Which);
		}
	}

	void FClassicCauldron::Roll()
	{
		constexpr float Faster = 1.3333334f;
		constexpr std::array<int32, 4> ComesDown{2, 4, 6, 8};
		Push(Faster, Faster);
		Fall(Gravity, MostFall);
		if (std::ranges::any_of(ComesDown, [this](int32 Each) { return KeyBegins(Each); })) { ShakeView(Quake(60)); }
	}

	void FClassicCauldron::Run()
	{
		constexpr int32 Running = 0;
		constexpr uint32 PhozonsEvery = 128;
		Parts[FPart::Core]->bHidden = true;
		Form = EForm::Whole;
		if (Begins()) { Restart(Running); }
		Roll();
		StrikeWith(CauldronBlows[OfBody]);
		if (ItsEye->IsDead()) { SetState(Falls); }
		if (Steps() % PhozonsEvery == 0) { ItsEye->CallsPhozon(); }
	}

	void FClassicCauldron::RunOpen()
	{
		constexpr int32 Opening = 0x28, Closing = 0x2A, CoreShows = 0x29;
		constexpr int32 StaysOpen = 300;
		FPart& Inside = *Parts[FPart::Core];
		Form = EForm::Open;
		StrikeWith(CauldronBlows[OfBody]);
		if (Part() == 0)
		{
			if (Begins())
			{
				Restart(Opening);
				Inside.bHidden = false;
				Inside.Restart(CoreShows);
			}
			Inside.Place = Place;
			Roll();
			if ((Steps() <= StaysOpen && !Inside.IsDead()) || !AnimationOver()) { return; }
			Next();
		}
		if (Begins()) { Inside.bHidden = true; }
		Play(Closing);
		if (AnimationOver()) { SetState(Runs); }
	}

	void FClassicCauldron::GoDown()
	{
		enum EStage : uint8 { ComesDown, LiesStill, GetsUp, IsOver };
		constexpr int32 Falling = 0x25, FallingOpen = 0x26, GettingUp = 0x27;
		constexpr int32 StaysDown = 180;
		constexpr float Slows = 1.0f;
		Slow(Slows);
		if (Part() == ComesDown)
		{
			if (Begins())
			{
				BreakArms();
				ShowLimbs(false);
				Play(Form == EForm::Open ? FallingOpen : Falling);
			}
			if (Steps() == 0x60) { ShakeView(Quake(120)); }
			else if (Steps() == 0x128) { ShakeView({0.0f, 10.0f, 10.0f, 0.95f, 240}); }
			Parts[FPart::Core]->bHidden = true;
			Form = EForm::Whole;
			if (!AnimationOver()) { return; }
			Enter(LiesStill);
		}
		if (Part() == LiesStill)
		{
			if (Life() < 2) { Enter(IsOver); }
			else if (StaysDown < Steps()) { Enter(GetsUp); }
			else { return; }
		}
		if (Part() == GetsUp)
		{
			struct FShakes { int32 At, Steps; };
			constexpr std::array<FShakes, 5> Tremors{{{0xF0, 180}, {0x168, 120}, {0x202, 60}, {0x20E, 60}, {0x214, 60}}};
			if (Begins())
			{
				ItsEye->Mends();
				ShakeView(Quake(180));
			}
			const auto Tremor = std::ranges::find(Tremors, static_cast<int32>(Steps()), &FShakes::At);
			if (Tremor != Tremors.end()) { ShakeView(Quake(Tremor->Steps)); }
			Play(GettingUp);
			if (!AnimationOver()) { return; }
			MendArms();
			ShowLimbs(true);
			SetState(RunsOpen);
			return;
		}
		if (Begins() && ItsEye->State() != FClassicCauldronEye::Dies) { ItsEye->SetState(FClassicCauldronEye::Dies); }
	}

	void FClassicCauldron::LieThere()
	{
		constexpr int32 Lying = 0x2B;
		Parts[FPart::Core]->bHidden = true;
		Form = EForm::OnBack;
		Fall(Gravity, MostFall);
		Face(-1.0f);
		if (Begins()) { ShowLimbs(false); }
		Play(Lying);
		if (AnimationOver() && ItsEye->IsDead()) { SetState(Rises); }
		if (bFeetCome) { LetFootCome(); }
	}

	void FClassicCauldron::LetFootCome()
	{
		constexpr float FarOff = 600.0f, Beside = 1200.0f;
		std::size_t Free = 0;
		while (Free < Feet.size() && (Feet[Free] != nullptr || World.Frame < FreeFrom[Free])) { ++Free; }
		if (Her() == nullptr || OffHer() < FarOff || Free == Feet.size()) { return; }
		const float Hers = HerX();
		Feet[Free] = static_cast<FClassicCauldronFoot*>(&World.AddTo(*this, std::make_unique<FClassicCauldronFoot>(World, Flags, *this)));
		Feet[Free]->Place[0] = World.Around((Draw() & 1) == 0 ? Hers - Beside : Hers + Beside);
	}

	void FClassicCauldron::TurnUp()
	{
		constexpr int32 TurningUp = 0x49;
		if (Begins())
		{
			SendFeetAway();
			ItsEye->SetState(FClassicCauldronEye::Bursts);
			Play(TurningUp);
		}
		if (AnimationOver()) { SetState(LiesThere); }
	}

	void FClassicCauldron::Rise()
	{
		constexpr int32 Rising = 0x2C;
		if (Part() != 0) { return; }
		if (Begins()) { SendFeetAway(); }
		if (Steps() == 10) { ShakeView({0.0f, 2.0f, 2.0f, 1.01f, 300}); }
		else if (Steps() == 240 || Steps() == 600) { ShakeView(Quake(60)); }
		Play(Rising);
		if (!AnimationOver()) { return; }
		ShowLimbs(true);
		ItsEye->Mends();
		MendArms();
		SetState(Runs);
	}

	std::unique_ptr<FClassicFoe> MakeClassicCauldron(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicCauldron>(World, Flags); }
}
