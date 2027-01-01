#include "Simulation/Player/Alice.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/AliceParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Props/AtticThings.h"
#include "Sound/RefinedSound.h"
#include "Sound/StageSounds.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter = AliceParameter;

		/** Where the cat is made, and the row the books are laid in: its middle, its height, its length and its widest step. */
		constexpr std::array<float, 2> CatPlace{450.0f, 190.0f};
		constexpr float RowMiddle = 340.0f, RowHeight = 190.0f, RowLength = 511.0f, RowStep = 100.0f;
		/** How far the cat is reached from behind it and from before it. */
		constexpr float CatBehind = 50.0f, CatBefore = 35.0f;
		/** The chair's own picture while nobody sits in it. */
		constexpr int32 EmptyChair = 0x71, NoPicture = -1;

		/** Her poses with the cat in her arms and with a book in her hands, from the first of each on; and which of them show it. */
		constexpr int32 CatPoses = 0x3A, BookPoses = 0x59;
		constexpr uint32 CatShown = 0x1FC3E63, BookShown = 0x7F0FE3;

		bool Shows(int32 Pose, int32 First, uint32 Shown)
		{
			const uint32 Index = static_cast<uint32>(Pose - First);
			return Index < 32u && ((Shown >> Index) & 1u) != 0;
		}

		/** Her pose for a request by what she carries: nothing, the cat, a book. */
		struct FPose
		{
			int32 Request;
			std::array<int32, 3> Poses;
		};
		constexpr FPose PoseTable[] = {{10000, {2, 0x3A, 0x59}}, {10002, {0x11, 0x44, 0x61}}, {10003, {0x10, 0x43, 0x60}},
			{10004, {0x12, 0x45, 0x62}}, {10005, {0x13, 0x46, 0x63}}, {10006, {0x14, 0x47, 0x64}}, {20003, {6, 6, 6}}, {20004, {7, 7, 7}},
			{20005, {8, 8, 8}}, {20015, {9, 9, 9}}, {20016, {0xB, 0xB, 0xB}}, {20018, {0xC, 0xC, 0xC}}, {20019, {0xA, 0xA, 0xA}},
			{AlicePose::Stir, {3, 0x3B, 0x5A}}, {AlicePose::SitFromLeft, {0x1A, 0x4D, 0x6A}}, {AlicePose::SitFromRight, {0x19, 0x4C, 0x69}},
			{AlicePose::RiseWith, {-1, 0x4E, 0x6B}}, {AlicePose::Settle, {-1, 0x4F, 0x6C}}, {AlicePose::Sit, {0x1C, 0x51, 0x6E}},
			{AlicePose::Dawdle, {0x1D, 0x52, 0x6F}}, {AlicePose::DawdleOther, {0x1E, 0x1E, 0x1E}}, {AlicePose::Rise, {0x1B, 0x50, 0x6D}},
			{AlicePose::ToShelf, {0x21, 0x21, 0x21}}, {AlicePose::ToShelfTurned, {0x20, 0x20, 0x20}}, {AlicePose::AtShelf, {0x23, 0x23, 0x23}},
			{AlicePose::FromShelf, {0x22, 0x22, 0x22}}, {AlicePose::LookUpShelf, {0x24, 0x24, 0x24}}, {AlicePose::LooksUpShelf, {0x25, 0x25, 0x25}},
			{AlicePose::LookDownShelf, {0x26, 0x26, 0x26}}};

		/** The names over the things: the first book's, the cat's, and where each stands. */
		constexpr int32 BookName = 0x349, CatName = 0x357;
		constexpr float BookNameAcross = 15.0f, BookNameUp = -35.0f, CatNameUp = -100.0f;

		/** The help at the picture's foot. */
		namespace Help
		{
			constexpr int32 TakeBook = 0x360, HoldingBook = 0x361, TakeCat = 0x362, HoldingCat = 0x363, SeatedWithBook = 0x364,
				SeatedWithCat = 0x365, Shelf = 0x366, Chair = 0x367;
		}
	}

	FAlice::FAlice(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom)
		: FRefinedPlayer(PlayerCharacter::Alice, InBody, InParameters, InRandom)
	{
	}

	FAttic& FAlice::Attic() const { return *Objects->Attic; }

	void FAlice::EnteredStage()
	{
		FRefinedPlayer::EnteredStage();
		ChairPlace = Objects->Fixtures->PlaceOf("CHAIR").value_or(std::array{0.0f, 0.0f});
		ShelfPlace = {Parameters.Float(Parameter::ShelfX), Parameters.Float(Parameter::ShelfY)};
		Attic().Chair = ChairPlace;

		const FSpriteAnimationSet& Things = Animations;
		auto NewCat = std::make_unique<FAtticCat>(Things, Parameters, Random, *this);
		Cat = NewCat.get();
		Cat->Lay(CatPlace, 1.0f);
		Objects->Adopt(std::move(NewCat));
		// The books lie evenly about the row's middle.
		const int32 Lying = std::clamp(Attic().Lying, 1, AtticBooks::Count);
		const float Step = std::min(static_cast<float>(static_cast<int32>(RowLength) / Lying), RowStep);
		const float First = static_cast<float>(Lying - 1) * Step * -0.5f + RowMiddle;
		for (int32 Number = 0; Number < Lying; ++Number)
		{
			auto Book = std::make_unique<FAtticBook>(Things, Parameters, Random, Number);
			Book->Lay({static_cast<float>(Number) * Step + First, RowHeight}, 1.0f);
			Books.push_back(Book.get());
			Objects->Adopt(std::move(Book));
		}
		StirsAfter = DrawStirring();
	}

	uint32 FAlice::DrawStirring()
	{
		constexpr int32 Second = 60;
		return static_cast<uint32>((Combat::RandomBelow(Random, 21) + 20) * Second);
	}

	void FAlice::LeaveStage()
	{
		FRefinedPlayer::LeaveStage();
		Books.clear();
		Cat = ReachedCat = nullptr;
		Held = ReachedBook = nullptr;
		Chosen = nullptr;
		Named = nullptr;
		Carried = ECarried::Nothing;
		Place = EPlace::OnFeet;
		BooksUnseen = 0;
	}

	void FAlice::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		const auto LetGo = [&Gone](auto*& Kept)
		{
			if (Kept == &Gone)
			{
				Kept = nullptr;
			}
		};
		LetGo(Chosen);
		LetGo(Named);
		LetGo(Cat);
		LetGo(ReachedCat);
		LetGo(Held);
		LetGo(ReachedBook);
		std::erase_if(Books, [&Gone](const FAtticBook* Book) { return Book == &Gone; });
	}

	uint16 FAlice::FirstAction(bool) const { return ObjectAction::Entrance; }

	float FAlice::MoveAcceleration() const { return Parameters.Float(Parameter::Acceleration); }
	float FAlice::MoveTopSpeed() const { return Parameters.Float(Parameter::TopSpeed); }

	FMoveSpeeds FAlice::WalkSpeeds() const { return {MoveTopSpeed(), MoveAcceleration(), Parameters.Float(Parameter::Deceleration)}; }

	int32 FAlice::MapAnimation(int32 Request)
	{
		const FPose* Found = std::ranges::find(PoseTable, Request, &FPose::Request);
		return Found != std::end(PoseTable) ? Found->Poses[static_cast<std::size_t>(Carried)] : -1;
	}

	bool FAlice::RecognizeOwnCommand(int32 Slot)
	{
		using enum ELogicalInput;
		const bool bStands = Place == EPlace::OnFeet;
		const bool bEmptyHanded = Carried == ECarried::Nothing;
		const auto Walks = [this] { return Holds(Left) || Holds(Right); };
		const auto Uses = [this] { return Holds(Up) || Holds(MenuConfirm); };
		const auto Takes = [this] { return Holds(Down) || Holds(MenuConfirm); };
		const auto Leaves = [this] { return Holds(Down) || Holds(MenuCancel); };
		bool bAsked = false;
		switch (Slot + 100)
		{
		case AliceAction::SitDown: bAsked = bStands && !Walks() && Near == ENear::Chair && Uses(); break;
		case AliceAction::StandUp:
			bAsked = Place == EPlace::Chair && !(Action() == AliceAction::Seated && CarriesCat()) && Leaves();
			break;
		case AliceAction::TakeBook:
			bAsked = bStands && bEmptyHanded && ReachedBook != nullptr && Chosen == ReachedBook && BookAtHand() != nullptr && Takes();
			break;
		case AliceAction::PutBookDown: bAsked = bStands && Carried == ECarried::Book && Leaves(); break;
		case AliceAction::TakeCat:
			bAsked = bStands && bEmptyHanded && ReachedCat != nullptr && Chosen == ReachedCat && CatAtHand() && Takes();
			break;
		case AliceAction::PutCatDown: bAsked = bStands && CarriesCat() && Leaves(); break;
		case AliceAction::CatOffLap: bAsked = Place == EPlace::Chair && CarriesCat() && Leaves(); break;
		case AliceAction::ToShelf: bAsked = bStands && !Walks() && Near == ENear::Shelf && Uses(); break;
		case AliceAction::LeaveShelf: bAsked = Place == EPlace::Shelf && Leaves(); break;
		case 100 + CommandSlot::Crouch: bAsked = bStands && bEmptyHanded && Holds(Down); break;
		case 100 + CommandSlot::Walk: bAsked = bStands && !Holds(Down) && Walks(); break;
		case 100 + CommandSlot::Turn: return !bStands;
		default: break;
		}
		if (bAsked)
		{
			Commands[static_cast<std::size_t>(Slot)].State |= Command::Triggered;
		}
		return true;
	}

	void FAlice::RunActions()
	{
		FRefinedPlayer::RunActions();
		ShowHeld();
		ChooseAtHand();
		Drag = Parameters.Float(Parameter::Friction);
		TellAttic();
	}

	void FAlice::BeforeAction()
	{
		LookAbout();
		FindNear();
	}

	void FAlice::LookAbout()
	{
		const bool bUp = Holds(ELogicalInput::RightStickUp);
		if (!bUp && !Holds(ELogicalInput::RightStickDown))
		{
			return;
		}
		constexpr float Nearer = 0.005f, Farthest = 1.0f, Nearest = 1.2f;
		FStageCameraPose& View = Objects->Camera().Sequence.Pose;
		const float Way = bUp ? 1.0f : -1.0f;
		View.Y = std::clamp(View.Y + Way * Parameters.Float(Parameter::ViewStep), Parameters.Float(Parameter::ViewHighest),
			Parameters.Float(Parameter::ViewLowest));
		View.Zoom = std::clamp(View.Zoom + Way * Nearer, Farthest, Nearest);
	}

	FAtticBook* FAlice::BookAtHand() const
	{
		const float Own = Body.Motion.Position[0];
		FAtticBook* Nearest = nullptr;
		float Least = 100000.0f;
		for (FAtticBook* Book : Books)
		{
			const float Across = Book->Place()[0];
			const FLyingBook Lies{Across, Book->Facing()};
			if (Across - Lies.Leftward() <= Own && Own <= Across + Lies.Rightward())
			{
				if (const float Away = DistanceTo(*Book); Away < Least)
				{
					Least = Away;
					Nearest = Book;
				}
			}
		}
		return Nearest;
	}

	bool FAlice::CatAtHand() const
	{
		if (Cat == nullptr)
		{
			return false;
		}
		const float Own = Body.Motion.Position[0], Across = Cat->Place()[0];
		const bool bLeft = Cat->Facing() <= 0.0f;
		return Across - (bLeft ? CatBehind : CatBefore) <= Own && Own <= Across + (bLeft ? CatBefore : CatBehind);
	}

	void FAlice::FindNear()
	{
		if (Held == nullptr)
		{
			ReachedBook = Carried == ECarried::Nothing ? BookAtHand() : nullptr;
		}
		ReachedCat = !CarriesCat() && CatAtHand() ? Cat : nullptr;
		Near = ENear::Nothing;
		float Reach = Parameters.Float(Parameter::SearchReach);
		const float Own = Body.Motion.Position[0];
		if (const float Away = std::fabs(ChairPlace[0] - Own); Away < Reach)
		{
			Near = ENear::Chair;
			Reach = Away;
		}
		if (std::fabs(ShelfPlace[0] - Own) < Reach)
		{
			Near = ENear::Shelf;
		}
		if (Carried != ECarried::Nothing)
		{
			Near = ENear::Chair;
		}
	}

	void FAlice::ChooseAtHand()
	{
		constexpr float None = 100000.0f;
		const float ToBook = ReachedBook != nullptr ? DistanceTo(*ReachedBook) : None;
		const float ToCat = ReachedCat != nullptr ? DistanceTo(*ReachedCat) : None;
		Chosen = nullptr;
		if (ReachedBook != nullptr && ToBook < ToCat && BookAtHand() != nullptr)
		{
			Chosen = ReachedBook;
		}
		else if (ReachedCat != nullptr && ToCat < ToBook && CatAtHand())
		{
			Chosen = ReachedCat;
		}
	}

	void FAlice::ShowHeld()
	{
		const int32 Pose = BodySprite.Animation;
		if (Cat != nullptr)
		{
			Cat->bInHand = Shows(Pose, CatPoses, CatShown);
		}
		const bool bBookShown = Shows(Pose, BookPoses, BookShown);
		if (!bBookShown)
		{
			BooksUnseen = 0;
		}
		else if (Held != nullptr)
		{
			constexpr uint32 EveryBook = 0x7F;
			BooksUnseen = static_cast<uint16>(~(1u << Held->Number) & EveryBook);
		}
		if (!bBookShown || Held != nullptr)
		{
			for (FAtticBook* Book : Books)
			{
				Book->bInHand = bBookShown && Book == Held;
			}
		}
		// Her seated poses hold the chair themselves.
		const bool bInChair = (0x19 <= Pose && Pose < 0x1F) || (0x4C <= Pose && Pose < 0x53) || (0x69 <= Pose && Pose < 0x70);
		Objects->Fixtures->Animate("CHAIR", bInChair ? NoPicture : EmptyChair);
	}

	FAttic::FName FAlice::NameOver(const FRefinedObject* Thing) const
	{
		constexpr float Reach = 60.0f;
		if (Thing == nullptr || Reach < std::fabs(Thing->Body.Motion.Position[0] - Body.Motion.Position[0]))
		{
			return {};
		}
		const std::array<float, 2> At = Thing->Body.Motion.Position;
		if (Thing == Cat)
		{
			return {CatName, {At[0], At[1] + CatNameUp}, Thing};
		}
		const int32 Number = static_cast<const FAtticBook*>(Thing)->Number;
		return {BookName + Number, {At[0] + Thing->Facing() * BookNameAcross, At[1] + BookNameUp}, Thing};
	}

	void FAlice::TellAttic()
	{
		FAttic& Told = Attic();
		const bool bAsks = !Objects->Screens.Question.Closed();
		const bool bEnters = Action() == ObjectAction::Entrance;
		const bool bAway = Told.Asked != EAtticScreen::None;

		if (Carried != ECarried::Nothing || Place != EPlace::OnFeet || bAsks)
		{
			Named = nullptr;
		}
		else if (Chosen != nullptr)
		{
			Named = Chosen;
		}
		Told.Name = NameOver(Named);
		Told.bNamesPlaces = !bEnters && !bAway && Place == EPlace::OnFeet && !bAsks;
		Told.Help = bEnters || bAway || bAsks ? -1 : HelpLine();

		// A book's plate stays as it is while she carries one.
		if (Held == nullptr)
		{
			if (Place != EPlace::OnFeet || ReachedBook == nullptr)
			{
				Told.Plate.reset();
			}
			else if (Carried == ECarried::Nothing)
			{
				Told.Plate = ReachedBook->Number;
			}
		}
	}

	int32 FAlice::HelpLine() const
	{
		const uint16 Now = Action();
		switch (Carried)
		{
		case ECarried::Book:
			if (Now == AliceAction::SitDown || Now == AliceAction::StandUp || Now == AliceAction::ComeOut || Place == EPlace::Shelf
				|| (Place == EPlace::Chair && Now == AliceAction::OpenBook))
			{
				return -1;
			}
			return Place == EPlace::OnFeet ? Help::HoldingBook : Help::SeatedWithBook;
		case ECarried::Cat:
			if (Now == AliceAction::SitDown || Now == AliceAction::StandUp || Place == EPlace::Shelf)
			{
				return -1;
			}
			return Place == EPlace::OnFeet ? Help::HoldingCat : Help::SeatedWithCat;
		default:
			if (Place != EPlace::OnFeet)
			{
				return -1;
			}
			if (Chosen != nullptr)
			{
				return Chosen == Cat ? Help::TakeCat : Help::TakeBook;
			}
			return Near == ENear::Chair ? Help::Chair : Near == ENear::Shelf ? Help::Shelf : -1;
		}
	}

	bool FAlice::Speaking() const
	{
		const FStageSounds* Sounds = Objects->Sounds();
		return Sounds != nullptr && Sounds->Owner.IsVoicePlaying();
	}

	bool FAlice::Speak(int32 Voice, uint32 Chance)
	{
		// Her lines are spoken in Japanese alone.
		const FStageSounds* Sounds = Objects->Sounds();
		if ((Sounds != nullptr && Sounds->bEnglishVoices) || Speaking() || (Chance != 0 && Chance <= Random.Next() % 100)
			|| !Attic().bSpeaks)
		{
			return false;
		}
		if (Sounds != nullptr)
		{
			Sounds->Owner.PlayVoice(Voice, false, 0, false);
			Sounds->Owner.PlaceVoicesAt(Body.Motion.Position[0]);
		}
		return true;
	}

	bool FAlice::AllBooksLie() const
	{
		return std::ranges::all_of(Books, [](const FAtticBook* Book) { return Book->Lies(); });
	}
}
