#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicGarden.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles ItemArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr float Slows = 1.0f;
		/** So long a frog holds what it takes out, and she stands when she has put her bag away. */
		constexpr uint16 FrogTakesFor = 20, StandsFor = 3;
		/** The phozons stored that count as one where spells are paid. */
		constexpr int32 PhozonsInStock = 100;
		/** What is taken out of a bag leaves its place free; the button held is as good as pressed again. */
		constexpr int32 PlacesKept = 0x1A4, QuickHands = 0x1A8;
		/** Past so many steps of her drinking a draught is down; drinking on she waits a little; and what is heard. */
		constexpr uint16 DrinksFor = 60, DrinksOnAfter = 9;
		/** She falls on as she drinks. */
		constexpr float FallsBy = 0.7f, FallsAtMost = 32.0f;
		constexpr int32 Gulps = 0x120, PoisonGoes = 0x117;
		/** The drawings after the one a mix is drunk with: as it is drunk, and as she has it to her lips. */
		constexpr int32 DrunkOut = 1, AtHerLips = 2;
		/** The mixes drunk, by what they do: the poison off; much life back, some; the frog; or a charm on her (cools her, more
		 * tries for what foes leave, half the hurt, mends a while, power, the last blow, warms her, more learnt of what she eats). */
		enum EMix : int32 { CuresPoison = 0, Cools = 2, MendsMuch = 4, MendsSome = 7, LeavesMore = 11, MakesFrog = 12, HalvesHurt = 15,
			MendsAWhile = 17, FillsPow = 20, LastBlow = 21, Warms = 22, FeedsMore = 24 };
		constexpr int32 MuchLife = 1000, SomeLife = 200, PoisonOff = -3;

		/** A bottle poured is ready once its drawing is over, or after so many steps at most; the circle about the view, and the
		 * light after it, each gone at its mark. */
		constexpr int32 ReadyAfter = 59, CircleShows = 0x72, LightShows = 0x6F;
		/** The mixes poured, by what they do. */
		enum EPouredMix : int32 { Freezes = 1, WiltsFoes = 3, OrbsOfFire = 5, OrbsOfIce = 8, TurnsThings = 9, LightsTheDark = 18, LetsPhozonsGo = 23,
			TurnsClockBack = 25 };
		/** What all that lies about becomes, by the step it is poured in. */
		constexpr std::array<uint16, 14> ThingsTurnInto{0x45, 0x46, 0x47, 0x3C, 5, 8, 0xB, 0x6A, 4, 7, 0xA, 0xE, 0x11, 0x1E};
		constexpr int32 PhozonsPoured = 15, OrbsPoured = 3;
		/** Two that are thrown, by what they leave, which are put down in fewer places than the rest. */
		constexpr int32 ScattersCoins = 6, LeavesFeeding = 16;
		/** The mix thrown for an ooze of hers is put down instead while so many oozes are about. */
		constexpr int32 LeavesOoze = 14, MostOozes = 8;

		/** What is worn, from the first thing worn on: the numbers of the charms it works as. */
		constexpr uint8 FirstWorn = 0x1C;
		constexpr std::array<int32, 23> WornCharms{0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E,
			0x31, 0x32, 0x33, 0x34, 0x35, 0x2F, 0x30, 0x36};
		constexpr int32 SoundOfWearing = 0x12A;
		/** What she reads shines white as she holds it up, a half and then nothing in so many steps; it is told her so long, by its
		 * line (the map's its own) before it is kept. */
		constexpr float Shining = 128.0f, Shone = 255.0f;
		constexpr int32 ShinesFor = 60;
		constexpr uint16 ReadFor = 90;
		constexpr int32 SaysRead = 2, SaysMap = 9;

		bool IsThrownHere(const FClassicCarried& What, const FClassicWorld& World)
		{
			const int32 Mix = What.Mix();
			if (Mix == LeavesOoze && MostOozes <= ClassicOozesAbout(World)) { return false; }
			return Mix < 0 || FClassicItem::WorksThrown(Mix);
		}

		bool IsPouredHere(const FClassicCarried& What)
		{
			const int32 Mix = What.Mix();
			return Mix == Freezes || Mix == WiltsFoes || Mix == OrbsOfFire || Mix == OrbsOfIce || Mix == TurnsThings || Mix == LightsTheDark
				|| Mix == LetsPhozonsGo || Mix == TurnsClockBack;
		}

		/** The steps a picture's animation takes until it is over. */
		int32 StepsToOver(FClassicPicture Probe)
		{
			constexpr int32 Longest = 10000;
			for (int32 Steps = 1; Steps < Longest; ++Steps)
			{
				Probe.Sprite.Step(nullptr);
				if (Probe.Over()) { return Steps; }
			}
			return Longest;
		}

		int32 StepsToOver(const FClassicArt& Art, int32 Animation)
		{
			FClassicPicture Probe;
			Probe.Use(Art);
			Probe.Set(Animation);
			return StepsToOver(std::move(Probe));
		}

		bool IsDrunkHere(const FClassicCarried& What)
		{
			switch (What.Mix())
			{
				case CuresPoison:
				case Cools:
				case MendsMuch:
				case MendsSome:
				case LeavesMore:
				case MakesFrog:
				case HalvesHurt:
				case MendsAWhile:
				case FillsPow:
				case LastBlow:
				case Warms:
				case FeedsMore: return true;
				default: return false;
			}
		}
	}

	bool FClassicPlayer::AsksBag()
	{
		const bool bAsks = OnGround() && !IsBerserk() && (Bearer == nullptr || Bearer->bIsFooting) && Pad.Pressed(EClassicButton::Bag);
		bLetPass = bLetPass || bAsks;
		return bAsks;
	}

	bool FClassicPlayer::AsksForBoard() const { return Pad.Pressed(EClassicButton::Mixing); }

	void FClassicPlayer::AfterAll()
	{
		if (Emptied != nullptr && EmptiedIn != World.Frame)
		{
			Bags.TakeOut(*Emptied, Flags.Word(PlacesKept) != 0);
			Emptied = nullptr;
		}
		// Where she mixes stands beside her hand on the screen, and follows it while her picture shows one.
		const FPoint Seen = World.OnScreen ? World.OnScreen({World.Around(Place[0]), Place[1]}) : FPoint{};
		const float Way = Side <= 0.0f ? -1.0f : 1.0f;
		const auto Beside = [&](const FPoint& Hand) { return FPoint{Seen[0] + Way * Hand[0], Seen[1] + Hand[1]}; };
		Looking.Step({Bags, Purse, Pad, Flags, Side, World.Sounds, World.Fight, World, Beside(Moves().Looking),
			MarkedPoint() ? std::optional<FPoint>(Beside(OwnMoves().Mixing)) : std::nullopt, Layer, Sorting});
		Sorting.Step({Bags, Pad, Flags, World, [this](const FClassicCarried& What)
		{
			// Emptied out of a bag it comes down somewhere about her.
			constexpr uint32 About = 0xFF;
			constexpr float ToHerLeft = 127.0f;
			if (What.bWorn) { TakeOff(); }
			FClassicItem& Fallen = FClassicItem::PutDown(World, Flags, What, Place);
			Fallen.Place[0] = static_cast<float>(Draw() & About) + Place[0] - ToHerLeft;
			Fallen.bStands = !What.bAloft;
		}, [this](const FClassicCarried& Thing) { OpensThing(Thing); }});
		Choosing.Step({Pad, Stock() / PhozonsInStock, World.Sounds});
		if (0 < Life() && World.Fight != nullptr && Pad.Pressed(EClassicButton::Stats)) { World.Fight->AsksHowSheStands(); }
	}

	void FClassicPlayer::TakesInHand()
	{
		bInHand = true;
		bLetGo = false;
		Hand = MarkedPoint().value_or(Hand);
	}

	std::optional<FClassicCarried> FClassicPlayer::TakesOut()
	{
		bInHand = false;
		HeldSide = 1.0f;
		HeldShows = -1;
		return Bags.Now().TakeOut(Flags.Word(PlacesKept) != 0);
	}

	EClassicUse FClassicPlayer::UsedHere(const FClassicCarried& What) const
	{
		using enum EClassicUse;
		const EClassicUse How = What.How();
		const int32 Mix = What.Mix();
		const bool bHome = IsAtHome(), bOpen = World.Fight != nullptr && World.Fight->AreDoorsOpen();
		if (Mix == ScattersCoins || Mix == TurnsThings || (!bHome && (Mix == LeavesFeeding || Mix == LetsPhozonsGo))) { return How; }
		const bool bOut = How == Thrown || How == ThrownStraight || How == Poured;
		return (bHome && (bOut || How == Planted)) || (bOpen && bOut) ? PutDown : How;
	}

	void FClassicPlayer::Uses(EClassicUse How)
	{
		switch (How)
		{
			case EClassicUse::Eaten: return SetState(ClassicDoes::Eats);
			case EClassicUse::Drunk: return SetState(IsDrunkHere(*InHand()) ? ClassicDoes::Drinks : ClassicDoes::PutsDown);
			case EClassicUse::Poured: return SetState(IsPouredHere(*InHand()) ? ClassicDoes::Pours : ClassicDoes::PutsDown);
			case EClassicUse::Thrown:
			case EClassicUse::ThrownStraight: return SetState(IsThrownHere(*InHand(), World) ? ClassicDoes::Throws : ClassicDoes::PutsDown);
			// A seed goes in the ground only where another tree has room to grow, and never in a ground that holds nothing nor in a body.
			case EClassicUse::Planted:
			{
				const bool bGrows = World.Area != ClassicArea::Groundless && Bearer == nullptr && FClassicTree::MayPlant(World, *InHand());
				return SetState(bGrows ? ClassicDoes::Plants : ClassicDoes::PutsDown);
			}
			case EClassicUse::Worn: return SetState(ClassicDoes::PutsOn);
			case EClassicUse::Opened: return SetState(ClassicDoes::TakesBag);
			default: return SetState(ClassicDoes::PutsDown);
		}
	}

	void FClassicPlayer::OpensBag(FClassicItemRing::EMode For)
	{
		// At a seller's the others go on, and whatever she answers she closes it and stands by.
		const bool bUses = For == FClassicItemRing::EMode::Uses;
		enum : uint8 { Looks, HasDone };
		enum : uint8 { Opens, Waits, Chooses, Closes, TakesOut, Holds };
		if (Part() == Looks)
		{
			const auto [Opening, LookingIn, Closing, TakingOut, Holding] = Moves().Bag;
			Stop();
			Stance.bUnhurt = bLetPass = true;
			if (Beat() == Opens)
			{
				if (BeatBegins() && bUses) { World.HoldOthers(); }
				Play(Opening);
				if (AnimationOver())
				{
					Looking.Ask(For);
					EnterBeat(Waits);
				}
			}
			if (Beat() == Waits)
			{
				Play(LookingIn);
				if (Looking.IsOpen()) { EnterBeat(Chooses); }
			}
			if (Beat() == Chooses)
			{
				Play(LookingIn);
				if (Looking.IsAnswered()) { EnterBeat(!bUses || Looking.Answer() == FClassicItemRing::EAnswer::Leaves ? Closes : TakesOut); }
			}
			if (Beat() == Closes)
			{
				Play(Closing);
				if (AnimationOver() ? Looking.IsShut() : OverOrTurns())
				{
					if (!bUses) { return SetState(ClassicDoes::AtSeller); }
					World.LetOthersGo();
					SetState(ClassicDoes::OpensBag);
					Enter(HasDone);
				}
			}
			else if (Beat() == TakesOut)
			{
				TakesInHand();
				Play(TakingOut);
				if (AnimationOver() || (IsFrog() && FrogTakesFor <= BeatSteps())) { EnterBeat(Holds); }
			}
			if (Beat() == Holds)
			{
				Play(Holding);
				TakesInHand();
				Uses(Looking.Answer() == FClassicItemRing::EAnswer::PutsDown ? EClassicUse::PutDown : UsedHere(*Bags.Now().InHand()));
				return;
			}
		}
		if (Part() != HasDone) { return; }
		Play(Moves().Stands);
		if (StandsFor <= Steps()) { SetState(ClassicDoes::Stands); }
	}

	bool FClassicPlayer::DropsIt()
	{
		Slow(Slows);
		if (OnGround()) { return false; }
		LosesIt(nullptr);
		SetState(ClassicDoes::Falls);
		return true;
	}

	void FClassicPlayer::Swallows()
	{
		FClassicCarried& What = *InHand();
		const auto [ChewedFor, Life, Knowledge] = What.Bite();
		bBitten = false;
		Mend(Life);
		Learn(ELearns::Life, Knowledge);
		if (!What.IsLeft()) { TakesOut(); }
	}

	void FClassicPlayer::LosesIt(const FClassicCharacter* By)
	{
		if (InHand() == nullptr) { return; }
		// What she has begun on does its work at once; a bottle left with nothing in it is gone.
		if (std::exchange(bBitten, false) && Ailment(EClassicAilment::Curse) == 0)
		{
			if (InHand()->Mix() < 0) { Swallows(); }
			else
			{
				FClassicCarried& What = *InHand();
				DrinksDown(What);
				if (What.Grade == 0)
				{
					Emptied = &What;
					EmptiedIn = World.Frame;
					bInHand = false;
					HeldSide = 1.0f;
					HeldShows = -1;
				}
			}
		}
		if (InHand() != nullptr) { FClassicItem::StruckOut(World, Flags, *TakesOut(), Hand, By); }
	}

	void FClassicPlayer::Eats()
	{
		enum : uint8 { Turns, Takes, Chews, HasDone };
		const auto [Biting, Chewing, Ending] = Moves().Eats;
		if (DropsIt()) { return; }
		if (Part() == Turns)
		{
			World.LetOthersGo();
			Next();
		}
		if (Part() == Takes)
		{
			TakesInHand();
			if (Begins())
			{
				Play(Biting);
				HeldSide = InHand()->LooksTo(Side);
			}
			if (AnimationSteps() == Moves().BitesAt)
			{
				InHand()->IsBitten();
				bBitten = true;
			}
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Chews)
		{
			TakesInHand();
			Play(Chewing);
			const int32 Chewed = IsUnder(ClassicWorn::Swallows) ? 0 : InHand()->Bite().ChewedFor;
			if (Chewed < AnimationSteps() && AnimationOver())
			{
				const bool bMore = 1 <= Pad.Haste(EClassicButton::Take) || (Flags.Word(QuickHands) != 0 && Pad.Held(EClassicButton::Take));
				Swallows();
				if (bMore && InHand() != nullptr && InHand()->How() == EClassicUse::Eaten) { return SetState(ClassicDoes::Eats); }
				Next();
			}
		}
		if (Part() != HasDone) { return; }
		bInHand = false;
		HeldSide = 1.0f;
		Play(Ending);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::Drinks()
	{
		enum : uint8 { Readies, Sips, Finishes, HasDone };
		enum : uint8 { Lifts, Sipping, SipsOn, Waits };
		const auto [Drinking, Swallowing, Ending] = Moves().Drinks;
		Fall(FallsBy, FallsAtMost);
		Slow(Slows);
		FClassicCarried* What = InHand();
		if (What == nullptr && Part() != HasDone) { Enter(HasDone); }
		if (Part() == Readies)
		{
			// Told to, the bottle begins in the next step to run its drawing of being drunk to its end.
			if (Steps() == 0) { return; }
			HeldShows = What->DrunkDrawing();
			if (Held.Sprite.Animation != HeldShows || !Held.Over()) { return; }
			Next();
		}
		if (Part() == Sips)
		{
			if (Beat() == Lifts)
			{
				Play(Drinking);
				bBitten = true;
				World.LetOthersGo();
				EnterBeat(Sipping);
			}
			if (Beat() == Sipping)
			{
				if (BeatBegins())
				{
					HeldShows = What->DrunkDrawing() + AtHerLips;
					HeldSide = Side;
					Sounds(Gulps);
				}
				Play(Drinking);
				if (AnimationSteps() <= DrinksFor) { return; }
				DrinksDown(*What);
				const bool bMore = 1 <= Pad.Haste(EClassicButton::Take) || (Flags.Word(QuickHands) != 0 && Pad.Held(EClassicButton::Take));
				if (!bMore || What->Grade == 0) { Enter(Finishes); }
				else { EnterBeat(SipsOn); }
			}
			if (Part() == Sips && Beat() == SipsOn)
			{
				Play(Swallowing);
				if (AnimationOver()) { EnterBeat(Waits); }
			}
			if (Part() == Sips && Beat() == Waits && DrinksOnAfter < BeatSteps()) { Enter(Sips); }
		}
		if (Part() == Finishes)
		{
			Play(Swallowing);
			if (!AnimationOver()) { return; }
			Next();
		}
		if (Part() != HasDone) { return; }
		if (Begins())
		{
			bBitten = false;
			if (What != nullptr)
			{
				if (What->Grade == 0) { TakesOut(); }
				bInHand = false;
				HeldShows = -1;
				HeldSide = 1.0f;
			}
		}
		Play(Ending);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::DrinksDown(FClassicCarried& What)
	{
		HeldShows = What.DrunkDrawing() + DrunkOut;
		Drunk(What.Mix());
		What.IsBitten();
	}

	void FClassicPlayer::Drunk(int32 Mix)
	{
		switch (Mix)
		{
			case CuresPoison:
				if (Ailment(EClassicAilment::Poison) == 0) { return; }
				Sounds(PoisonGoes);
				Worsen(EClassicAilment::Poison, PoisonOff);
				return;
			case MendsMuch: return Mend(MuchLife);
			case MendsSome: return Mend(SomeLife);
			case MakesFrog: bTurnsOver = true; return;
			case Cools: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Cools); return;
			case LeavesMore: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::LeavesMore); return;
			case HalvesHurt: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::HalvesHurt); return;
			// The bottle of these two is out of her hand from here on, whether she drinks on from it or not.
			case MendsAWhile:
				FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Mends);
				bLetGo = true;
				return;
			case FillsPow:
				if (World.Played == this) { Regain(MostPow); }
				FClassicCharm::Cast(World, Flags, *this, ClassicCharm::FillsPow);
				return;
			case LastBlow:
				FClassicCharm::Cast(World, Flags, *this, ClassicCharm::LastBlow);
				bLetGo = true;
				return;
			case Warms: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Warms); return;
			case FeedsMore: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::FeedsMore); return;
			default: return;
		}
	}

	void FClassicPlayer::Pours()
	{
		enum : uint8 { Tips, Waits, Empties };
		const auto [Tipping, Emptying] = Moves().Pours;
		if (Pouring == EPouring::Done && PouredIn != World.Frame)
		{
			// An emptied bottle leaves her bag in the step after its work.
			Pouring = EPouring::Emptied;
			if (const FClassicCarried* Left = Bags.Now().InHand(); Left != nullptr && Left->Grade == 0) { TakesOut(); }
		}
		if (DropsIt())
		{
			Pouring = EPouring::No;
			return;
		}
		Hand = MarkedPoint().value_or(Hand);
		if (Beat() == Tips)
		{
			if (BeatBegins())
			{
				Pouring = EPouring::No;
				Play(Tipping);
			}
			if (AnimationOver())
			{
				Pouring = EPouring::Told;
				EnterBeat(Waits);
			}
		}
		if (Beat() == Waits && Pouring == EPouring::Emptied)
		{
			World.LetOthersGo();
			EnterBeat(Empties);
		}
		if (Beat() == Empties)
		{
			Play(Emptying);
			if (AnimationOver())
			{
				bInHand = false;
				HeldShows = -1;
				SetState(ClassicDoes::Stands);
			}
		}
		PouringGoesOn();
	}

	void FClassicPlayer::PouringGoesOn()
	{
		FClassicCarried* What = InHand();
		if (What == nullptr || std::exchange(PouredIn, World.Frame) == World.Frame) { return; }
		switch (Pouring)
		{
			case EPouring::Told:
				// It begins in the next step.
				PouredIn = 0;
				Pouring = EPouring::Runs;
				PouringSteps = -1;
				return;
			case EPouring::Runs:
				if (PouringSteps < 0)
				{
					HeldShows = What->DrunkDrawing();
					PouringFor = StepsToOver(World.FindArt(ItemArt), HeldShows);
				}
				if (++PouringSteps < PouringFor && PouringSteps <= ReadyAfter) { return; }
				{
					FClassicEffect Circle = World.EffectOf(CircleShows);
					Circle.bOnView = Circle.bRunsHeld = true;
					// The bottle goes on in the step after the circle's mark, the circle's first step taken twice.
					PouringFor = StepsToOver(Circle.Picture) - 1;
					World.Effects.push_back(std::move(Circle));
				}
				Pouring = EPouring::Circles;
				PouringSteps = 0;
				return;
			case EPouring::Circles:
			{
				if (++PouringSteps < PouringFor) { return; }
				FClassicEffect Light = World.EffectOf(LightShows);
				Light.bOnView = Light.bRunsHeld = true;
				World.Effects.push_back(std::move(Light));
				Pouring = EPouring::Done;
				Poured(What->Mix());
				What->IsBitten();
				bInHand = false;
				HeldShows = -1;
				return;
			}
			default: return;
		}
	}

	void FClassicPlayer::Poured(int32 Mix)
	{
		switch (Mix)
		{
			case WiltsFoes:
			{
				// Those it lets go are left alone.
				const std::size_t Before = World.Listed().size();
				for (std::size_t Index = 0; Index < Before; ++Index)
				{
					FClassicCharacter* Body = World.Listed()[Index]->AsCharacter();
					if (Body != nullptr && Body->Wilts()) { Body->Wilt(); }
				}
				return;
			}
			case Freezes: FClassicFrost::Pour(World, Flags, *this); return;
			case OrbsOfFire:
			case OrbsOfIce:
				// Where the bottle is and the way it looks, wherever the keeper of three already is.
				for (int32 Each = 0; Each < OrbsPoured; ++Each)
				{
					if (FClassicOrbs* Keeper = FClassicOrbs::Pour(World, Flags, *this, Mix == OrbsOfIce ? FClassicOrb::EKind::Ice : FClassicOrb::EKind::Flames))
					{
						Keeper->Place = Hand;
						Keeper->Face(HeldSide);
					}
				}
				return;
			case LightsTheDark: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::LightsTheDark); return;
			case TurnsThings: return FClassicItem::AllBecome(World, Flags, ThingsTurnInto[World.Frame % ThingsTurnInto.size()]);
			case LetsPhozonsGo: return LetPhozonsGo(PhozonsPoured, PhozonsPoured, Hand);
			case TurnsClockBack:
			{
				if (World.Fight != nullptr) { World.Fight->ClockBack(); }
				return;
			}
			default: return;
		}
	}

	void FClassicPlayer::Throws()
	{
		if (DropsIt()) { return; }
		if (Begins())
		{
			Play(InHand()->How() == EClassicUse::ThrownStraight ? Moves().ThrowsStraight : Moves().Throws);
			World.LetOthersGo();
		}
		const std::optional<FPoint> Marked = MarkedPoint();
		Hand = Marked.value_or(Hand);
		if (InHand() != nullptr && (!Marked || AnimationOver()))
		{
			const FClassicCarried What = *TakesOut();
			if (0 <= What.Mix()) { FClassicItem::Thrown(World, Flags, *this, What, Hand); }
			else { FClassicThrown::Throw(World, Flags, *this, What, Hand); }
		}
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::PutsDown()
	{
		const bool bAtOnce = Begins();
		Hand = MarkedPoint().value_or(Hand);
		if (bAtOnce)
		{
			Play(Moves().PutsDown);
			World.LetOthersGo();
		}
		if (AnimationSteps() == Moves().PutsDownAt && InHand() != nullptr)
		{
			// What is worn comes off as it is put down. Held from one step to the next it is off the ground already.
			if (InHand()->bWorn) { TakeOff(); }
			const FClassicCarried What = *TakesOut();
			FClassicItem::PutDown(World, Flags, What, Hand).bStands = bAtOnce && !What.bAloft;
		}
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::PutsOn()
	{
		enum : uint8 { Wears, HasDone };
		if (Part() == Wears)
		{
			if (FClassicCarried* What = InHand())
			{
				Hand = MarkedPoint().value_or(Hand);
				Wear(*What, Hand);
			}
			bInHand = false;
			World.LetOthersGo();
			Enter(HasDone);
		}
		Play(Moves().PutsOn);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::Reads()
	{
		enum : uint8 { HoldsUp, Shows, Tells, PutsAway };
		const auto [HoldingUp, PuttingAway] = Moves().Pours;
		if (Beat() == HoldsUp)
		{
			if (BeatBegins())
			{
				Stop();
				World.HoldOthers();
			}
			Play(HoldingUp);
			if (!AnimationOver()) { return; }
			Reading->Cover.bOn = true;
			Reading->Cover.Colour = {0xFF, 0xFF, 0xFF, 0xFF};
			Reading->Cover.FadeTo(Shining, 0);
			Reading->Cover.FadeTo(Shone, ShinesFor);
			EnterBeat(Shows);
		}
		if (Beat() == Shows)
		{
			const uint16 Item = Reading->What().Item;
			if (World.Fight != nullptr) { World.Fight->Said(Item == ClassicItem::Map ? SaysMap : SaysRead); }
			if (BeatSteps() < ReadFor) { return; }
			if (World.Fight != nullptr) { World.Fight->Read(Item); }
			Reading->bGone = true;
			Reading = nullptr;
			EnterBeat(Item == ClassicItem::Map ? PutsAway : Tells);
		}
		if (Beat() == Tells)
		{
			if (World.Fight != nullptr && World.Fight->Tells()) { return; }
			EnterBeat(PutsAway);
		}
		Play(PuttingAway);
		if (!AnimationOver()) { return; }
		World.LetOthersGo();
		SetState(ClassicDoes::Stands);
	}

	void FClassicPlayer::OpensThing(const FClassicCarried& Thing)
	{
		/** The places of each of them, by its number. */
		static constexpr std::array<uint8, FClassicBags::LargestLooks + 1> Places{3, 5, 6, 8};
		const uint8 Looks = std::min(Thing.Number, FClassicBags::LargestLooks);
		if (Bags.Add(Places[Looks], Looks)) { Bags.TakeOut(Thing, Flags.Word(PlacesKept) != 0); }
	}

	void FClassicPlayer::TakesBag()
	{
		enum : uint8 { HoldsUp, Shows, PutsAway };
		constexpr uint16 ShowsFor = 30;
		const auto [HoldingUp, PuttingAway] = Moves().Pours;
		if (Beat() == HoldsUp)
		{
			TakesInHand();
			Play(HoldingUp);
			if (!AnimationOver()) { return; }
			HeldCover.bOn = true;
			HeldCover.Colour = {0xFF, 0xFF, 0xFF, 0xFF};
			HeldCover.FadeTo(Shining, 0);
			HeldCover.FadeTo(Shone, ShinesFor);
			EnterBeat(Shows);
		}
		if (Beat() == Shows)
		{
			if (BeatSteps() < ShowsFor) { return; }
			if (const FClassicCarried* Thing = InHand()) { OpensThing(*Thing); }
			bInHand = HeldCover.bOn = false;
			EnterBeat(PutsAway);
		}
		Play(PuttingAway);
		if (!AnimationOver()) { return; }
		World.LetOthersGo();
		SetState(ClassicDoes::SortsBags);
	}

	void FClassicPlayer::SortsBags()
	{
		enum : uint8 { Opens, Sorts, Closes };
		enum : uint8 { BagComes, LooksIn };
		/** She has looked into it for so many steps when the board comes, which is there so many more at least. */
		constexpr uint16 LooksFor = 4, SortsFor = 11;
		const auto [Opening, LookingIn, Closing, TakingOut, Holding] = Moves().Bag;
		if (World.Lessons != nullptr && World.Lessons->IsPieceBarred(ClassicPiece::Board))
		{
			World.LetOthersGo();
			return SetState(ClassicDoes::Stands);
		}
		Stop();
		if (Part() == Opens)
		{
			if (Beat() == BagComes)
			{
				if (BeatBegins())
				{
					World.HoldOthers();
					Play(Opening);
				}
				if (AnimationOver()) { EnterBeat(LooksIn); }
			}
			if (Beat() == LooksIn)
			{
				Play(LookingIn);
				if (BeatSteps() < LooksFor) { return; }
				Sorting.Open(Bags);
				Next();
			}
		}
		if (Part() == Sorts)
		{
			if (Steps() < SortsFor || !Sorting.IsGone()) { return; }
			Next();
		}
		if (Part() != Closes) { return; }
		Play(Closing);
		if (!AnimationOver()) { return; }
		World.LetOthersGo();
		SetState(ClassicDoes::Stands);
	}

	void FClassicPlayer::Wear(FClassicCarried& Thing, const FPoint& At)
	{
		const bool bWorn = Thing.bWorn;
		const std::size_t Which = static_cast<std::size_t>(Thing.Number - FirstWorn);
		TakeOff();
		if (!bWorn && FirstWorn <= Thing.Number && Which < WornCharms.size())
		{
			Thing.bWorn = true;
			Thing.bAloft = true;
			FClassicWornSign::Show(World, Flags, *this, WornCharms[Which], World.OnScreen ? World.OnScreen(At) : FPoint{});
			Sounds(SoundOfWearing);
		}
		Reckon();
	}

	void FClassicPlayer::Lifted()
	{
		constexpr int32 CalmLifted = 300;
		// Its sign finds it gone in its own step, and bursts.
		if (const FClassicCarried* Thing = Worn()) { Bags.TakeOut(*Thing, Flags.Word(PlacesKept) != 0); }
		if (World.Played == this) { CalmLeft = CalmLifted; }
	}

	void FClassicPlayer::TakeOff()
	{
		FClassicCarried* Thing = Worn();
		if (Thing == nullptr) { return; }
		if (const FClassicCharm* Shown = WornSign()) { EndCharms(Shown->Number()); }
		Thing->bWorn = false;
		Reckon();
	}

	void FClassicPlayer::Plants()
	{
		if (DropsIt()) { return; }
		if (Begins())
		{
			Play(Moves().Plants);
			World.LetOthersGo();
		}
		Hand = MarkedPoint().value_or(Hand);
		if (AnimationSteps() == Moves().PlantsAt && InHand() != nullptr)
		{
			const FClassicCarried Seed = *TakesOut();
			PassLesson(ClassicLesson::Plants);
			if (Seed.Number != FClassicCarried::Egg) { FClassicTree::Plant(World, Flags, FClassicTree::SortOf(Seed), Hand); }
			else
			{
				// A chick comes out of it there, looking right, as the egg was turned when she took it up.
				FClassicActor& Chick = World.Add(MakeClassicHen(World, Flags));
				Chick.Place = Hand;
				Chick.Face(1.0f);
			}
		}
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::ShowOver(bool bHeld)
	{
		const FClassicCarried* What = InHand();
		const std::optional<FPoint> At = MarkedPoint();
		if (What == nullptr || bLetGo || !At) { return; }
		HeldCover.Step(bHeld);
		for (const auto& [Shown, Drawing] : {std::pair(&Held, 0 <= HeldShows ? HeldShows : What->Drawing()), std::pair(&HeldTens, What->Tens())})
		{
			if (Drawing < 0) { continue; }
			if (Shown->Sprite.Set == nullptr) { Shown->Use(World.FindArt(ItemArt)); }
			Shown->Change(Drawing);
			ShowAlone(*Shown, *At, HeldSide < 0.0f, bHeld, false);
			if (HeldCover.bOn) { HeldCover.LayOver(Shown->Look); }
		}
	}
}
