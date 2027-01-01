#include "Simulation/Player/Alice.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/AliceParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Props/AtticThings.h"
#include "Simulation/Story/GameSave.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter = AliceParameter;

		/** Her commands' slots as her actions allow them: what she may take, what she may put down, walking or crouching. */
		constexpr uint32 Taking = 0x28, Leaving = 0x60000050, Moving = 0x60000000, OnlyWalking = 0x40000000, Rising = 4,
			CatOff = 0x80, FromShelf = 0x1000, All = 0xFFFFFFFF;

		/** How near to a thing she goes to take it, and to the chair and the shelf. */
		constexpr float TakeReach = 10.0f, PlaceReach = 15.0f;

		/** What the attic asks: the chosen book's, the first's line; what the cat, the shelf and the last book ask, and whether a
		 * book of the order begun is to be taken from it. */
		namespace Asks
		{
			constexpr int32 OpenBook = 0x368, SeeFilms = 0x36F, LookThroughShelf = 0x370, WhichEnding = 0x6F2, LeaveOrder = 0x90;
		}

		namespace Voice
		{
			constexpr int32 SitsWithBook = 0x2E7, OfCat = 0x2E8, Alone = 0x2EA;
			constexpr uint32 Half = 50, Always = 0;
			constexpr int32 ComingOut[] = {747, 748, 749, 751};
		}

		namespace Heard
		{
			constexpr int32 DoorOpens = 0xE9, DoorShuts = 0xEA;
		}

		/** The moment after her yes. */
		constexpr uint32 AfterYes = 90;
	}

	bool FAlice::StepAction()
	{
		switch (Action())
		{
		case ObjectAction::Entrance: Enter(); return true;
		case ObjectAction::Readied: Readied(); return true;
		case PlayerAction::Idle: Stand(); return true;
		default: return RunCharacterAction(Action()) || RunAction(Action());
		}
	}

	bool FAlice::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case AliceAction::SitDown: SitDown(); return true;
		case AliceAction::Seated: Sit(); return true;
		case AliceAction::StandUp: StandUp(); return true;
		case AliceAction::TakeBook: TakeBook(); return true;
		case AliceAction::PutBookDown: PutBookDown(); return true;
		case AliceAction::TakeCat: TakeCat(); return true;
		case AliceAction::PutCatDown: PutCatDown(); return true;
		case AliceAction::CatOffLap: PutCatOff(); return true;
		case AliceAction::OpenBook: OpenBook(); return true;
		case AliceAction::ToShelf: GoToShelf(); return true;
		case AliceAction::AtShelf: StandAtShelf(); return true;
		case AliceAction::LeaveShelf: LeaveShelf(); return true;
		case AliceAction::ComeOut: ComeOut(); return true;
		default: return false;
		}
	}

	void FAlice::Ask(int32 Message, bool bNoFirst) { Objects->Screens.Question.Ask(Message, bNoFirst); }

	std::optional<bool> FAlice::Answered()
	{
		const FQuestionDialog& Question = Objects->Screens.Question;
		return Question.Closed() ? std::optional(Question.Answer() == FQuestionDialog::EAnswer::Yes) : std::nullopt;
	}

	bool FAlice::Visit(EAtticScreen Screen, uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0)
		{
			if (AfterYes <= Sequence.Ages()[Level])
			{
				if (Screen == EAtticScreen::Bookshelf ? !Objects->AskShelf() : !Objects->AskArchive())
				{
					return false;
				}
				Attic().Asked = Screen;
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		if (!Objects->MenuAsked())
		{
			Attic().Asked = EAtticScreen::None;
		}
		return Attic().Asked == EAtticScreen::None;
	}

	bool FAlice::WalkTo(std::array<float, 2> Point, float Reach, uint32 First, uint32 Second)
	{
		constexpr uint32 Level = 2;
		constexpr uint16 SetsOut = 0, Walks = 1, Arrived = 2;
		const uint16 Step = Sequence.Steps()[Level];
		const float Own = Body.Motion.Position[0];
		if (Step == Arrived)
		{
			return true;
		}
		if (Step == SetsOut)
		{
			if (Sequence.OnEntry(Level, true))
			{
				if (std::fabs(Point[0] - Own) < Reach)
				{
					return true;
				}
				const bool bBehind = (Point[0] - Own) * FacingX < 0.0f;
				ChangeAnimation(bBehind ? 10002 : 10003);
				if (bBehind)
				{
					FacingX = -FacingX;
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Walks);
			}
		}
		else
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10004);
			}
			const bool bPassed = 0.0f < VelocityX ? Point[0] <= Own : Own <= Point[0];
			if (bPassed || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.SetStep(Level, Arrived);
			}
			if (!AskCommands(true, First, 2))
			{
				AskCommands(true, Second, 2);
			}
		}
		SteerToward(Point, WalkSpeeds(), false, false);
		return false;
	}

	void FAlice::Enter()
	{
		ObjectFlags[1] |= Object1::PassesViewWalls;
		constexpr uint16 Begins = 0, Comes = 1;
		constexpr float Zoom = 1.1f;
		switch (Sequence.Steps()[1])
		{
		case Begins:
			if (Sequence.OnEntry(1, true))
			{
				FStageCameraSequence& View = Objects->Camera().Sequence;
				View.Pose.Zoom = Zoom;
				View.SetMode(EStageCameraMode::FollowX);
				ChangeAnimation(10004);
				SetVelocity({0.0f, 0.0f});
			}
			Sequence.SetStep(1, Comes);
			return;
		case Comes:
			if (Attic().ComesOutOf)
			{
				SitWithBook(*Attic().ComesOutOf);
			}
			else if (!WalkIn())
			{
				return;
			}
			Sequence.SetStep(1, Comes + 1);
			return;
		default:
			Request(ObjectAction::Readied);
			return;
		}
	}

	bool FAlice::WalkIn()
	{
		constexpr uint32 Level = 2;
		constexpr uint16 Waits = 0, DoorOpens = 1, DoorShuts = 2, Walks = 3;
		constexpr float Outside = -50.0f;
		constexpr uint32 OpenFor = 81, ShutAfter = 21;
		switch (Sequence.Steps()[Level])
		{
		case Waits:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10004);
				Body.Motion.Position[0] = Outside;
			}
			if (AllBooksLie())
			{
				Sequence.SetStep(Level, DoorOpens);
			}
			return false;
		case DoorOpens:
		case DoorShuts:
		{
			const bool bOpens = Sequence.Steps()[Level] == DoorOpens;
			if (Sequence.OnEntry(Level, true))
			{
				Objects->PlaySound(bOpens ? Heard::DoorOpens : Heard::DoorShuts);
			}
			if ((bOpens ? OpenFor : ShutAfter) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, bOpens ? DoorShuts : Walks);
			}
			return false;
		}
		case Walks:
		{
			VelocityX = GainedSpeed(VelocityX, MoveAcceleration(), MoveTopSpeed());
			const float In = Parameters.Float(Parameter::ComesInTo);
			if (Body.Motion.Position[0] < In)
			{
				return false;
			}
			Body.Motion.Position[0] = In;
			return true;
		}
		default: return false;
		}
	}

	void FAlice::SitWithBook(int32 Number)
	{
		constexpr float BeforeChair = 530.0f;
		Body.Motion.Position[0] = BeforeChair;
		FacingX = -1.0f;
		const std::size_t Index = static_cast<std::size_t>(Number);
		Held = ReachedBook = Books[Index < Books.size() ? Index : 0];
		Carried = ECarried::Book;
		Place = EPlace::Chair;
	}

	void FAlice::Readied()
	{
		if (!AskCommands(true, Moving, 2))
		{
			Request(Attic().ComesOutOf ? AliceAction::ComeOut : PlayerAction::Idle);
		}
	}

	void FAlice::Stand()
	{
		constexpr uint16 Rests = 0, Stirs = 1, SeesCat = 2, LooksUp = 3;
		constexpr int32 AtCat = 4;
		const bool bUp = Holds(ELogicalInput::Up);
		if (!bUp && Presses(ELogicalInput::MenuEquip))
		{
			PlaySound(MenuSound::Decided);
			Objects->AskAtticMenu();
		}
		switch (Sequence.Steps()[1])
		{
		case Rests:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(10000);
			}
			if (Cat != nullptr && Carried == ECarried::Nothing && Cat->BeginsToNuzzle())
			{
				Sequence.SetStep(1, SeesCat);
			}
			else if (bUp)
			{
				Sequence.SetStep(1, LooksUp);
			}
			else if (StirsAfter <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Stirs);
			}
			break;
		case Stirs:
		case SeesCat:
			if (Sequence.OnEntry(1, true))
			{
				const bool bStirs = Sequence.Steps()[1] == Stirs;
				ChangeAnimation(bStirs ? AlicePose::Stir : AtCat);
				if (bStirs)
				{
					StirsAfter = DrawStirring();
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Rests);
			}
			break;
		case LooksUp:
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(AlicePose::LookUp);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
				break;
			case 1:
				ChangeAnimation(AlicePose::LooksUp);
				if (!bUp)
				{
					Sequence.SetStep(2, 2);
				}
				break;
			case 2:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(AlicePose::LookDown);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(1, Rests);
				}
				break;
			default: break;
			}
			break;
		default: break;
		}
		AskCommands(true, All, 0);
	}

	void FAlice::SitDown()
	{
		constexpr uint16 Goes = 0, Sits = 1, Settles = 2;
		switch (Sequence.Steps()[1])
		{
		case Goes:
			if (WalkTo(ChairPlace, PlaceReach, Taking, Leaving))
			{
				Sequence.SetStep(1, Sits);
			}
			return;
		case Sits:
			if (Sequence.OnEntry(1, true))
			{
				Place = EPlace::Chair;
				SetVelocity({0.0f, 0.0f});
				Body.Motion.Position = ChairPlace;
				if (FacingX <= 0.0f)
				{
					ChangeAnimation(AlicePose::SitFromRight);
				}
				else
				{
					ChangeAnimation(AlicePose::SitFromLeft);
					FacingX = -1.0f;
				}
			}
			if (AnimationEnded())
			{
				if (Carried != ECarried::Nothing)
				{
					Sequence.SetStep(1, Settles);
				}
				else
				{
					Request(AliceAction::Seated);
				}
			}
			AskCommands(true, Rising, 2);
			return;
		case Settles:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(AlicePose::Settle);
				if (Carried == ECarried::Book)
				{
					Speak(Voice::SitsWithBook, Voice::Half);
				}
			}
			if (AnimationEnded())
			{
				Request(AliceAction::Seated);
			}
			AskCommands(true, Rising, 2);
			return;
		default: return;
		}
	}

	void FAlice::Sit()
	{
		if (Sequence.OnEntry(0, true))
		{
			Sequence.SetStep(1, static_cast<uint16>(Carried));
		}
		switch (static_cast<ECarried>(Sequence.Steps()[1]))
		{
		case ECarried::Nothing: SitAlone(); return;
		case ECarried::Cat: SitWithCat(); return;
		case ECarried::Book: SitWithBook(); return;
		}
	}

	void FAlice::SitAlone()
	{
		constexpr uint32 Level = 2, OneWay = 50;
		constexpr uint16 Rests = 0, Dawdles = 1;
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == Rests)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(AlicePose::Sit);
			}
			if (Holds(ELogicalInput::Up))
			{
				if (!bSpokeAlone)
				{
					bSpokeAlone = Speak(Voice::Alone, Voice::Half);
				}
				Sequence.SetStep(Level, static_cast<uint16>(Dawdles + (OneWay <= Random.Next() % 100 ? 1 : 0)));
			}
		}
		else
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Step == Dawdles ? AlicePose::Dawdle : AlicePose::DawdleOther);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Rests);
			}
		}
		AskCommands(true, Rising, 2);
	}

	void FAlice::SitWithCat()
	{
		constexpr uint32 Level = 2;
		constexpr uint16 Asks = 0, Sees = 1, Rests = 2, Strokes = 3;
		switch (Sequence.Steps()[Level])
		{
		case Asks:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(AlicePose::Sit);
				Ask(Asks::SeeFilms);
				return;
			}
			if (const std::optional<bool> Answer = Answered())
			{
				Sequence.SetStep(Level, *Answer ? Sees : Rests);
			}
			return;
		case Sees:
			if (Visit(EAtticScreen::Archive, Level + 1))
			{
				Sequence.SetStep(Level, Rests);
			}
			return;
		case Rests:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(AlicePose::Sit);
			}
			if (Presses(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(Level, Asks);
				return;
			}
			if (Holds(ELogicalInput::Up))
			{
				Sequence.SetStep(Level, Strokes);
			}
			break;
		case Strokes:
			if (Sequence.OnEntry(Level, true))
			{
				if (!bSpokeOfCat)
				{
					bSpokeOfCat = Speak(Voice::OfCat, Voice::Half);
				}
				ChangeAnimation(AlicePose::Dawdle);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Rests);
			}
			if (Presses(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(Level, Asks);
				return;
			}
			break;
		default: return;
		}
		AskCommands(true, CatOff, 2);
	}

	void FAlice::SitWithBook()
	{
		constexpr uint32 Level = 2;
		constexpr uint16 Asks = 0, Rests = 1, Dawdles = 2;
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == Asks)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(AlicePose::Sit);
				Ask(Asks::OpenBook + Held->Number);
				return;
			}
			if (const std::optional<bool> Answer = Answered())
			{
				if (*Answer)
				{
					Request(AliceAction::OpenBook);
				}
				else
				{
					Sequence.SetStep(Level, Rests);
				}
			}
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			if (Step == Rests)
			{
				ChangeAnimation(AlicePose::Sit);
			}
			else
			{
				SetAnimation(AlicePose::Dawdle);
			}
		}
		if (Step == Dawdles && AnimationEnded())
		{
			Sequence.SetStep(Level, Rests);
		}
		if (Presses(ELogicalInput::MenuConfirm))
		{
			Sequence.SetStep(Level, Asks);
			return;
		}
		if (Step == Rests && Presses(ELogicalInput::Up))
		{
			Sequence.SetStep(Level, Dawdles);
		}
		AskCommands(true, Rising, 2);
	}

	void FAlice::StandUp()
	{
		if (Sequence.OnEntry(1, true))
		{
			Attic().bHelpGone = true;
			// Seated already, or with nothing in hand, she gets up as ever; cut short as she sits down, she rises straight from it.
			const int32 Playing = BodySprite.Animation;
			const bool bSeated = Playing == MapAnimation(AlicePose::Settle) || Playing == MapAnimation(AlicePose::Sit)
				|| Playing == MapAnimation(AlicePose::Dawdle);
			ChangeAnimation(Carried == ECarried::Nothing || bSeated ? AlicePose::Rise : AlicePose::RiseWith);
		}
		if (AnimationEnded())
		{
			Place = EPlace::OnFeet;
			EndAction(0);
		}
	}

	void FAlice::TakeUp(const FRefinedObject& Thing, int32 Pose, int32 TurnedPose)
	{
		SetVelocity({0.0f, 0.0f});
		Body.Motion.Position = Thing.Body.Motion.Position;
		const bool bTurns = Thing.Facing() * FacingX < 0.0f;
		ChangeAnimation(bTurns ? TurnedPose : Pose);
		if (bTurns)
		{
			FacingX = -FacingX;
		}
	}

	void FAlice::TakeBook()
	{
		constexpr uint16 Begins = 0, Asked = 1, Goes = 2, Grasps = 3, Lifts = 4;
		constexpr int32 Grasp = 0x5B, TurnedGrasp = 0x5C, Lifting = 0x5E;
		switch (Sequence.Steps()[1])
		{
		case Begins:
		{
			const auto& Order = Attic().Order;
			const bool bOrdered = std::ranges::any_of(Order, [](int32 Book) { return 0 <= Book; });
			const bool bAsks = bOrdered && ReachedBook != nullptr
				&& (ReachedBook->Number == AtticBooks::Endings || Attic().InOrder(ReachedBook->Number));
			Sequence.SetStep(1, bAsks ? Asked : Goes);
			return;
		}
		case Asked:
			if (Sequence.OnEntry(1, true))
			{
				Ask(Asks::LeaveOrder, true);
				return;
			}
			if (const std::optional<bool> Answer = Answered())
			{
				if (*Answer)
				{
					Sequence.SetStep(1, Goes);
				}
				else
				{
					EndAction(0);
					Sequence.StopRepeating = true;
				}
			}
			return;
		case Goes:
			if (ReachedBook == nullptr)
			{
				EndAction(0);
			}
			else if (WalkTo(ReachedBook->Place(), TakeReach, OnlyWalking, 0))
			{
				Sequence.SetStep(1, Grasps);
			}
			return;
		case Grasps:
			if (ReachedBook == nullptr)
			{
				EndAction(0);
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				Carried = ECarried::Book;
				Held = ReachedBook;
				TakeUp(*Held, Grasp, TurnedGrasp);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Lifts);
			}
			return;
		case Lifts:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Lifting);
			}
			if (AnimationEnded() && Held != nullptr)
			{
				Objects->Fixtures->Progress().PrefixFlags.set(GameFlag::BookPickedUp + static_cast<std::size_t>(Held->Number));
				EndAction(0);
			}
			return;
		default: return;
		}
	}

	void FAlice::PutBookDown()
	{
		constexpr int32 PutDown = 0x5F;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(PutDown);
			SetVelocity({0.0f, 0.0f});
			if (Held != nullptr)
			{
				Held->Lay(Body.Motion.Position, FacingX);
			}
		}
		if (Sequence.Steps()[1] == 0)
		{
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlideWait))) <= Sequence.Ages()[1])
			{
				SlideOthers();
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (AnimationEnded())
		{
			EndAction(0);
			Carried = ECarried::Nothing;
			Held = nullptr;
		}
	}

	void FAlice::SlideOthers()
	{
		if (Held == nullptr)
		{
			return;
		}
		std::vector<FAtticBook*> Row = Books;
		std::ranges::stable_sort(Row, {}, [](const FAtticBook* Book) { return Book->Place()[0]; });
		std::vector<FLyingBook> Lying;
		for (const FAtticBook* Book : Row)
		{
			Lying.push_back({Book->Place()[0], Book->Facing()});
		}
		const std::size_t PutDown = static_cast<std::size_t>(std::ranges::find(Row, Held) - Row.begin());
		const FStageCameraBounds& Bounds = Objects->Stage().Bounds;
		const std::vector<float> Across = MakeRoom(Lying, PutDown, Bounds.Left, Bounds.Right);
		for (std::size_t Index = 0; Index < Row.size(); ++Index)
		{
			if (Index != PutDown)
			{
				Row[Index]->SlideTo({Across[Index], Row[Index]->Place()[1]});
			}
		}
	}

	void FAlice::TakeCat()
	{
		constexpr uint16 Goes = 0, Grasps = 1, Lifts = 2;
		constexpr int32 Grasp = 0x3C, TurnedGrasp = 0x3D, Lifting = 0x3F;
		if (Cat == nullptr)
		{
			EndAction(0);
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case Goes:
			if (WalkTo(Cat->Place(), TakeReach, OnlyWalking, 0))
			{
				Sequence.SetStep(1, Grasps);
			}
			return;
		case Grasps:
			if (Sequence.OnEntry(1, true))
			{
				Carried = ECarried::Cat;
				TakeUp(*Cat, Grasp, TurnedGrasp);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Lifts);
			}
			return;
		case Lifts:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Lifting);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default: return;
		}
	}

	void FAlice::PutCatDown()
	{
		constexpr int32 PutDown = 0x40;
		constexpr float Ahead = 43.0f;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(PutDown);
			SetVelocity({0.0f, 0.0f});
		}
		if (AnimationEnded())
		{
			EndAction(0);
			Carried = ECarried::Nothing;
			if (Cat != nullptr)
			{
				Cat->Lay({Body.Motion.Position[0] + FacingX * Ahead, Cat->Place()[1]}, FacingX);
			}
		}
	}

	void FAlice::PutCatOff()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(AlicePose::Rise);
		}
		if (AnimationEnded())
		{
			Carried = ECarried::Nothing;
			if (Cat != nullptr)
			{
				Cat->Lay(Body.Motion.Position, FacingX);
			}
			Request(AliceAction::Seated);
		}
	}

	void FAlice::OpenBook()
	{
		constexpr uint16 Begins = 0, Waits = 1, Opens = 2;
		if (Held == nullptr)
		{
			return;
		}
		FAttic& Told = Attic();
		switch (Sequence.Steps()[1])
		{
		case Begins:
			if (Held->Number != AtticBooks::Endings || !Told.bAsksEnding)
			{
				Sequence.SetStep(1, Waits);
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				Ask(Asks::WhichEnding);
				return;
			}
			if (const std::optional<bool> Answer = Answered())
			{
				constexpr int32 First = 1, Second = 2;
				Told.Ending = *Answer ? Second : First;
				Sequence.SetStep(1, Waits);
			}
			return;
		case Waits:
			if (AfterYes <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Opens);
			}
			return;
		case Opens:
			if (Sequence.OnEntry(1, true))
			{
				if (Held->Number == AtticBooks::Endings || Told.InOrder(Held->Number))
				{
					Told.Order.fill(-1);
				}
				Told.Opened = Held->Number;
			}
			return;
		default: return;
		}
	}

	void FAlice::GoToShelf()
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (WalkTo(ShelfPlace, PlaceReach, Taking, Leaving))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Place = EPlace::Shelf;
			SetVelocity({0.0f, 0.0f});
			Body.Motion.Position = ShelfPlace;
			ChangeAnimation(FacingX <= 0.0f ? AlicePose::ToShelf : AlicePose::ToShelfTurned);
			FacingX = 1.0f;
		}
		if (AnimationEnded())
		{
			Request(AliceAction::AtShelf);
		}
	}

	void FAlice::StandAtShelf()
	{
		constexpr uint16 Asks = 0, Reads = 1, Rests = 2, LooksUp = 3;
		switch (Sequence.Steps()[1])
		{
		case Asks:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(AlicePose::AtShelf);
				if (0 < Attic().Shelved)
				{
					Ask(Asks::LookThroughShelf);
				}
				else
				{
					Sequence.SetStep(1, Rests);
				}
				return;
			}
			if (const std::optional<bool> Answer = Answered())
			{
				Sequence.SetStep(1, *Answer ? Reads : Rests);
			}
			return;
		case Reads:
			if (Visit(EAtticScreen::Bookshelf, 2))
			{
				Sequence.SetStep(1, Rests);
			}
			return;
		case Rests:
			if (0 < Attic().Shelved && Presses(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(1, Asks);
				return;
			}
			if (Holds(ELogicalInput::Up))
			{
				Sequence.SetStep(1, LooksUp);
			}
			AskCommands(true, FromShelf, 0);
			return;
		case LooksUp:
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(AlicePose::LookUpShelf);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
				return;
			case 1:
				ChangeAnimation(AlicePose::LooksUpShelf);
				if (!Holds(ELogicalInput::Up))
				{
					Sequence.SetStep(2, 2);
				}
				return;
			case 2:
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(AlicePose::LookDownShelf);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(1, Rests);
				}
				return;
			default: return;
			}
		default: return;
		}
	}

	void FAlice::LeaveShelf()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(AlicePose::FromShelf);
		}
		if (AnimationEnded())
		{
			Place = EPlace::OnFeet;
			Request(PlayerAction::Idle);
		}
	}

	void FAlice::ComeOut()
	{
		constexpr uint32 AtMost = 240;
		const auto Whole = [this](std::size_t Number) { return static_cast<uint32>(static_cast<int32>(Parameters.Float(Number))); };
		if (Sequence.Steps()[1] != 0)
		{
			StandUp();
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// She has sat reading a while: near the end of the pose.
			PlayAnimation(AlicePose::Sit, Parameters.Float(Parameter::ComeOutFrom), true);
		}
		const uint32 Age = Sequence.Ages()[1];
		if (Age == Whole(Parameter::ComeOutVoice))
		{
			Speak(Voice::ComingOut[Combat::RandomBelow(Random, 4)], Voice::Always);
		}
		if (Whole(Parameter::ComeOutFrames) < Age && AllBooksLie() && (!Speaking() || AtMost < Age))
		{
			Sequence.SetStep(1, 1);
		}
	}
}
