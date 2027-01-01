#include "Simulation/Classic/ClassicShots.h"

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicGarden.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicSpells.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles EffectArt{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr FClassicIconFiles EffectIcon{{"EFFECT_ICON.MBS", "EFFECT_ICON.FTX"}, 0};
		constexpr FClassicKind ShotBody{.Life = 100, .Unrest = 0};
		constexpr uint8 LayerOfShots = 7;
		/** The option by which what a player lets loose spares the players, and the other side alone is cursed. */
		constexpr int32 SparesPlayers = 0x1B0;

		/** How each burst strikes and looks; in which of its steps it makes the next, how far on, and how much taller that may be. */
		constexpr FClassicSkill FlamesSkill{50, 0, 120, 0, 20, 0x10, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 15, 3, FClassicSkill::ShakesView};
		constexpr FClassicSkill PoisonSkill{40, 0, 120, 0, 20, 0x04, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 15, 3, FClassicSkill::ShakesView};
		constexpr int32 FlamesDrawing = 3, PoisonDrawing = 0x55;
		constexpr uint16 NextAt = 10;
		constexpr float NextApart = 64.0f, LeastTall = 0.75f, TallerSteps = 15.0f;
		constexpr uint32 TallerBy = 15;
		/** The burst of phozons a spell lets go: how it strikes, what it is drawn over, and how it looks (the second look: the next). */
		constexpr FClassicSkill PhozonsSkill{160, 0, 1000, 20, 4, 0x10, 10.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 15, 1, 0x1021};
		constexpr uint8 LayerOfPhozons = 0x26;
		constexpr int32 PhozonsDrawing = 0x48;

		/** How a mist looks; the steps it comes and goes in, and those it lasts between; how far it reaches; how often it curses,
		 * and by what chance (of the bits drawn, under a quarter of them). */
		constexpr int32 CursesDrawing = 0x2D, FeedsDrawing = 0x16;
		constexpr uint16 FadesFor = 30, CursesFor = 1800, FeedsFor = 600;
		constexpr float CursesWithin = 200.0f, FeedsWithin = 250.0f;
		constexpr uint32 CursesEvery = 31, CurseDrawn = 0x180, CurseUnder = 0x80;
		constexpr std::ptrdiff_t MostMists = 5;
		/** A whirl: how it strikes and looks (the second look: the next), how fast it goes, how long it lasts, and where there is
		 * no ground how long it lasts there; how many of them are about at most. */
		constexpr FClassicSkill WhirlSkill{10, 0, 0, 0, 10, 0, 10.0f, {0.0f, 0.0f}, {-5.0f, -20.0f}, 15, 1, FClassicSkill::HurtsOozes};
		constexpr int32 WhirlDrawing = 0x4B;
		constexpr float WhirlGoes = 4.0f;
		constexpr uint16 WhirlsFor = 300, WhirlsUngrounded = 10;
		constexpr std::ptrdiff_t MostWhirls = 5;
		constexpr FClassicActor::FColour Unseen{1.0f, 1.0f, 1.0f, 0.0f}, Seen{1.0f, 1.0f, 1.0f, 1.0f};

		/** The light of frost: its drawing, the steps it comes in, shines and goes in; past which its shots go out with it. Not
		 * before so many steps, and then every so many, it freezes a foe. */
		constexpr int32 FrostShows = 10;
		constexpr uint32 FrostComes = 30, FrostShines = 1200, FrostGoes = 30;
		constexpr uint16 FreezesAfter = 60, FreezesEvery = 31;

		/** What a charm shows by its number, from the first; the steps it comes and goes in, dark to seen. How long some last, how
		 * often one mends and by what share of all the life there is; the power one gives in a step. What is heard as some are
		 * cast, and as her fire is put out. */
		constexpr int32 FirstCharm = 0xC;
		constexpr std::array<int16, 20> CharmShows{0x5D, 0x5E, 0x5F, 0x31, 0x60, -1, 0x5C, 0x32, 0x5C, 0x60, 0x5F, -1, -1, 0x5D, 0x5E, 0x5F,
			0x60, 0x5C, 0x5D, 0x5E};
		constexpr uint16 CharmFades = 20;
		constexpr FClassicActor::FColour Dark{0.0f, 0.0f, 0.0f, 0.0f};
		constexpr uint16 LastsLong = 18000, HardensFor = 3600, MendsFor = 5400, LightsFor = 10800, LastsShort = 1800;
		constexpr uint16 MendsEvery = 180;
		constexpr int32 MendsShare = 20;
		constexpr float PowEachStep = 0.32f;
		constexpr int32 SoundOfCharm = 0x114, SoundOfLight = 0x11C, FireGoes = 0x117, FireOff = -3;
		/** Unseen, she darkens so far in so many steps as each part of the charm begins. */
		constexpr FClassicActor::FColour UnseenTint{0.0f, 0.0f, 0.0f, 0.50196081f};
		constexpr int32 DarkensIn = 30;

		/** What luck shows as it is with a blow: how long all stand still for it, its sound, the ring about her (the second look: the
		 * next) and the sparks; its images of her, how many and how many steps apart; the steps after which she is covered in white,
		 * shows through it, and is seen again; and what each of the players says of it. */
		constexpr int32 LuckHolds = 80, SoundOfLuck = 0x164, LuckRings = 0x45, LuckSparks = 0x61, LuckImages = 5, ImagesApart = 5;
		constexpr int32 CoveredFrom = 25, ShowsThrough = 20, ClearsFrom = CoveredFrom + ShowsThrough, Clears = 30;
		constexpr float LeftCovered = 100.0f, Uncovered = 255.0f;
		constexpr std::pair<int32, int32> LuckSaid[] = {{0x06, 0x5C}, {0x16, 0x77}, {0x1F, 0x8B}, {0x37, 0xAD}, {0x42, 0xDE}};

		/** The shadows of a blow: how many, each hidden so many steps more than the one before; their light, of the first and less
		 * for each after it, blue and the rest of it less by so much; how much of the way to her they draw in a step; and where
		 * there is no ground, the layer they are drawn in. */
		constexpr int32 ShadowsOfBlow = 3, ShadowsApart = 6, ShadowLight = 255, ShadowsDarker = 10, ShadowLess = 0x9B;
		constexpr float ShadowStays = 0.8f, ShadowDraws = 0.19999999f;
		constexpr uint8 ShadowLayerUngrounded = 4;

		/** The signs of what is worn, drawn over all by their numbers' drawings: each comes a fifth of the way to its corner in a step,
		 * smaller from so near it; lost, it bursts there with a sound; it fades at the corner in so many steps, and is gone after it. */
		constexpr FClassicArtFiles SignArt{"ONMEMORY.MBS", "ONMEMORY.FTX"};
		constexpr uint8 SignLayer = 0x30;
		constexpr int32 FirstSign = 0x20;
		constexpr std::array<int16, 23> SignShows{0x13A, 0x13C, 0x13E, 0x140, 0x142, 0x144, 0x146, 0x148, 0x15E, 0x14A, 0x14C, 0x14E,
			0x150, 0x152, 0x154, 0x156, 0x158, 0x15A, 0x15C, 0x15E, 0x160, 0x162, 0x164};
		constexpr std::array<float, 2> SignCorner{-195.0f, -180.0f};
		constexpr float SignComes = 0.2f, SignNear = 100.0f, SignSmallest = 0.75f;
		constexpr int32 SignBursts = 0x29, SoundOfLoss = 0x129;
		constexpr uint16 SignFades = 30, SignGoneAfter = 29;

		/** The orbs' drawings as they come, go round, turn (none: at once) and go, ice's and fire's; how far from her they go round
		 * and how far over her place; the steps of a round, and those they are kept for; how many are kept at once. */
		struct FOrbDrawings
		{
			int32 Comes, Round, Turns, Goes;
		};
		constexpr std::array<FOrbDrawings, 2> OrbDrawings{{{0x5C, 0x5A, -1, 0x5B}, {0x64, 0x60, 0x62, 0x63}}};
		constexpr FClassicIconFiles OrbIcon{{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0};
		constexpr float OrbsAway = 100.0f, OrbsOver = 75.0f, WholeTurn = 6.2831855f, RoundSteps = 120.0f;
		constexpr uint16 OrbsKept = 2999;
		constexpr std::size_t MostOrbs = 3;

		EClassicTeam TeamOf(const FClassicCharacter* By) { return By != nullptr ? By->WhoseSide() : EClassicTeam::Nobody; }
	}

	FClassicBursts::FClassicBursts(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter* By, EKind InKind)
		: FClassicCharacter(InWorld, InFlags, ShotBody), Of(InKind)
	{
		UseArt(World.FindArt(EffectArt));
		SetIcon(EffectIcon);
		Owner = By;
		SetTeam(TeamOf(By));
		SetLayer(Of == EKind::Phozons ? LayerOfPhozons : LayerOfShots);
		bNear = true;
		bSecondLook = Of == EKind::Phozons && By != nullptr && !ClassicSpellsLookFirst(static_cast<uint8>(By->Character()));
	}

	FClassicBursts& FClassicBursts::Burst(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter* By, EKind Kind, const FPoint& At,
		float Towards, int32 More)
	{
		auto& Made = static_cast<FClassicBursts&>(World.Add(std::make_unique<FClassicBursts>(World, Flags, By, Kind)));
		Made.Place = At;
		Made.Face(Towards);
		Made.More = More;
		return Made;
	}

	void FClassicBursts::Do()
	{
		if (Of == EKind::Phozons)
		{
			bGroundless = true;
			StrikeWith(PhozonsSkill);
			SetMeets(Meets(), static_cast<uint8>(Word(SparesPlayers) != 0 ? MetAs() | FoesBody : MetAs() & ~FoesBody));
			ChangeAnimation(bSecondLook ? PhozonsDrawing + 1 : PhozonsDrawing);
			if (AnimationOver()) { bGone = true; }
			return;
		}
		StrikeWith(Of == EKind::Flames ? FlamesSkill : PoisonSkill);
		bGrips = true;
		// The one who is played is burnt or poisoned by her own unless the option spares her; another's strike every side.
		uint8 Strikes = Meets();
		if (World.Played != Owner) { Strikes |= FoesBody | PlayersBody; }
		else if (Word(SparesPlayers) == 0) { Strikes |= PlayersBody; }
		else { Strikes &= ~PlayersBody; }
		SetMeets(static_cast<uint8>(Strikes | AnybodysMark), static_cast<uint8>(MetAs() & ~(FoesBody | PlayersBody)));
		if (Steps() == NextAt && 0 < More)
		{
			FClassicBursts& Next = Burst(World, Flags, Owner, Of, {Side * NextApart + Place[0], Place[1]}, Side, More - 1);
			Next.Scale[1] = static_cast<float>(World.Random.Next() & TallerBy) * LeastTall / TallerSteps + LeastTall;
		}
		ChangeAnimation(Of == EKind::Flames ? FlamesDrawing : PoisonDrawing);
		if (AnimationOver()) { bGone = true; }
	}

	FClassicMist::FClassicMist(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter* By, EKind InKind)
		: FClassicCharacter(InWorld, InFlags, ShotBody), Of(InKind)
	{
		UseArt(World.FindArt(EffectArt));
		SetIcon(EffectIcon);
		Owner = By;
		SetTeam(TeamOf(By));
		SetLayer(LayerOfShots);
		bNear = true;
		if (By != nullptr) { Face(By->Side); }
		if (Of == EKind::Feeds) { SetAnimation(FeedsDrawing); }
		bSecondLook = Of == EKind::Whirls && By != nullptr && !ClassicSpellsLookFirst(static_cast<uint8>(By->Character()));
	}

	FClassicMist& FClassicMist::Rise(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter* By, EKind Kind, const FPoint& At)
	{
		const auto MistOf = [](FClassicActor* const Each)
		{
			FClassicCharacter* Body = Each->AsCharacter();
			return Body != nullptr ? Body->AsMist() : nullptr;
		};
		const auto IsWhirl = [&MistOf](FClassicActor* const Each)
		{
			const FClassicMist* Mist = MistOf(Each);
			return Mist != nullptr && Mist->Of == EKind::Whirls && !Mist->bGone;
		};
		if (Kind == EKind::Whirls && MostWhirls <= std::ranges::count_if(World.Listed(), IsWhirl))
		{
			MistOf(*std::ranges::find_if(World.Listed(), IsWhirl))->bGone = true;
		}
		auto& Made = static_cast<FClassicMist&>(World.Add(std::make_unique<FClassicMist>(World, Flags, By, Kind)));
		// Whirls count among the mists, but only another mist makes the oldest of the others go.
		if (Kind != EKind::Whirls && MostMists < std::ranges::count_if(World.Listed(), MistOf))
		{
			// Each that is older than all before it goes: listed as they were made, that is the oldest.
			uint32 Oldest = 0;
			for (FClassicActor* const Each : World.Listed())
			{
				FClassicMist* Mist = MistOf(Each);
				if (Mist == nullptr || Mist->Of == EKind::Whirls || Mist->Age <= Oldest) { continue; }
				Oldest = Mist->Age;
				Mist->bGone = true;
			}
		}
		Made.Place = At;
		return Made;
	}

	void FClassicMist::Do()
	{
		enum : uint8 { Comes, Stays, Goes };
		++Age;
		if (Part() == Comes)
		{
			if (Begins())
			{
				SetTint(Unseen, 0);
				SetTint(Seen, FadesFor);
			}
			if (FadesFor < Steps()) { Enter(Stays); }
		}
		if (Part() == Stays && bEnds) { Enter(Goes); }
		if (Part() == Goes)
		{
			if (Begins())
			{
				SetTint(Seen, 0);
				SetTint(Unseen, FadesFor);
			}
			if (FadesFor < Steps()) { bGone = true; }
		}
		if (Of == EKind::Curses) { Curses(); }
		else if (Of == EKind::Feeds) { Feeds(); }
		else { Whirls(); }
		if (World.Area == ClassicArea::Groundless && Landed()) { bGone = true; }
	}

	void FClassicMist::Curses()
	{
		bGrips = true;
		if ((Steps() & CursesEvery) == 0)
		{
			const bool bOtherSide = Word(SparesPlayers) != 0;
			const std::vector<FClassicActor*>& Cast = World.Listed();
			for (std::size_t Index = 0; Index < Cast.size(); ++Index)
			{
				FClassicCharacter* Body = Cast[Index]->AsCharacter();
				if (Body == nullptr || Body == this || CursesWithin <= std::fabs(Body->Place[0] - Place[0])) { continue; }
				const bool bSide = bOtherSide ? (IsPlayers() ? Body->IsFoes() : Body->IsPlayers()) : Body->IsPlayers() || Body->IsFoes();
				if (!bSide || Body->bGone || Body->IsDead() || Body->Ailment(EClassicAilment::Curse) != 0) { continue; }
				if ((World.Luck.Next() & CurseDrawn) < CurseUnder) { Body->Worsen(EClassicAilment::Curse, 1); }
			}
		}
		ChangeAnimation(CursesDrawing);
		if (CursesFor < Steps()) { bEnds = true; }
	}

	void FClassicMist::Whirls()
	{
		bGrips = true;
		StrikeWith(WhirlSkill);
		// As the bursts of a mix: it strikes her own only without the option that spares the players.
		uint8 Strikes = Meets();
		if (World.Played != Owner) { Strikes |= FoesBody | PlayersBody; }
		else if (Word(SparesPlayers) == 0) { Strikes |= PlayersBody; }
		else { Strikes &= ~PlayersBody; }
		SetMeets(static_cast<uint8>(Strikes | AnybodysMark), MetAs());
		Speed[0] = Side * WhirlGoes;
		ChangeAnimation(bSecondLook ? WhirlDrawing + 1 : WhirlDrawing);
		const bool bLost = World.Area == ClassicArea::Groundless && WhirlsUngrounded <= ++Ungrounded;
		if (bLost || WhirlsFor < Steps()) { bEnds = true; }
	}

	void FClassicMist::Feeds()
	{
		for (FClassicActor* const Each : World.Listed())
		{
			FClassicCharacter* Body = Each->AsCharacter();
			if (Body != nullptr && Body != this && Body->IsTree() && std::fabs(Body->Place[0] - Place[0]) < FeedsWithin)
			{
				static_cast<FClassicTree*>(Body)->IsFed();
			}
		}
		if (FeedsFor < Steps()) { bEnds = true; }
	}

	FClassicFrost::FClassicFrost(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By)
		: FClassicCharacter(InWorld, InFlags, ShotBody)
	{
		UseArt(World.FindArt(EffectArt));
		SetIcon(EffectIcon);
		Owner = &By;
		SetTeam(By.WhoseSide());
		SetLayer(LayerOfShots);
		bNear = true;
		// Nobody holds it still.
		bBody = false;
	}

	FClassicFrost& FClassicFrost::Pour(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By)
	{
		return static_cast<FClassicFrost&>(World.Add(std::make_unique<FClassicFrost>(World, Flags, By)));
	}

	void FClassicFrost::Do()
	{
		if (Begins()) { Lights(); }
		if (FreezesAfter < Steps() && (Steps() & FreezesEvery) == 0) { Freezes(); }
		// The light is seen to have gone out in the step after it did.
		if (FrostComes + FrostShines + FrostGoes < World.FrostShone) { bGone = true; }
		if (Light == World.FrostLights && !World.IsHalted()) { ShinesOn(); }
	}

	void FClassicFrost::Lights()
	{
		std::erase_if(World.Effects, [](const FClassicEffect& Each) { return Each.bFrost; });
		FClassicEffect Made = World.EffectOf(FrostShows);
		Made.Of = this;
		Made.bOnView = Made.bFrost = true;
		Made.bEndsAtMark = false;
		Made.FadeLight(true, FrostComes);
		World.Effects.push_back(std::move(Made));
		Light = ++World.FrostLights;
		World.FrostShone = 0;
	}

	void FClassicFrost::Freezes()
	{
		for (FClassicActor* const Each : World.Listed())
		{
			FClassicCharacter* Body = Each->AsCharacter();
			if (Body == nullptr || Body == Owner || Body->IsDead() || Body->NatureMinds(EClassicAilment::Freeze) || !Body->IsFoes()
				|| Body->IsUnstruck() || Body->Ailment(EClassicAilment::Freeze) != 0)
			{
				continue;
			}
			Body->Worsen(EClassicAilment::Freeze, 1);
			return;
		}
	}

	void FClassicFrost::ShinesOn()
	{
		if (World.FrostShone == FrostComes + FrostShines)
		{
			for (FClassicEffect& Each : World.Effects)
			{
				if (Each.bFrost) { Each.FadeLight(false, FrostGoes); }
			}
		}
		++World.FrostShone;
	}

	FClassicCharm::FClassicCharm(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, int32 InNumber)
		: FClassicCharm(InWorld, InFlags, On, InNumber, &EffectArt, CharmShows[static_cast<std::size_t>(InNumber - FirstCharm)])
	{
		SetIcon(EffectIcon);
		SetLayer(LayerOfShots);
		bNear = true;
	}

	FClassicCharm::FClassicCharm(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, int32 InNumber,
		const FClassicArtFiles* Art, int32 Drawing)
		: FClassicCharacter(InWorld, InFlags, ShotBody), Of(InNumber)
	{
		Owner = &On;
		SetTeam(On.WhoseSide());
		if (Art == nullptr) { return; }
		UseArt(World.FindArt(*Art));
		SetAnimation(Drawing);
	}

	FClassicCharm& FClassicCharm::Cast(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& On, int32 Number)
	{
		auto& Made = static_cast<FClassicCharm&>(World.Add(std::make_unique<FClassicCharm>(World, Flags, On, Number)));
		On.TakeCharm(Made);
		if (Number == ClassicCharm::Cools && On.Ailment(EClassicAilment::Flame) != 0)
		{
			On.Sounds(FireGoes);
			On.Worsen(EClassicAilment::Flame, FireOff);
		}
		else if (Number == ClassicCharm::HalvesHurt || Number == ClassicCharm::FillsPow || Number == ClassicCharm::Doubles || Number == ClassicCharm::Shadows)
		{
			On.Sounds(SoundOfCharm);
		}
		else if (Number == ClassicCharm::LightsTheDark) { On.Sounds(SoundOfLight); }
		return Made;
	}

	void FClassicCharm::Do()
	{
		enum : uint8 { Comes, Stays, Goes };
		Stance.bUntouched = bGroundless = true;
		if (Owner != nullptr)
		{
			// About the middle of what is drawn of whom it works on, and let alone with them.
			std::array<float, 4> Span{};
			Owner->Picture.Sprite.MeasureBounds(Span);
			Place = {(Span[0] + Span[2]) * 0.5f + Owner->Place[0], (Span[1] + Span[3]) * 0.5f + Owner->Place[1]};
			bHidden = Owner->IsLetAlone();
		}
		if (Part() == Comes)
		{
			if (Begins())
			{
				SetTint(Dark, 0);
				SetTint(Seen, CharmFades);
			}
			if (CharmFades <= Steps()) { Enter(Stays); }
		}
		if (Part() == Stays && bEnds) { Enter(Goes); }
		if (Part() == Goes)
		{
			if (Begins())
			{
				SetTint(Seen, 0);
				SetTint(Dark, CharmFades);
			}
			// Faded, it dies as a body does, blinking a while before it is gone.
			if (CharmFades <= Steps()) { Leave(0, 0); }
		}
		Works();
	}

	void FClassicCharm::Works()
	{
		const auto Lasts = [this](uint16 For)
		{
			if (For <= Steps()) { WearsOff(); }
		};
		switch (Of)
		{
			case ClassicCharm::Cools:
			case ClassicCharm::Warms:
			case ClassicCharm::FeedsMore: return Lasts(LastsLong);
			case ClassicCharm::HalvesHurt:
				if (Owner != nullptr) { Owner->StaysSteady(); }
				return Lasts(HardensFor);
			case ClassicCharm::Mends:
				if (Owner != nullptr && Steps() % MendsEvery == 0 && !Owner->IsDead()) { Owner->Mend(std::max(Owner->MostLife() / MendsShare, 1), false); }
				return Lasts(MendsFor);
			case ClassicCharm::LightsTheDark:
				if (LightsFor <= Steps() && Owner != nullptr) { Owner->EndsSound(SoundOfLight); }
				return Lasts(LightsFor);
			case ClassicCharm::FillsPow:
				if (Owner != nullptr && Owner == World.Played) { Owner->TakesPow(PowEachStep); }
				return Lasts(LastsShort);
			case ClassicCharm::Unseen:
				if (Owner != nullptr && Darkened != Part())
				{
					Darkened = Part();
					Owner->SetTint(UnseenTint, DarkensIn);
				}
				return Lasts(LastsShort);
			case ClassicCharm::Doubles:
			case ClassicCharm::Shadows: return Lasts(LastsShort);
			default: return;
		}
	}

	FClassicWornSign& FClassicWornSign::Show(FClassicWorld& World, const FClassicFlags& Flags, FClassicPlayer& On, int32 Number, const FPoint& From)
	{
		auto& Made = static_cast<FClassicWornSign&>(World.Add(std::make_unique<FClassicWornSign>(World, Flags, On, Number)));
		On.TakeCharm(Made);
		Made.Place = From;
		return Made;
	}

	FClassicWornSign::FClassicWornSign(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicPlayer& On, int32 InNumber)
		: FClassicCharm(InWorld, InFlags, On, InNumber, &SignArt,
			FirstSign <= InNumber && InNumber - FirstSign < static_cast<int32>(SignShows.size()) ? SignShows[static_cast<std::size_t>(InNumber - FirstSign)] : -1),
		Wearer(On)
	{
		Layer = SignLayer;
		bBody = false;
		bLeftBe = true;
	}

	void FClassicWornSign::Do()
	{
		enum : uint8 { Shows, Fades };
		Stance.bUntouched = true;
		Layer = SignLayer;
		if (Part() == Shows)
		{
			const float Across = SignCorner[0] - Place[0], Down = SignCorner[1] - Place[1];
			const float Away = std::sqrt(Across * Across + Down * Down);
			const float Size = SignNear <= Away ? 1.0f : Away * 0.25f / SignNear + SignSmallest;
			Scale = {Size, Size};
			Place = {Across * SignComes + Place[0], Down * SignComes + Place[1]};
			// What she wore is lost: the sign bursts and goes.
			if (!Ends() && (Owner == nullptr || Wearer.Worn() == nullptr))
			{
				FClassicEffect Burst = World.EffectOf(SignBursts);
				Burst.Place = Place;
				Burst.Picture.Sprite.DisplayList = SignLayer;
				World.Effects.push_back(std::move(Burst));
				Sounds(SoundOfLoss);
				WearsOff();
			}
			if (!Ends()) { return; }
			Enter(Fades);
		}
		if (Begins())
		{
			SetTint(Seen, 0);
			SetTint(Unseen, SignFades);
		}
		Scale = {SignSmallest, SignSmallest};
		Place = SignCorner;
		if (SignGoneAfter < Steps()) { bGone = true; }
	}

	FClassicOrb::FClassicOrb(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By, EKind InKind)
		: FClassicCharacter(InWorld, InFlags, ShotBody), Of(InKind)
	{
		UseArt(World.FindArt(SignArt));
		SetIcon(OrbIcon);
		Owner = &By;
		SetTeam(By.WhoseSide());
		SetLayer(LayerOfShots);
		bNear = true;
		bOtherWay = Of == EKind::Flames;
	}

	FClassicOrb::~FClassicOrb()
	{
		// Taken away, it leaves its keeper's count; the last to leave takes the keeper with it.
		if (Keeper == nullptr) { return; }
		std::erase(Keeper->Orbs, this);
		if (Keeper->Orbs.empty()) { Keeper->bGone = true; }
	}

	void FClassicOrb::Do()
	{
		GoesRound();
		if (bSpent) { bGone = true; }
	}

	void FClassicOrb::GoesRound()
	{
		enum : uint8 { Comes, Round, Goes, Turns };
		const FOrbDrawings& Drawings = OrbDrawings[static_cast<std::size_t>(Of)];
		// No box of its own is ever laid, and the ground never takes it.
		Stance.bUntouched = bGroundless = true;
		if (Part() == Comes)
		{
			ChangeAnimation(Drawings.Comes);
			if (AnimationOver()) { Enter(Round); }
		}
		if (Part() == Round)
		{
			ChangeAnimation(Drawings.Round);
			if (Owner != nullptr && Owner->Side != Side) { Enter(Turns); }
			if (bGoes) { Enter(Goes); }
		}
		if (Part() == Turns)
		{
			if (Begins() && Owner != nullptr) { Face(Owner->Side); }
			if (0 <= Drawings.Turns) { ChangeAnimation(Drawings.Turns); }
			if (Drawings.Turns < 0 || AnimationOver()) { Enter(Round); }
			return;
		}
		if (Part() != Goes) { return; }
		ChangeAnimation(Drawings.Goes);
		if (AnimationOver()) { bGone = true; }
	}

	FClassicOrbs* FClassicOrbs::Pour(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, FClassicOrb::EKind Kind)
	{
		auto* Keeper = static_cast<FClassicOrbs*>(By.CharmOf(ClassicCharm::Orbs));
		if (Keeper != nullptr && Keeper->Holds != Kind)
		{
			while (!Keeper->Orbs.empty()) { Keeper->Spend(); }
			By.LoseCharm(*Keeper);
			Keeper->bGone = true;
			Keeper = nullptr;
		}
		if (Keeper == nullptr)
		{
			Keeper = &static_cast<FClassicOrbs&>(World.Add(std::make_unique<FClassicOrbs>(World, Flags, By, Kind)));
			By.TakeCharm(*Keeper);
		}
		if (MostOrbs <= Keeper->Orbs.size()) { return nullptr; }
		auto& Orb = static_cast<FClassicOrb&>(World.Add(std::make_unique<FClassicOrb>(World, Flags, By, Kind)));
		Orb.Keeper = Keeper;
		Keeper->Orbs.push_back(&Orb);
		return Keeper;
	}

	FClassicOrbs::FClassicOrbs(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, FClassicOrb::EKind InKind)
		: FClassicCharm(InWorld, InFlags, On, ClassicCharm::Orbs, nullptr, -1), Holds(InKind)
	{
		SetLayer(LayerOfShots);
		bNear = true;
		// No body: the halt of a blow does not hold it, and the orbs go on round her.
		bBody = false;
	}

	FClassicOrbs::~FClassicOrbs()
	{
		for (FClassicOrb* Each : Orbs)
		{
			Each->Keeper = nullptr;
			Each->bSpent = true;
		}
	}

	void FClassicOrbs::TakeBlow(FClassicCharacter& By)
	{
		By.Worsen(Holds == FClassicOrb::EKind::Ice ? EClassicAilment::Freeze : EClassicAilment::Flame, 1);
		Spend();
	}

	void FClassicOrbs::Spend()
	{
		if (Orbs.empty()) { return; }
		FClassicOrb& First = *Orbs.front();
		Orbs.erase(Orbs.begin());
		First.Keeper = nullptr;
		if (Orbs.empty()) { bGone = true; }
		First.bSpent = true;
	}

	void FClassicOrbs::Do()
	{
		Stance.bUntouched = bGroundless = true;
		if (Orbs.empty())
		{
			bGone = true;
			return;
		}
		if (Owner != nullptr)
		{
			const FPoint Her = Owner->Place;
			const float Count = static_cast<float>(static_cast<int32>(Orbs.size())), Over = Her[1] - OrbsOver;
			for (std::size_t Index = 0; Index < Orbs.size(); ++Index)
			{
				const float Angle = static_cast<float>(static_cast<int32>(Index)) * WholeTurn / Count + static_cast<float>(Steps()) * WholeTurn / RoundSteps;
				Orbs[Index]->Place = {Cosf(Angle) * OrbsAway + Her[0], Sinf(Angle) * OrbsAway + Over};
			}
		}
		if (OrbsKept < Steps())
		{
			for (FClassicOrb* Each : Orbs) { Each->bGoes = true; }
		}
	}

	void FClassicLuck::Strike(FClassicWorld& World, const FClassicFlags& Flags, FClassicPlayer& Her)
	{
		auto& Made = static_cast<FClassicLuck&>(World.Add(std::make_unique<FClassicLuck>(World, Flags, Her)));
		Her.TakeCharm(Made);
	}

	FClassicLuck::FClassicLuck(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& Her)
		: FClassicCharm(InWorld, InFlags, Her, ClassicCharm::Luck, nullptr, 0)
	{
	}

	void FClassicLuck::Do()
	{
		enum : uint8 { Comes, Stays };
		Stance.bUntouched = bGroundless = true;
		if (Owner != nullptr)
		{
			bHidden = Owner->IsLetAlone();
			Owner->StaysSteady();
		}
		if (Part() == Comes)
		{
			if (Begins()) { Shines(); }
			Enter(Stays);
		}
		if (Ends()) { Leave(0, 0); }
	}

	void FClassicLuck::Shines()
	{
		if (Owner == nullptr) { return; }
		const auto Says = std::ranges::find(LuckSaid, static_cast<int32>(Owner->Character()), &std::pair<int32, int32>::first);
		if (Owner == World.Played && Says != std::end(LuckSaid))
		{
			// Each has only the one thing to say, and yet it is drawn from the game's numbers.
			(void)Draw();
			Owner->Sounds(Says->second);
		}
		World.HoldAll(LuckHolds);
		const FPoint About = Owner->Middle();
		Sounds(SoundOfLuck);
		const bool bFirst = ClassicSpellsLookFirst(static_cast<uint8>(Owner->Character()));
		for (int32 Image = 0; Image < LuckImages; ++Image) { World.Effects.push_back(FClassicEffect::ImageOf(*Owner, ImagesApart * Image, About[1], bFirst)); }
		for (const int32 Shows : {bFirst ? LuckRings : LuckRings + 1, LuckSparks})
		{
			FClassicEffect Light = World.EffectOf(Shows);
			Light.Of = Owner;
			Light.Place = About;
			Light.bRunsHeld = true;
			Light.Picture.Sprite.DisplayList = Owner->Layer;
			World.Effects.push_back(std::move(Light));
		}
	}

	void FClassicLuck::Prepare(bool bHeld)
	{
		FClassicCharm::Prepare(bHeld);
		if (Owner == nullptr) { return; }
		// She is drawn before it is: what it does to her now is seen with the next step.
		switch (LuckHolds - World.HoldsAllFor())
		{
			case CoveredFrom:
				Owner->Cover.bOn = true;
				Owner->Cover.Colour = {255, 255, 255, 255};
				Owner->Cover.FadeTo(Uncovered, 0);
				Owner->Cover.FadeTo(LeftCovered, ShowsThrough);
				break;
			case ClearsFrom: Owner->Cover.FadeTo(Uncovered, Clears); break;
			case ClearsFrom + Clears:
				Owner->Cover.FadeTo(Uncovered, 0);
				Owner->Cover.bOn = false;
				break;
			default: break;
		}
	}

	void FClassicShadow::Follow(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& Her, int32 Animation, const FClassicSkill* Skill)
	{
		for (int32 Each = 0; Each < ShadowsOfBlow; ++Each)
		{
			auto& Made = static_cast<FClassicShadow&>(World.AddTo(Her, std::make_unique<FClassicShadow>(World, Flags, Her, Animation, Skill, ShadowsApart * (Each + 1))));
			const int32 Light = ShadowLight - ShadowsDarker * Each;
			const float Rest = static_cast<float>((Light - ShadowLess) & 0xFE) / 255.0f;
			Made.SetTint({Rest, Rest, static_cast<float>(Light) / 255.0f, 1.0f}, 0);
		}
	}

	FClassicShadow::FClassicShadow(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& Her, int32 InAnimation,
		const FClassicSkill* InSkill, int32 InHidden)
		: FClassicCharacter(InWorld, InFlags, ShotBody), Shows(InAnimation), Blow(InSkill), Hidden(InHidden)
	{
		Owner = &Her;
		UseArt({Her.Picture.Sprite.Set, Her.Picture.Picture});
		Layer = Her.Layer;
		SetTeam(Her.WhoseSide());
		TakesAfter(Her);
		Place = Her.Place;
		Face(Her.Side);
	}

	void FClassicShadow::Do()
	{
		bGroundless = true;
		Stance.bUnhurt = Stance.bPassesThrough = true;
		Stance.bHarmless = Blow == nullptr;
		Speed = {0.0f, 0.0f};
		if (World.Area == ClassicArea::Groundless) { SetLayer(ShadowLayerUngrounded); }
		if (Owner == nullptr || Owner->bGone)
		{
			bGone = true;
			return;
		}
		bHidden = 0 < Hidden;
		if (bHidden)
		{
			--Hidden;
			return;
		}
		Place = {Place[0] * ShadowStays + Owner->Place[0] * ShadowDraws, Place[1] * ShadowStays + Owner->Place[1] * ShadowDraws};
		if (Blow != nullptr) { StrikeWith(*Blow); }
		ChangeAnimation(Shows);
		if (AnimationOver()) { bGone = true; }
	}
}
