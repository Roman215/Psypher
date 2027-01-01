#include "Simulation/Interface/BookshelfScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Sound/StageMusic.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** How far the shelf moves at most, the frames it takes, and the least it goes in one. */
			constexpr int32 MostLeft = 0x18F8, MostRight = 0x18F9, MostUp = 0x18FA, MostDown = 0x18FB, Time = 0x18FC,
				LeastAcross = 0x18FD, LeastDown = 0x18FE;
		}
		constexpr int32 DarkensIn = 60, LightensIn = 120;
		constexpr int32 AsksToStop = 0x88;
		/** The last battles' book and the attic's, under which the shelf has a music of its own. */
		constexpr int32 LateMode = 5;

		/** Books that are whole with their first page. */
		bool HasOnePage(int32 Place)
		{
			return (6 <= Place && Place <= 31) || (102 <= Place && Place <= 161);
		}
	}

	bool FBookshelfScreen::IsThere(const FInventoryProgress& Progress, int32 Place)
	{
		return Progress.TextFound[static_cast<std::size_t>(Place)] != 0;
	}

	bool FBookshelfScreen::IsNew(const FInventoryProgress& Progress, int32 Place)
	{
		return Progress.TextFound[static_cast<std::size_t>(Place)] == 1;
	}

	void FBookshelfScreen::SetSheet(const FSpriteAnimationSet* Set)
	{
		bSheet = true;
		FScreenSprite Shelf;
		Shelf.SetAnimations(Set);
		Shelf.Change(0);
		Shelf.Pose(Simulation::FMatrix44::Identity(), 0, 0);
		for (std::size_t Index = 0; Index < Corners.size(); ++Index)
		{
			if (const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(Shelf.Picture(), 0,
				Simulation::ESpriteSpace::World, static_cast<uint32>(Index)))
			{
				Corners[Index] = Box->Corner(0, Simulation::EMultiplyAdd::Rounded);
			}
		}
	}

	FBookshelfScreen::EButtons FBookshelfScreen::Buttons() const
	{
		if (!Running())
		{
			return EButtons::None;
		}
		if (Sequence.Steps()[1] == SeesArtworks)
		{
			return Pictures != nullptr && Pictures->TellsButtons() ? EButtons::Artworks : EButtons::None;
		}
		return Sequence.Steps()[1] == ReadsBook ? EButtons::Book : EButtons::Shelf;
	}

	bool FBookshelfScreen::Pass(const FInventoryProgress& Progress, int32 Ways, int32 By)
	{
		const auto [First, Last, Row] = Books();
		if (First == Last)
		{
			return false;
		}
		for (int32 Next = Place + Ways * By; First <= Next && Next <= Last; Next += Ways)
		{
			if (IsThere(Progress, Next))
			{
				Place = Next;
				return true;
			}
		}
		if (By != 1)
		{
			return false;
		}
		for (int32 Next = 0 < Ways ? First : Last; First <= Next && Next <= Last; Next += Ways)
		{
			if (IsThere(Progress, Next))
			{
				Place = Next;
				return true;
			}
		}
		return false;
	}

	void FBookshelfScreen::ToKind(const FInventoryProgress& Progress, int32 InKind)
	{
		Category = InKind;
		// The first there is, up to where the next kind begins.
		const int32 First = Books().First;
		const int32 End = static_cast<std::size_t>(Category) + 1 < Kinds.size() ? Kinds[static_cast<std::size_t>(Category) + 1].First : First;
		Place = First;
		for (int32 Next = First; Next < End; ++Next)
		{
			if (IsThere(Progress, Next))
			{
				Place = Next;
				break;
			}
		}
	}

	void FBookshelfScreen::Aim(const FScreenFrame& Frame)
	{
		constexpr float Far = 100.0f;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		To = Corners[static_cast<std::size_t>(Places + Category)];
		To[0] = std::clamp(To[0], Parameters.Float(Parameter::MostLeft), Parameters.Float(Parameter::MostRight));
		To[1] = std::clamp(To[1], Parameters.Float(Parameter::MostUp), Parameters.Float(Parameter::MostDown));
		Time = Far < std::hypot(To[0] - At[0], To[1] - At[1]) ? Parameters.Float(Parameter::Time) : 1.0f;
	}

	void FBookshelfScreen::Move(const FScreenFrame& Frame)
	{
		constexpr float Most = 500.0f;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Share = 1.0f / Time;
		Simulation::StepToward(At[0], To[0], Share, Most, Parameters.Float(Parameter::LeastAcross));
		Simulation::StepToward(At[1], To[1], Share, Most, Parameters.Float(Parameter::LeastDown));
		if (At == To && !Out)
		{
			StepOut(Frame.Player.Progress);
		}
	}

	void FBookshelfScreen::StepOut(const FInventoryProgress& Progress)
	{
		Out = IsThere(Progress, Place) ? std::optional(Place) : std::nullopt;
	}

	void FBookshelfScreen::WhileOpening(FScreenFrame& Frame)
	{
		constexpr uint16 Sounds = 0, Leaves = 1, Darkens = 2, Comes = 3, AwaitsLeaves = 4, AwaitsLight = 5;
		const FInventoryProgress& Progress = Frame.Player.Progress;
		switch (Sequence.Steps()[1])
		{
		case Sounds:
		{
			if (!bSheet)
			{
				return;
			}
			ToKind(Progress, 0);
			Place = Opened.Place.value_or(Place);
			StepOut(Progress);
			Aim(Frame);
			Time = 1.0f;
			const FStageExits* Exits = Frame.Objects.Exits;
			bOwnMusic = Frame.Objects.Settings.StageMode == LateMode || Exits == nullptr || Exits->MapStage().bJoinsHome;
			if (FStageMusic* Music = bOwnMusic ? Frame.Objects.Music() : nullptr)
			{
				Music->OpenShelf();
			}
			bBehindLeaves = Frame.Player.Character != PlayerCharacter::Alice && Frame.Objects.Settings.StageMode != LateMode;
			Sequence.SetStep(1, bBehindLeaves ? Leaves : Darkens);
			break;
		}
		case Leaves:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Leaves.Begin(Frame.Player.Character, true);
			}
			if (Frame.Screens.Leaves.Covers())
			{
				Sequence.SetStep(1, Comes);
			}
			break;
		case Darkens:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
			}
			else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::In, LightensIn);
				Sequence.SetStep(1, Comes);
			}
			break;
		case Comes:
			bShown = true;
			Sequence.SetStep(1, bBehindLeaves ? AwaitsLeaves : AwaitsLight);
			break;
		default:
			if (Sequence.Steps()[1] == AwaitsLeaves ? !Frame.Screens.Leaves.Goes() : Frame.Screens.Fade.Over(FScreenFade::EWay::In))
			{
				bCovers = bBehindLeaves;
				Sequence.SetStep(0, ScreenStep::Running);
			}
			break;
		}
		Move(Frame);
	}

	void FBookshelfScreen::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case Chooses:
			Choose(Frame);
			break;
		case Asks:
		{
			FQuestionDialog& Question = Frame.Screens.Question;
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(AsksToStop);
			}
			else if (Question.Closed())
			{
				if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					Close();
				}
				else
				{
					Sequence.SetStep(1, Chooses);
				}
			}
			break;
		}
		case ReadsBook:
			Read(Frame);
			break;
		default:
			See(Frame);
			break;
		}
		Move(Frame);
	}

	void FBookshelfScreen::Choose(FScreenFrame& Frame)
	{
		using enum ELogicalInput;
		const FInventoryProgress& Progress = Frame.Player.Progress;
		const bool bHasRows = 0 < Category && static_cast<std::size_t>(Category) + 1 < Kinds.size();
		const int32 Count = static_cast<int32>(Kinds.size());
		bool bMoved = false;
		if (Frame.Repeated(MenuLeft)) { bMoved = Pass(Progress, -1, 1); }
		else if (Frame.Repeated(MenuRight)) { bMoved = Pass(Progress, 1, 1); }
		else if (bHasRows && Frame.Repeated(MenuUp)) { bMoved = Pass(Progress, -1, Books().Row); }
		else if (bHasRows && Frame.Repeated(MenuDown)) { bMoved = Pass(Progress, 1, Books().Row); }
		else if (Frame.Repeated(MenuBack) || Frame.Repeated(MenuNext))
		{
			Frame.PlaySound(MenuSound::RingChanges);
			ToKind(Progress, (Category + (Frame.Repeated(MenuBack) ? Count - 1 : 1)) % Count);
			bMoved = true;
		}
		else if (Frame.Pressed(MenuConfirm))
		{
			if (IsThere(Progress, Place))
			{
				Frame.PlaySound(MenuSound::Decided);
				Sequence.SetStep(1, Place == static_cast<int32>(FInventoryProgress::Artworks) ? SeesArtworks : ReadsBook);
			}
		}
		else if (Frame.Pressed(MenuCancel))
		{
			Sequence.SetStep(1, Asks);
		}
		if (bMoved)
		{
			Frame.PlaySound(MenuSound::Cursor);
			Out.reset();
			Aim(Frame);
		}
	}

	void FBookshelfScreen::Read(FScreenFrame& Frame)
	{
		constexpr uint16 Opens = 0, IsOpen = 1, PutAway = 2, ToAnother = 3;
		using enum ELogicalInput;
		FInventoryProgress& Progress = Frame.Player.Progress;
		switch (Sequence.Steps()[2])
		{
		case Opens:
		{
			const auto Index = static_cast<std::size_t>(Place);
			bReads = true;
			Book = std::make_unique<FBookReading>(EntryOf(Progress, Place));
			Progress.TextFound[Index] = 2;
			Sequence.SetStep(2, IsOpen);
			break;
		}
		case IsOpen:
			if (Frame.Pressed(MenuCancel))
			{
				Frame.PlaySound(MenuSound::Cancelled);
				Book->End();
				Sequence.SetStep(2, PutAway);
			}
			else if (Frame.Repeated(MenuBack) || Frame.Repeated(MenuNext))
			{
				Frame.PlaySound(MenuSound::Cursor);
				Book->End();
				(void)Pass(Progress, Frame.Repeated(MenuBack) ? -1 : 1, 1);
				StepOut(Progress);
				Sequence.SetStep(2, ToAnother);
			}
			break;
		default:
			if (Book == nullptr)
			{
				if (Sequence.Steps()[2] == ToAnother)
				{
					Sequence.SetStep(2, Opens);
				}
				else
				{
					bReads = false;
					Sequence.SetStep(1, Chooses);
				}
			}
			break;
		}
	}

	void FBookshelfScreen::See(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(2, true))
		{
			bReads = true;
			Pictures = std::make_unique<FArtworksScreen>();
			Frame.Player.Progress.TextFound[static_cast<std::size_t>(Place)] = 2;
		}
		else if (Pictures == nullptr)
		{
			bReads = false;
			Sequence.SetStep(1, Chooses);
		}
	}

	void FBookshelfScreen::WhileClosing(FScreenFrame& Frame)
	{
		constexpr uint16 Sounds = 0, Leaves = 1, Darkens = 2;
		switch (Sequence.Steps()[1])
		{
		case Sounds:
			if (FStageMusic* Music = bOwnMusic ? Frame.Objects.Music() : nullptr)
			{
				if (Opened.bToSilence) { Music->Silence(); }
				else { Music->Resume(Frame.Objects.MusicBattle()); }
			}
			Sequence.SetStep(1, bBehindLeaves ? Leaves : Darkens);
			break;
		case Leaves:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Leaves.Begin(Frame.Player.Character, false);
			}
			if (Frame.Screens.Leaves.Covers())
			{
				bShown = bCovers = false;
			}
			if (!Frame.Screens.Leaves.Goes())
			{
				bShown = bCovers = false;
				Sequence.SetStep(0, ScreenStep::Closed);
			}
			break;
		default:
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, DarkensIn);
			}
			else if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::In, LightensIn);
				bShown = false;
				Sequence.SetStep(0, ScreenStep::Closed);
			}
			break;
		}
	}

	void FBookshelfScreen::Carry(FScreenFrame& Frame)
	{
		if (Book != nullptr)
		{
			Book->Logic(Frame);
			if (Book->Over()) { Book.reset(); }
		}
		if (Pictures != nullptr)
		{
			Pictures->Logic(Frame);
			if (Pictures->Closed()) { Pictures.reset(); }
		}
	}

	void FBookshelfScreen::FinishPictures()
	{
		if (Book != nullptr)
		{
			Book->Finish();
		}
	}

	int32 FBookshelfScreen::EntryOf(const FInventoryProgress& Progress, int32 Place)
	{
		const int32 Pages = Progress.TextCopies[static_cast<std::size_t>(Place)];
		return Place * FBookReading::Levels + std::clamp(Pages, 1, HasOnePage(Place) ? 1 : FBookReading::Levels) - 1;
	}

	void FTextPageScreen::WhileOpening(FScreenFrame& Frame)
	{
		constexpr int32 ShowsThrough = 15;
		if (Sequence.OnEntry(0, true))
		{
			Frame.Screens.CrossFade.Begin(ShowsThrough);
		}
		else if (Frame.Screens.CrossFade.Covers())
		{
			bShown = true;
			Book = std::make_unique<FBookReading>(Entry);
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FTextPageScreen::WhileRunning(FScreenFrame& Frame)
	{
		constexpr uint32 StandsFor = 90;
		if (Book == nullptr)
		{
			Sequence.SetStep(0, ScreenStep::Closing);
		}
		else if (StandsFor < Sequence.Ages()[0] && Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Book->End();
		}
	}

	void FTextPageScreen::WhileClosing(FScreenFrame& Frame)
	{
		constexpr int32 ShowsThrough = 8;
		if (Sequence.OnEntry(0, true))
		{
			Frame.Screens.CrossFade.Begin(ShowsThrough);
		}
		else if (Frame.Screens.CrossFade.Covers())
		{
			bShown = false;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FTextPageScreen::Carry(FScreenFrame& Frame)
	{
		if (Book != nullptr)
		{
			Book->Logic(Frame);
			if (Book->Over()) { Book.reset(); }
		}
	}

	void FTextPageScreen::FinishPictures()
	{
		if (Book != nullptr)
		{
			Book->Finish();
		}
	}
}
