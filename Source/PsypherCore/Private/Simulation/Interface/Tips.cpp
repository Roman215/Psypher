#include "Simulation/Interface/Tips.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <optional>

namespace Psypher
{
	namespace
	{
		/** The save's tips told follow its lessons done. */
		constexpr std::size_t FirstTold = 32;
		constexpr std::size_t Tips = 32;
		/** How often the tip of a stage worth fighting over must be asked before it is told. */
		constexpr uint8 MostCounted = 100, StageInformationAsks = 3;
		/** The frames each tip waits once its turn has come (none: it may be told as soon as it is asked). */
		constexpr std::array<uint32, 28> Waits{30, 30, 36, 36, 36, 36, 36, 36, 30, 0, 0, 30, 30, 60, 30, 0, 0, 0, 0, 0, 30, 40,
			0, 0, 0, 0, 0, 30};
		/** The chapter's aim: the frames it stands once its words have all appeared, their pace, how high its panel
		 * stands, and the first of each story's aims (one for each chapter). */
		constexpr int32 AsideFrames = 180;
		constexpr float AsidePace = 0.6f, AsideUp = -110.0f;
		constexpr std::array<int32, 5> FirstAims{0x154, 0x15B, 0x162, 0x169, 0x170};
		constexpr int32 LastRound = 10;

		uint32 WaitOf(int32 Number)
		{
			const std::size_t Index = static_cast<std::size_t>(Number - 1);
			return Index < Waits.size() ? Waits[Index] : 0;
		}

		/** A tip's pages and the picture beside them. */
		struct FTipPages
		{
			std::array<int32, 3> Pages{-1, -1, -1};
			std::optional<FDialogPicture> Picture;
		};

		std::optional<FTipPages> PagesOf(int32 Number)
		{
			using ESheet = FDialogPicture::ESheet;
			switch (Number)
			{
			case 0: return FTipPages{{0x17D, 0x17E, -1}};
			case 1: return FTipPages{{0x17F, 0x180, -1}};
			case 2: return FTipPages{{0x181, -1, -1}};
			case 3: case 4: case 5: case 6: case 7: case 8: return FTipPages{{0x182 + Number - 3, -1, -1}};
			case 9: return FTipPages{{0x188, 0x189, -1}};
			case 10: return FTipPages{{0x18A, 0x18B, -1}};
			case 11: return FTipPages{{0x18C, -1, -1}};
			case 12: return FTipPages{{0x18D, 0x18E, -1}, FDialogPicture{ESheet::ItemBox, 0, {-20.0f, 30.0f}, 0.45f, true}};
			case 13: return FTipPages{{0x18F, -1, -1}, FDialogPicture{ESheet::Effects, 0x193, {-10.0f, 0.0f}, 0.8f, true}};
			case 14: return FTipPages{{0x190, 0x191, -1}, FDialogPicture{ESheet::Items, 0xCE, {-20.0f, 40.0f}, 0.5f, true}};
			case 15: return FTipPages{{0x192, -1, -1}};
			case 16: return FTipPages{{0x194, -1, -1}};
			case 17: return FTipPages{{0x195, -1, -1}};
			case 18: return FTipPages{{0x196, 0x197, -1}};
			case 19: return FTipPages{{0x198, -1, -1}};
			case 20: return FTipPages{{0x199, -1, -1}};
			case 22: return FTipPages{{0x19A, -1, -1}};
			case 25: return FTipPages{{0x19F, 0x1A0, 0x1A1}};
			case 26: return FTipPages{{0x19B, 0x19C, -1}, FDialogPicture{ESheet::Interface, 0x143, {-20.0f, 40.0f}, 0.5f, false}};
			case 27: return FTipPages{{0x1A2, -1, -1}};
			case 28: return FTipPages{{0x1A3, -1, -1}};
			default: return std::nullopt;
			}
		}

		FRefinedPlayer* StagePlayer(const FRefinedObjects& Objects)
		{
			FRefinedObject* Found = Objects.Player();
			return Found != nullptr ? Found->AsPlayer() : nullptr;
		}
	}

	bool FTips::Told(const FRefinedObjects& Objects, int32 Number) const
	{
		const FRefinedPlayer* Player = StagePlayer(Objects);
		return Player != nullptr && Player->Progress.TutorialsDone.test(FirstTold + static_cast<std::size_t>(Number));
	}

	bool FTips::Ask(FRefinedObjects& Objects, int32 Number)
	{
		const std::size_t Index = static_cast<std::size_t>(Number);
		if (Number == Now)
		{
			return true;
		}
		if (Tips <= Index || Asked.test(Index) || StagePlayer(Objects) == nullptr)
		{
			return false;
		}
		if (Told(Objects, Number))
		{
			return true;
		}
		const uint8 Count = Counts[Index] = static_cast<uint8>(std::min<int32>(Counts[Index] + 1, MostCounted));
		if (Number == Tip::StageInformation && Count < StageInformationAsks)
		{
			return false;
		}
		// Another tip lets the chapter's aim go, with all that waited behind it.
		if (Now == Tip::ChapterAim)
		{
			Cancel(Objects);
		}
		if (Sequence.Steps()[0] == Waiting && WaitOf(Number) == 0 && Make(Objects, Number) == EMade::Shown)
		{
			Now = Number;
			Sequence.SetStep(0, Telling);
		}
		else
		{
			Asked.set(Index);
			Queue.push_back(Number);
		}
		// The restaurants' tip comes with their flyer.
		if (Number == Tip::Restaurants)
		{
			constexpr int32 Flyer = 748;
			FRefinedPlayer& Player = *StagePlayer(Objects);
			Player.ReceiveItem(Flyer, 0, Player.Body.Motion.Position);
		}
		return true;
	}

