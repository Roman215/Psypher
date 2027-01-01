#include "Simulation/Interface/WorldMapScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Math/Approach.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Sound/StageMusic.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** Its own steps (level 1) while it runs. */
		constexpr uint16 SettingUp = 0, TellingChapters = 1, TellingVillage = 2, ChoosingPlace = 3, Going = 4, AskingBase = 5,
			AskingVillage = 6, Leaving = 7;

		/** The map's animation, and its frame's: opening and standing, closing. */
		constexpr int32 MapAnimation = 0, FrameOpens = 1, FrameCloses = 2;
		/** Her marker's by the character; as she goes, the one after. */
		constexpr std::array<int32, 5> Markers{9, 11, 15, 13, 17};
		/** An area's mark where she may go and where the story is; the one she goes to has the one after. */
		constexpr int32 OpenMark = 0x15, StoryMark = 0x13;

		/** The boxes on the map that its places stand at, by their order among their kind. */
		constexpr uint32 PlaceBox = 0x10;
		constexpr std::array<uint32, FWorldMapScreen::Places> PlaceBoxes{7, 10, 3, 4, 14, 13, 0, 8, 16, 17};

		/** Where the cursor goes from each place, up, down, left and right, by the places' rounds (0: nowhere), while the
		 * last place is closed and once it is open. The village is passed over, and the last place while it is closed: the
		 * way is asked again from theirs. */
		constexpr int32 LastPlace = FStory::Rift;
		constexpr int32 Ways[2][FWorldMapScreen::Places][4]{
			{{10, 6, 9, 6}, {0, 8, 4, 0}, {7, 9, 0, 9}, {0, 10, 7, 2}, {8, 0, 6, 0},
				{8, 0, 1, 5}, {0, 3, 0, 4}, {2, 5, 6, 0}, {3, 1, 3, 1}, {4, 1, 3, 8}},
			{{10, 6, 9, 10}, {0, 8, 4, 0}, {7, 1, 0, 1}, {0, 10, 7, 2}, {8, 0, 6, 0},
				{10, 5, 1, 5}, {0, 3, 0, 4}, {2, 5, 10, 0}, {3, 1, 3, 10}, {4, 6, 1, 8}}};

		/** The map eases toward its place, and her marker to hers. */
		constexpr float PanShare = 0.025f, PanMost = 10.0f, PanLeast = 1.0f;
		constexpr float MarkerShare = 0.05f, MarkerSteps = 10.0f;
		/** How near it closes in, and how it comes to that, by the frame she has gone. */
		constexpr float NearZoom = 2.0f, ZoomShare = 0.2f, ZoomMost = 100.0f, ZoomLeast = 0.01f;
		constexpr uint32 GoneAfter = 39;

		/** Words told but once: the chapters may be gone back to, the village may be. They are up for so long at most, and a
		 * button closes them after a while; another chapter's words, sooner. */
		constexpr int32 ChaptersWords = 0x19D, VillageWords = 0x19E, ChapterWords = 0x95, EpilogueWords = 0x96;
		constexpr std::size_t ChaptersTold = 0x17, VillageTold = 0x18;
		constexpr int32 WordsFrames = 180;
		constexpr uint32 WordsLeast = 30, ChapterWordsLeast = 5;
		constexpr int32 BaseQuestion = 0x7D, VillageQuestion = 0x87;
		/** The areas' names by their rounds, and Valentine's as the capital. */
		constexpr int32 NamesBefore = 0x55, CapitalName = 0x60;
		/** The books' names, by their characters. */
		constexpr int32 BookNames = 0x349;

		namespace Parameter
		{
			/** The map's bounds, and how far they open as it is seen nearer. */
			constexpr std::size_t MostX = 0x163E, MostY = 0x163F, LeastX = 0x1640, LeastY = 0x1641;
			constexpr std::size_t NearMostX = 0x1642, NearMostY = 0x1643, NearLeastX = 0x1644, NearLeastY = 0x1645;
			constexpr std::size_t SecondGameLevels = 0x1A0B;
		}
	}

	FWorldMapScreen::FWorldMapScreen(FStory& InStory, const FSpriteAnimationSet* Sprites) : Story(InStory)
	{
		SetAnimations(Sprites);
		Map.SetAnimations(Sprites);
	}

	void FWorldMapScreen::Pose()
	{
		Simulation::FMatrix44 Matrix = Simulation::FMatrix44::Identity();
		Matrix.Rows[0][0] = Matrix.Rows[1][1] = Scale;
		Matrix.Rows[3][0] = Place[0];
		Matrix.Rows[3][1] = Place[1];
		Map.Pose(Matrix, 0, 0);
	}

	std::optional<std::array<float, 2>> FWorldMapScreen::Corner(int32 InPlace, bool bDrawn) const
	{
		const auto Box = Simulation::FindPosedBox(Map.Picture(), PlaceBox,
			bDrawn ? Simulation::ESpriteSpace::World : Simulation::ESpriteSpace::Local, PlaceBoxes[static_cast<std::size_t>(InPlace)]);
		return Box ? std::optional(Box->Corner(0, Simulation::EMultiplyAdd::Rounded)) : std::nullopt;
	}

	void FWorldMapScreen::MovePan(const FRefinedParameters& Parameters)
	{
		const std::optional<std::array<float, 2>> At = Corner(Chosen, false);
		const std::array<float, 2> Goal = At ? std::array{-(Scale * (*At)[0]), -(Scale * (*At)[1])} : Place;
		const std::array<float, 2> Least{Parameters.Float(Parameter::LeastX), Parameters.Float(Parameter::LeastY)};
		const std::array<float, 2> Most{Parameters.Float(Parameter::MostX), Parameters.Float(Parameter::MostY)};
		if (Scale <= 1.0f)
		{
			Simulation::Ease(Goal, PanShare, PanMost, PanLeast, Place);
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Place[Axis] = Place[Axis] < Least[Axis] ? Least[Axis] : std::min(Most[Axis], Place[Axis]);
			}
			return;
		}
		// Seen nearer it goes there at once, its bounds opened by as much. Down, the furthest one is reckoned from the bound
		// across, as the game has it.
		const float Nearer = Scale - 1.0f;
		const std::array<float, 2> NearLeast{Parameters.Float(Parameter::NearLeastX), Parameters.Float(Parameter::NearLeastY)};
		const std::array<float, 2> NearMost{Parameters.Float(Parameter::NearMostX), Parameters.Float(Parameter::NearMostY)};
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			const float From = Nearer * (NearLeast[Axis] - Least[Axis]) + Least[Axis];
			const float To = (NearMost[Axis] - Most[0]) * Nearer + Most[Axis];
			Place[Axis] = Goal[Axis] < From ? From : std::min(To, Goal[Axis]);
		}
	}

	void FWorldMapScreen::Follow(const FScreenFrame& Frame, bool bGoes)
	{
		MovePan(Frame.Objects.Parameters());
		// Her marker and the marks stand on the map as it was last drawn.
		const std::array<float, 2> Goal = Corner(Chosen, true).value_or(HerPlace);
		if (Scale <= 1.0f)
		{
			Simulation::Ease(Goal, MarkerShare, MarkerSteps, MarkerSteps, HerPlace);
		}
		else
		{
			HerPlace = Goal;
		}
		for (int32 Index = 0; Index < Places; ++Index)
		{
			FMark& Mark = AreaMarks[static_cast<std::size_t>(Index)];
			const EAreaStands Stands = Story.Area(Index + 1);
			Mark.Animation = Stands == EAreaStands::Closed || Index == Village ? -1
				: (Stands == EAreaStands::Story ? StoryMark : OpenMark) + (bGoes && Index == Chosen ? 1 : 0);
			Mark.Place = Corner(Index, true).value_or(Mark.Place);
		}
	}

	void FWorldMapScreen::Tell(const FScreenFrame& Frame)
	{
		const int32 Number = Chosen + 1;
		const FRoundInfoEntry* Round = Story.Round(Number);
		Words.Chapter = Story.Chapter();
		Words.Reached = Story.Reached();
		Words.bVillageOpen = Story.TownOpen();
		Words.Name = Number == 1 && Story.ValentineIsCapital() ? CapitalName : NamesBefore + Number;
		Words.bStoryHere = Story.Area(Number) == EAreaStands::Story;
		Words.Level.reset();
		if (Story.Area(Number) != EAreaStands::Closed)
		{
			Words.Level = Round->First + (Frame.Objects.Settings.bSecondGame
				? Frame.Objects.Parameters().Int(Parameter::SecondGameLevels) : 0);
		}
	}

	void FWorldMapScreen::SetUp(FScreenFrame& Frame)
	{
		for (int32 Number = 1; Number <= FStory::Town; ++Number)
		{
			if (Story.Area(Number) == EAreaStands::Story)
			{
				Chosen = Number - 1;
			}
		}
		const std::size_t Character = static_cast<std::size_t>(Frame.Player.Character);
		HerMarker = Character < Markers.size() ? Markers[Character] : Markers[0];
		Map.Change(MapAnimation);
		Pose();
		Panel.Change(FrameOpens);
		if (FStageMusic* Music = Frame.Objects.Music())
		{
			Music->OverTheWorld();
		}
	}

	bool FWorldMapScreen::ToldOnce(FScreenFrame& Frame)
	{
		const bool bChapters = Sequence.Steps()[1] == TellingChapters;
		if (bChapters ? Story.Reached() < 2 : !Story.TownOpen())
		{
			return true;
		}
		if (Sequence.OnEntry(1, true))
		{
			auto& Told = Frame.Player.Progress.TutorialsDone;
			const std::size_t Bit = bChapters ? ChaptersTold : VillageTold;
			if (Told.test(Bit))
			{
				return true;
			}
			Told.set(Bit);
			Frame.Screens.Message.ShowBriefly(bChapters ? ChaptersWords : VillageWords, WordsLeast, WordsFrames);
			return false;
		}
		return Frame.Screens.Message.Gone();
	}

	void FWorldMapScreen::ChooseChapter(FScreenFrame& Frame)
	{
		const int32 Reached = Story.Reached(), Played = Story.Chapter();
		if (Reached < 2)
		{
			return;
		}
		// Round from either end: the first is the first chapter, the last the one reached.
		int32 Next = Played;
		if (Frame.Pressed(ELogicalInput::MenuOption))
		{
			Next = 1 < Played ? Played - 1 : Reached;
		}
		else if (Frame.Pressed(ELogicalInput::MenuOther))
		{
			Next = Played < Reached ? Played + 1 : 1;
		}
		else
		{
			return;
		}
		// The place chosen stays so, though the chapter may have closed it: it is then refused.
		Story.GoToChapter(Next);
		Frame.Screens.Message.ShowBriefly(Next == FStory::LastChapter ? EpilogueWords : ChapterWords, ChapterWordsLeast, WordsFrames);
		Frame.Screens.Message.NameLine(BookNames + Frame.Player.Character, Next);
		Frame.PlaySound(MenuSound::ChapterChosen);
	}

	std::optional<int32> FWorldMapScreen::Toward(std::size_t Way) const
	{
		const bool bLastOpen = Story.Area(LastPlace) != EAreaStands::Closed;
		int32 Number = Chosen + 1;
		do
		{
			Number = Ways[bLastOpen ? 1 : 0][Number - 1][Way];
		}
		while (Number == FStory::Town || (Number == LastPlace && !bLastOpen));
		return Number != 0 ? std::optional(Number - 1) : std::nullopt;
	}

	void FWorldMapScreen::Choosing(FScreenFrame& Frame)
	{
		if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Sequence.SetStep(1, AskingBase);
			return;
		}
		if (Story.TownOpen() && Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			Sequence.SetStep(1, AskingVillage);
			return;
		}
		ChooseChapter(Frame);
		constexpr std::array Ahead{ELogicalInput::MenuUp, ELogicalInput::MenuDown, ELogicalInput::MenuLeft,
			ELogicalInput::MenuRight};
		for (std::size_t Way = 0; Way < Ahead.size(); ++Way)
		{
			if (Frame.Repeated(Ahead[Way]))
			{
				if (const std::optional<int32> Next = Toward(Way))
				{
					Chosen = *Next;
					Frame.PlaySound(MenuSound::Cursor);
				}
				break;
			}
		}
		Follow(Frame, false);
		Tell(Frame);
		if (Frame.Pressed(ELogicalInput::MenuConfirm) && Frame.Answer(Story.Area(Chosen + 1) != EAreaStands::Closed))
		{
			Answer = Chosen;
			Sequence.SetStep(1, Going);
		}
	}

	void FWorldMapScreen::Asking(FScreenFrame& Frame, int32 Message, int32 Answers)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(1, true))
		{
			Question.Ask(Message);
			return;
		}
		if (!Question.Closed())
		{
			return;
		}
		if (Question.Answer() != FQuestionDialog::EAnswer::Yes)
		{
			Sequence.SetStep(1, ChoosingPlace);
			return;
		}
		Answer = Answers;
		Sequence.SetStep(1, Leaving);
	}

	void FWorldMapScreen::WhileOpening(FScreenFrame&) { Sequence.SetStep(0, ScreenStep::Running); }
	void FWorldMapScreen::WhileClosing(FScreenFrame&) { Sequence.SetStep(0, ScreenStep::Closed); }

	void FWorldMapScreen::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case SettingUp:
			SetUp(Frame);
			Follow(Frame, false);
			Tell(Frame);
			Sequence.SetStep(1, TellingChapters);
			break;
		case TellingChapters:
		case TellingVillage:
			if (ToldOnce(Frame))
			{
				Sequence.NextStep(1);
			}
			break;
		case ChoosingPlace:
			Choosing(Frame);
			break;
		case Going:
			if (Sequence.OnEntry(1, true))
			{
				++HerMarker;
			}
			Simulation::Ease(NearZoom, ZoomShare, ZoomMost, ZoomLeast, Scale);
			Follow(Frame, true);
			if (Sequence.Ages()[1] == GoneAfter)
			{
				Sequence.SetStep(1, Leaving);
			}
			break;
		case AskingBase:
			Asking(Frame, BaseQuestion, ToBase);
			break;
		case AskingVillage:
			Asking(Frame, VillageQuestion, Village);
			break;
		case Leaving:
			if (Sequence.OnEntry(1, true))
			{
				bGoing = true;
				Panel.Change(FrameCloses);
			}
			if (Panel.Marked())
			{
				Close();
			}
			break;
		default:
			break;
		}
		Pose();
	}

	void FWorldMapScreen::FinishPictures()
	{
		Map.Step();
		Panel.Step();
	}
}
