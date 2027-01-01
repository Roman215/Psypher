#include "Simulation/Interface/Hints.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Mandragora.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher
{
	namespace
	{
		constexpr int32 FramesOfSecond = 60;
		/** How high over her its bubble hangs; over an exit. */
		constexpr std::size_t AbovePlayer = 5880;
		constexpr float AboveExit = -250.0f;

		/** The hints over her, by the game's numbers. */
		namespace Over
		{
			constexpr int32 DrinkHealing = 0, DrinkAntidote = 1, UseShine = 2, UseVolcano = 3, UseCyclone = 4, UseBlaze = 5,
				LookAtMap = 6, UseSkill = 7, UseOtherSkill = 8, Combo = 9, Dive = 10, PlantSeed = 11, MixHealing = 12, MixAntidote = 13,
				MixBlaze = 14, MixShine = 15, MixCyclone = 16, Guard = 17, JumpAway = 19, DigUp = 20, StrikeUp = 21, BreakGuard = 22,
				GoBerserk = 23, EatFruit = 24, GivePhozons = 25, PutOutFire = 36, BreakIce = 37, ShakeOff = 38, SitOutPoison = 39,
				LiftCurse = 40;
		}

		/** A hint's turn and its rest in seconds, and its rank: those of the highest are told alone. */
		struct FRow
		{
			int32 Seconds, Rank, Rest;
		};

		FRow RowOf(int32 Number)
		{
			switch (Number)
			{
			case Over::DrinkHealing: case Over::DrinkAntidote:
				return {6, 3, 60};
			case Over::UseSkill: case Over::UseOtherSkill:
				return {6, 2, 20};
			case Over::LookAtMap: case Over::PlantSeed:
				return {6, 1, 120};
			case Over::MixHealing: case Over::MixAntidote: case Over::MixShine: case Over::MixBlaze: case Over::MixCyclone:
				return {6, 4, 120};
			case Over::EatFruit: case Over::GivePhozons:
				return {6, 1, 60};
			case Over::PutOutFire: case Over::BreakIce: case Over::ShakeOff: case Over::SitOutPoison: case Over::LiftCurse:
				return {6, 5, 60};
			default:
				return Number < HintNumber::Chest ? FRow{6, 2, 60} : FRow{3, 1, 60};
			}
		}

		/** What the stage holds that the hints go by. */
		namespace Holding
		{
			constexpr uint32 Foe = 1u << 0, Battle = 1u << 1, Seed = 1u << 2, Standing = 1u << 3, Striking = 1u << 4, Surrounded = 1u << 5,
				Aloft = 1u << 6, OnGuard = 1u << 7, Mandragora = 1u << 8;
		}

		namespace Item
		{
			constexpr int32 Antidote = 375, Blaze = 376, Cyclone = 377, Healing = 382, Metamorphosis = 387, Shine = 393, Volcano = 396;
			/** The material every potion is mixed of, and the mandragoras mixed into it. */
			constexpr int32 Material = 244, Carroteer = 245, Cubsbane = 246, Turny = 247, Habaneristo = 248, Onionne = 249;
			constexpr int32 FirstSeed = 1, LastSeed = 7, FirstFruit = 8, LastFruit = 15;
		}

		/** The command slots that tell what she does: her blows on the ground and aloft, crouched and upward, her dive and
		 * a skill. */
		namespace Slot
		{
			constexpr int32 Ground = 0, Air = 1, Crouched = 2, Upward = 4, Dive = 8, Skill = 25;
		}

		/** The inputs a shortcut may have. */
		constexpr int32 FirstShortcut = 0x53, LastShortcut = 0x5C;
		/** The hints that are told her while her power-up holds, a bit each. */
		constexpr uint64 WhilePoweredUp = 0x801F9F66E03C0u;

		constexpr uint32 ReadyAfter = 180, ClosesAfter = 31, LooksEvery = 5;
		constexpr int32 StaysUnused = 1800, RestsUnused = 36000;
		constexpr int32 EnoughStrikes = 15, StrikesApart = 30, MostReminders = 10;
		constexpr float NearFoe = 200.0f, PutsOutAt = 9.0f;

		bool Has(const FRefinedPlayer& Player, int32 Number) { return Player.Inventory.CountItem(Number) != 0; }

		bool HasAny(const FRefinedPlayer& Player, int32 First, int32 Last)
		{
			for (int32 Number = First; Number <= Last; ++Number)
			{
				if (Has(Player, Number))
				{
					return true;
				}
			}
			return false;
		}

		bool HalfFallen(const FRefinedPlayer& Player)
		{
			return static_cast<float>(Player.HitPoints) <= static_cast<float>(Player.MostHitPoints()) * 0.5f;
		}

		/** Her blows in a row have come so far. */
		bool StrikesOn(const FRefinedPlayer& Player, int32 Blow)
		{
			return Blow <= Player.CommandRepeats(Slot::Ground) || Blow <= Player.CommandRepeats(Slot::Air);
		}

	}

	bool FHints::Told(const FRefinedPlayer& Player, int32 Number)
	{
		return Player.Progress.HintsTold.test(static_cast<std::size_t>(Number));
	}

	void FHints::MarkTold(FRefinedPlayer& Player, int32 Number)
	{
		Player.Progress.HintsTold.set(static_cast<std::size_t>(Number));
		Each[static_cast<std::size_t>(Number)].Wait = RowOf(Number).Rest * FramesOfSecond;
	}

	FHintBubble& FHints::Add(std::unique_ptr<FHintBubble> Bubble, const FRefinedObjects& Objects)
	{
		Bubble->SetAnimations(Objects.Screens.InterfaceAnimations());
		return *Hung.emplace_back(std::move(Bubble));
	}

	void FHints::HangOver(const FRefinedObjects& Objects, const FRefinedObject& Body, int32 Number, float Height)
	{
		LetGo(Body);
		const FRefinedObject* Found = Objects.Player();
		if (Found != nullptr && !Told(static_cast<const FRefinedPlayer&>(*Found), Number))
		{
			Add(std::make_unique<FHintBubble>(++Serials, Number, Body, Height), Objects);
		}
	}

	void FHints::HangOverExits(const FScreenFrame& Frame)
	{
		const FStageExits* Exits = Frame.Objects.Exits;
		if (Exits == nullptr || std::exchange(bExitsSeen, true) || Told(Frame.Player, HintNumber::CheckPoint))
		{
			return;
		}
		for (const FStageExit& Exit : Exits->All())
		{
			const FMapPortalFields* Door = Exits->Door(Exit);
			if (Door != nullptr && Door->PortalDst == PortalLeads::CheckPoints && Exits->Open(Exit))
			{
				Add(std::make_unique<FHintBubble>(++Serials, HintNumber::CheckPoint, Exit, AboveExit), Frame.Objects);
			}
		}
	}

	bool FHints::HangsOver(const FRefinedObject& Body) const
	{
		return std::ranges::any_of(Hung, [this, &Body](const std::unique_ptr<FHintBubble>& Bubble)
		{
			return Bubble.get() != Hers && Bubble->Body() == &Body;
		});
	}

	void FHints::LetGo(const FRefinedObject& Body)
	{
		for (const std::unique_ptr<FHintBubble>& Bubble : Hung)
		{
			if (Bubble.get() != Hers && Bubble->Body() == &Body)
			{
				Bubble->End();
			}
		}
	}

	void FHints::Forget(const FRefinedObject& Gone)
	{
		for (const std::unique_ptr<FHintBubble>& Bubble : Hung)
		{
			Bubble->Forget(Gone);
		}
	}

	void FHints::ForgetAsked()
	{
		for (const int32 Number : Asked)
		{
			Each[static_cast<std::size_t>(Number)].bAsked = false;
		}
		Asked.clear();
		Turn = 0;
	}

	void FHints::Clear()
	{
		ForgetAsked();
		std::erase_if(Hung, [this](const std::unique_ptr<FHintBubble>& Bubble) { return Bubble.get() == Hers; });
		Hers = nullptr;
		SeedsNeed = GuardStrikes = GuardFrames = 0;
		Sequence.SetStep(0, Waiting);
	}

	void FHints::LeaveStage()
	{
		Clear();
		Hung.clear();
		bExitsSeen = false;
	}

	void FHints::Logic(FScreenFrame Frame)
	{
		HangOverExits(Frame);
		for (const std::unique_ptr<FHintBubble>& Bubble : Hung)
		{
			Bubble->Logic(Frame);
		}
		if (Hers != nullptr && Hers->Ended())
		{
			Hers = nullptr;
		}
		std::erase_if(Hung, [](const std::unique_ptr<FHintBubble>& Bubble) { return Bubble->Ended(); });

		for (FOne& One : Each)
		{
			One.Wait = std::max(One.Wait - 1, 0);
		}
		if (const bool bLesson = Frame.Objects.InLesson(); bLesson != (Sequence.Steps()[0] == InLesson))
		{
			CloseHers();
			ForgetAsked();
			Sequence.SetStep(0, bLesson ? InLesson : Waiting);
		}
		Sequence.Update([this, &Frame](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			if (Sequence.Steps()[0] == Telling)
			{
				Tell(Frame);
			}
			else if (Sequence.Steps()[0] == Waiting)
			{
				if (Sequence.OnEntry(0, true))
				{
					ForgetAsked();
				}
				if (Sequence.Ages()[0] % LooksEvery == 0)
				{
					LookOver(Frame);
					Ask(Frame);
				}
				if (!Asked.empty())
				{
					Sequence.SetStep(0, Telling);
				}
			}
			return true;
		});
		// What she does of herself needs no telling.
		for (int32 Number = 0; Number < static_cast<int32>(Count); ++Number)
		{
			if (!Told(Frame.Player, Number) && Uses(Frame, Number))
			{
				MarkTold(Frame.Player, Number);
			}
		}
		RemindOfGuards(Frame.Player);
	}

	void FHints::Finish()
	{
		for (const std::unique_ptr<FHintBubble>& Bubble : Hung)
		{
			Bubble->Finish();
		}
	}

	void FHints::LookOver(const FScreenFrame& Frame)
	{
		using namespace ObjectFlags;
		const FRefinedPlayer& Her = Frame.Player;
		const float Place = Her.Body.Motion.Position[0];
		Holds = 0;
		SeedsNeed = 0;
		bool bAhead = false, bBehind = false;
		for (const FRefinedObject* Body : Frame.Objects.Objects())
		{
			const uint32 Met = Body->Body.Motion.ContactFlags;
			if (Body->IsPlantedSeed() && !Body->RefusesPhozons())
			{
				Holds |= Holding::Seed;
				SeedsNeed += SeedNeed(static_cast<const FWorldItem*>(Body)->Item());
			}
			if (Body->IsMandragora() && (Met & Contact::OutOfView) == 0 && static_cast<const FMandragora*>(Body)->IsBuried())
			{
				Holds |= Holding::Mandragora;
			}
			if (Body->HitPoints == 0 || Body->Group != 0 || !Body->TakesPart() || (Met & (Contact::LeftOfView | Contact::RightOfView)) != 0)
			{
				continue;
			}
			Holds |= Holding::Foe;
			if (std::fabs(Body->Body.Motion.Position[0] - Place) < NearFoe)
			{
				const FAttackRecord* Strike = FindAttack(Body->Attack());
				const uint32 Flags = Body->FrameFlags();
				const bool bGuards = (Flags & Object::Guarding) != 0;
				if (Strike == nullptr && !bGuards && (Flags & Object::Sixteen) == 0)
				{
					Holds |= (Flags & Object::Floating) != 0 ? Holding::Aloft : Holding::Standing;
				}
				if (bGuards && Body->Grounded())
				{
					Holds |= Holding::OnGuard;
				}
				constexpr uint32 PastGuards = 0x204;
				if (Strike != nullptr && (Strike->Flags() & PastGuards) == 0)
				{
					Holds |= Holding::Striking;
				}
			}
			const float Side = (StagePlaces::NearerX(&Frame.Objects.Stage(), Place, Body->Body.Motion.Position[0]) - Place) * Her.Facing();
			bAhead |= 0.0f < Side;
			bBehind |= Side < 0.0f;
		}
		if (Frame.Objects.Encounter != nullptr && Frame.Objects.Encounter->State().HoldsDoors())
		{
			Holds |= Holding::Battle;
		}
		if (bAhead && bBehind)
		{
			Holds |= Holding::Surrounded;
		}
	}

	bool FHints::StrikesGuards(const FRefinedPlayer& Player)
	{
		if ((Holds & Holding::OnGuard) == 0)
		{
			GuardFrames = std::max(GuardFrames - 1, 0);
			if (GuardFrames == 0)
			{
				GuardStrikes = 0;
			}
			return false;
		}
		if (!StrikesOn(Player, 1))
		{
			return false;
		}
		GuardFrames = StrikesApart;
		if (GuardStrikes++ < EnoughStrikes)
		{
			return false;
		}
		GuardStrikes = 0;
		return true;
	}

	void FHints::RemindOfGuards(FRefinedPlayer& Player)
	{
		if (Told(Player, Over::BreakGuard) && StrikesGuards(Player) && MostReminders < ++Player.Progress.GuardReminders)
		{
			Player.Progress.HintsTold.reset(static_cast<std::size_t>(Over::BreakGuard));
			Player.Progress.GuardReminders = 0;
		}
	}

	bool FHints::Helps(const FScreenFrame& Frame, int32 Number)
	{
		const FRefinedPlayer& Her = Frame.Player;
		const FRefinedObjects& Objects = Frame.Objects;
		/** The round the lessons have of their own. */
		constexpr int32 LessonsRound = 12;
		const int32 Round = Objects.Settings.Round;
		FOne& One = Each[static_cast<std::size_t>(Number)];
		if (Round == LessonsRound || Told(Her, Number))
		{
			return false;
		}
		const bool bHushed = Her.PoweredUp() && (WhilePoweredUp >> Number & 1u) == 0;
		if (Objects.Flown() || (bHushed && !Her.InPlainForm()))
		{
			One.Turn = 0;
			return false;
		}
		if (Her.InPlainForm())
		{
			return false;
		}
		const auto Is = [this](uint32 What) { return (Holds & What) != 0; };
		switch (Number)
		{
		case Over::DrinkHealing: return HalfFallen(Her) && Has(Her, Item::Healing);
		case Over::DrinkAntidote: return Her.HasEffect(EffectKind::Poison) && Has(Her, Item::Antidote);
		case Over::UseShine: return Is(Holding::Foe) && Has(Her, Item::Shine);
		case Over::UseVolcano: return Is(Holding::Foe) && Has(Her, Item::Volcano);
		case Over::UseCyclone: return Is(Holding::Foe) && Has(Her, Item::Cyclone);
		case Over::UseBlaze: return Is(Holding::Foe) && Has(Her, Item::Blaze);
		case Over::LookAtMap:
			return Her.Progress.HasAreaMap(Round) && !(Objects.Exits != nullptr && Objects.Exits->MapStage().bJoinsHome)
				&& Her.Character != PlayerCharacter::Alice && !Is(Holding::Battle | Holding::Seed);
		case Over::UseSkill:
		case Over::UseOtherSkill:
		{
			// The last of her shortcuts speaks for them all.
			const std::vector<FPowGauge::FBinding>& Shortcuts = Her.Gauge.Bindings;
			return !Shortcuts.empty() && FirstShortcut <= Shortcuts.back().Input && Shortcuts.back().Input <= LastShortcut
				&& Her.OffersSkillMenu() && Is(Holding::Foe);
		}
		case Over::Dive: return Her.Character == PlayerCharacter::Gwendolyn && !Her.Grounded() && Is(Holding::Standing);
		case Over::PlantSeed:
			if (!Is(Holding::Battle | Holding::Seed))
			{
				for (int32 Seed = Item::FirstSeed; Seed <= Item::LastSeed; ++Seed)
				{
					const int32 Need = SeedNeed(Seed);
					if (Has(Her, Seed) && 0 < Need && Need <= Her.Stock)
					{
						return true;
					}
				}
			}
			return false;
		case Over::MixHealing:
			return Has(Her, Item::Material) && Has(Her, Item::Carroteer)
				&& (!Is(Holding::Battle) || (!Has(Her, Item::Healing) && (HalfFallen(Her) || !Is(Holding::Foe))));
		case Over::MixAntidote:
		{
			const bool bPoisonousRound = Round == 2 || Round == 7;
			return Has(Her, Item::Material) && Has(Her, Item::Cubsbane) && !Has(Her, Item::Antidote)
				&& (Her.HasEffect(EffectKind::Poison) || bPoisonousRound);
		}
		case Over::MixShine: return Has(Her, Item::Material) && Has(Her, Item::Onionne);
		case Over::MixBlaze: return Has(Her, Item::Material) && Has(Her, Item::Habaneristo);
		case Over::MixCyclone: return Has(Her, Item::Material) && Has(Her, Item::Turny);
		case Over::Guard: return Is(Holding::Striking);
		case Over::JumpAway: return Is(Holding::Surrounded);
		case Over::DigUp: return !Is(Holding::Battle) && Is(Holding::Mandragora);
		case Over::StrikeUp: return Her.Character != PlayerCharacter::Mercedes && Is(Holding::Aloft);
		case Over::BreakGuard: return Objects.Tips.Told(Objects, Tip::GuardBreaks) && StrikesGuards(Her);
		case Over::GoBerserk:
		{
			constexpr float WholePower = 100.0f;
			return Her.Character == PlayerCharacter::Oswald && Is(Holding::Standing) && !Her.PoweredUp() && Her.PowerUps().First == WholePower;
		}
		case Over::EatFruit: return !Is(Holding::Battle) && HasAny(Her, Item::FirstFruit, Item::LastFruit);
		case Over::GivePhozons: return Is(Holding::Seed);
		case Over::PutOutFire: return Her.HasEffect(EffectKind::Burn);
		case Over::BreakIce: return 1 < Her.FreezeLevel();
		case Over::ShakeOff: return Her.HasEffect(EffectKind::Stun);
		case Over::SitOutPoison: return Her.HasEffect(EffectKind::Poison);
		case Over::LiftCurse: return Her.HasEffect(EffectKind::Curse);
		default: return false;
		}
	}

	bool FHints::Uses(const FScreenFrame& Frame, int32 Number) const
	{
		const FRefinedPlayer& Her = Frame.Player;
		const FWorldItem* InHand = Her.ItemInHand();
		const auto Wields = [InHand](int32 First, int32 Last) { return InHand != nullptr && First <= InHand->Item() && InHand->Item() <= Last; };
		const auto Is = [this](uint32 What) { return (Holds & What) != 0; };
		switch (Number)
		{
		case Over::DrinkHealing: return Wields(Item::Healing, Item::Healing);
		case Over::DrinkAntidote: return Wields(Item::Antidote, Item::Antidote);
		case Over::UseShine: return Wields(Item::Shine, Item::Shine);
		case Over::UseVolcano: return Wields(Item::Volcano, Item::Volcano);
		case Over::UseCyclone: return Wields(Item::Cyclone, Item::Cyclone);
		case Over::UseBlaze: return Wields(Item::Blaze, Item::Blaze);
		case Over::LookAtMap: return Frame.Inputs.Pressed(ELogicalInput::Map) || Frame.Inputs.Held(ELogicalInput::MapGlance);
		case Over::UseSkill:
		case Over::UseOtherSkill: return 0 <= Her.CommandRepeats(Slot::Skill);
		case Over::Combo: return StrikesOn(Her, 3);
		case Over::Dive: return 0 <= Her.CommandRepeats(Slot::Dive);
		case Over::PlantSeed: return Is(Holding::Seed) && SeedsNeed <= Her.Stock;
		case Over::MixHealing: return Has(Her, Item::Healing);
		case Over::MixAntidote: return Has(Her, Item::Antidote);
		case Over::MixShine: return Has(Her, Item::Shine);
		case Over::MixBlaze: return Has(Her, Item::Volcano);
		case Over::MixCyclone: return Has(Her, Item::Cyclone);
		case Over::Guard: return Her.Action() == ObjectAction::GuardKnockback || (Her.FrameFlags() & ObjectFlags::Object::Guarding) != 0;
		case Over::JumpAway: return Her.Action() == PlayerAction::Jump && !Is(Holding::Surrounded);
		case Over::DigUp: return !Is(Holding::Mandragora);
		case Over::StrikeUp: return 0 <= Her.CommandRepeats(Slot::Upward);
		case Over::BreakGuard: return 0 <= Her.CommandRepeats(Slot::Crouched);
		case Over::GoBerserk: return Her.Character == PlayerCharacter::Oswald && Her.PoweredUp();
		case Over::EatFruit: return Wields(Item::FirstFruit, Item::LastFruit);
		case Over::PutOutFire: return PutsOutAt < std::hypot(Her.Velocity()[0], Her.Velocity()[1]);
		case Over::BreakIce:
		case Over::ShakeOff: return Her.StrugglePresses() != 0;
		case Over::SitOutPoison: return Her.Action() == PlayerAction::Crouch;
		case Over::LiftCurse: return Wields(Item::Metamorphosis, Item::Metamorphosis);
		default: return false;
		}
	}

	bool FHints::Ask(const FScreenFrame& Frame)
	{
		int32 Rank = 0;
		if (!Asked.empty())
		{
			Turn = Turn < Asked.size() ? Turn : 0;
			Rank = RowOf(Asked[Turn]).Rank;
		}
		bool bHigher = false;
		for (int32 Number = 0; Number < static_cast<int32>(Count); ++Number)
		{
			FOne& One = Each[static_cast<std::size_t>(Number)];
			const FRow Row = RowOf(Number);
			if (One.Wait != 0 || Row.Rank < Rank || One.bAsked || !Helps(Frame, Number))
			{
				continue;
			}
			if (Rank < Row.Rank)
			{
				ForgetAsked();
				Rank = Row.Rank;
				bHigher = true;
			}
			Asked.push_back(Number);
			One.bAsked = true;
			One.Stay = StaysUnused;
			One.Turn = Row.Seconds * FramesOfSecond;
		}
		return bHigher;
	}

	void FHints::Drop(int32 Number)
	{
		Each[static_cast<std::size_t>(Number)].bAsked = false;
		std::erase(Asked, Number);
	}

	void FHints::CloseHers()
	{
		if (Hers != nullptr)
		{
			Hers->Close();
		}
	}

	void FHints::Tell(const FScreenFrame& Frame)
	{
		constexpr uint16 Ready = 0, Shows = 1, Stands = 2, Closes = 3;
		const FRefinedPlayer& Her = Frame.Player;
		if (Her.Character == PlayerCharacter::Alice)
		{
			Clear();
			return;
		}
		const bool bUnable = Her.HiddenFromView() || Her.HeldBy() != nullptr || Her.Action() == PlayerAction::ItemRing
			|| Her.Action() == PlayerAction::ItemAction;
		switch (Sequence.Steps()[1])
		{
		case Ready:
			for (std::size_t At = 0; At < Asked.size(); ++At)
			{
				if (const int32 Number = Asked[At]; !Helps(Frame, Number))
				{
					Drop(Number);
				}
			}
			if (!bUnable && ReadyAfter <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Shows);
			}
			break;
		case Shows:
			if (bUnable || Asked.empty() || Hers != nullptr)
			{
				Sequence.SetStep(1, Closes);
				break;
			}
			Turn = Turn < Asked.size() ? Turn : 0;
			Hers = &Add(std::make_unique<FHintBubble>(++Serials, Asked[Turn], Her, Frame.Objects.Parameters().Float(AbovePlayer)),
				Frame.Objects);
			Sequence.SetStep(1, Stands);
			break;
		case Stands:
			if (bUnable)
			{
				Sequence.SetStep(1, Closes);
			}
			else if (TellOne(Frame))
			{
				CloseHers();
				Sequence.SetStep(1, Closes);
			}
			break;
		default:
			if (Hers != nullptr)
			{
				CloseHers();
			}
			else if (Asked.empty())
			{
				Sequence.SetStep(0, Waiting);
			}
			else
			{
				Sequence.SetStep(1, Ready);
			}
			break;
		}
	}

	bool FHints::TellOne(const FScreenFrame& Frame)
	{
		if (Asked.empty())
		{
			return ClosesAfter <= Sequence.Ages()[1];
		}
		LookOver(Frame);
		Turn = Turn < Asked.size() ? Turn : 0;
		const int32 Shown = Asked[Turn];
		FOne& One = Each[static_cast<std::size_t>(Shown)];
		const auto Used = std::ranges::find_if(Asked, [this, &Frame](int32 Number) { return Uses(Frame, Number); });
		if (Used != Asked.end())
		{
			const int32 Number = *Used;
			MarkTold(Frame.Player, Number);
			Drop(Number);
			if (Number == Shown)
			{
				return true;
			}
		}
		for (std::size_t At = 0; At < Asked.size(); ++At)
		{
			const int32 Number = Asked[At];
			const bool bTurnOver = Each[static_cast<std::size_t>(Number)].Turn == 0;
			if (!Helps(Frame, Number) && bTurnOver)
			{
				Drop(Number);
				CloseHers();
			}
		}
		if (2 <= Asked.size() && One.Turn == 0)
		{
			One.Turn = RowOf(Shown).Seconds * FramesOfSecond;
			++Turn;
			return true;
		}
		// Others more pressing take its place; else it has its turn, and what is not used in all its time rests long.
		if (Sequence.Ages()[1] % LooksEvery != 0 || !Ask(Frame))
		{
			One.Turn = std::max(One.Turn - 1, 0);
			One.Stay = std::max(One.Stay - 1, 0);
			if (One.Stay != 0)
			{
				return false;
			}
			Drop(Shown);
			One.Wait = RestsUnused;
		}
		Turn = 0;
		return true;
	}
}