	void FTips::Cancel(FRefinedObjects& Objects)
	{
		Sequence.SetStep(0, Waiting);
		if (DialogUp(Objects))
		{
			Objects.Screens.Message.Close();
		}
		Asked.reset();
		Queue.clear();
		Now = -1;
	}

	void FTips::BeginRound(FRefinedObjects& Objects, bool bAimAnew)
	{
		FRefinedPlayer* Player = StagePlayer(Objects);
		if (Player != nullptr && bAimAnew)
		{
			Player->Progress.TutorialsDone.reset(FirstTold + Tip::ChapterAim);
		}
		if (Now == Tip::ChapterAim && bAimAnew)
		{
			Now = -1;
		}
		// Each waits its moment once its turn has come.
		Ask(Objects, Tip::ChapterAim);
		if (Objects.Settings.Round == LastRound)
		{
			Ask(Objects, Tip::Rift);
		}
	}

	bool FTips::DialogUp(const FRefinedObjects& Objects) const
	{
		const FMessageDialog& Message = Objects.Screens.Message;
		return Message.Made() == Dialog && !Message.Gone();
	}

	FTips::EMade FTips::Make(FRefinedObjects& Objects, int32 Number)
	{
		FStageScreens& Screens = Objects.Screens;
		if (Screens.Banner.Playing() != -1)
		{
			return EMade::Waits;
		}
		// Out of play only the first is told, and a skill's that costs POW over the tree it is learned on; the chapter's aim
		// waits for it.
		const bool bOverTree = Number == Tip::Pow && Objects.MenuAsked() && Screens.Skills != nullptr;
		if (Number != Tip::SaveFirst && !Objects.Playing && !bOverTree)
		{
			return Number == Tip::ChapterAim ? EMade::Waits : EMade::Refused;
		}
		FMessageDialog& Message = Screens.Message;
		if (!Message.Gone())
		{
			return EMade::Refused;
		}
		if (Number == Tip::ChapterAim)
		{
			// None before the story's first chapter, nor where a round's boss waits, nor in a round the story's boss is not
			// in, nor on a stage of the round's home: there it counts as told.
			const FCombatSettings& Settings = Objects.Settings;
			const bool bBoss = Objects.Encounter != nullptr && Objects.Encounter->State().HasRoundBoss(Settings.Round);
			const bool bHome = Objects.Exits != nullptr && Objects.Exits->MapStage().bJoinsHome;
			if (Settings.StageLevel == 0 || bBoss || !Settings.bStoryBossHere || bHome)
			{
				return EMade::Shown;
			}
			const std::size_t Story = static_cast<std::size_t>(Settings.StageMode);
			if (FirstAims.size() <= Story)
			{
				return EMade::Refused;
			}
			const int32 Aim = FirstAims[Story] + Settings.StageLevel;
			Message.ShowAside(Aim, AsideFrames, AsidePace, RevealEnd ? RevealEnd(Aim) : 0.0f, AsideUp);
			Dialog = Message.Made();
			return EMade::Shown;
		}
		const std::optional<FTipPages> Told = PagesOf(Number);
		if (!Told)
		{
			return EMade::Refused;
		}
		Message.Show(Told->Pages[0]);
		for (std::size_t Page = 1; Page < Told->Pages.size() && Told->Pages[Page] != -1; ++Page)
		{
			Message.Follow(Told->Pages[Page], 0);
		}
		if (Told->Picture)
		{
			Message.SetPicture(*Told->Picture);
		}
		Dialog = Message.Made();
		return EMade::Shown;
	}

	void FTips::Logic(FRefinedObjects& Objects)
	{
		Sequence.Update([this, &Objects](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			switch (Sequence.Steps()[0])
			{
			case Waiting:
				if (Sequence.OnEntry(0, true))
				{
					Now = -1;
				}
				if (!Queue.empty())
				{
					Now = Queue.front();
					Queue.pop_front();
					Sequence.SetStep(0, Turn);
				}
				break;
			case Turn:
				Sequence.OnEntry(0, true);
				if (Sequence.Ages()[0] < WaitOf(Now))
				{
					break;
				}
				switch (Make(Objects, Now))
				{
				case EMade::Waits:
					break;
				case EMade::Refused:
					// Let go, to be asked again.
					Asked.reset(static_cast<std::size_t>(Now));
					Sequence.StopRepeating = true;
					Sequence.SetStep(0, Waiting);
					break;
				case EMade::Shown:
					Sequence.SetStep(0, Telling);
					break;
				}
				break;
			case Telling:
				if (Sequence.OnEntry(0, true))
				{
					Asked.reset(static_cast<std::size_t>(Now));
					if (FRefinedPlayer* Player = StagePlayer(Objects))
					{
						Player->Progress.TutorialsDone.set(FirstTold + static_cast<std::size_t>(Now));
					}
				}
				if (!DialogUp(Objects))
				{
					Sequence.SetStep(0, Waiting);
				}
				break;
			}
			return true;
		});
	}
}
