#include "Games/ClassicChapter.h"

#include "Presentation/Classic/ClassicCockpit.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWaves.h"

#include <array>

namespace Psypher
{
	using namespace Presentation;
	using namespace Simulation;

	namespace
	{
		/** A lesson's steps that do something of their own, by their numbers, rather than wait until she has done what it teaches. */
		namespace LessonStep
		{
			constexpr int32 Darkens = 0x1E, Lightens = 0x1F, Spends = 0x28, NoFoes = 0x30, TakesPad = 0x31, FreesPad = 0x32,
				BarsBag = 0x35, FreesBag = 0x36, NearPhial = 0x37, FarPhial = 0x38, RaisesMap = 0x39, LowersMap = 0x3A;
			/** A panel is opened by an even number from the first, and closed by the odd one after it. */
			constexpr int32 FirstPanel = 0x20, LastPanel = 0x2F;
		}
		/** The kind of panel each even number opens (-1: that number opens none). */
		constexpr std::array<int32, 8> PanelKinds{1, 3, 4, 2, -1, -1, 5, 6};

		/** What is asked of whoever has played the game to its end, as the lessons begin. */
		constexpr int32 AsksSkip = 0x84B;
		/** A thing a lesson lets fall comes so far ahead of her, from so high; a phial so far ahead of what is seen. */
		constexpr float FallsAhead = 250.0f, FallsFrom = -500.0f, NearPhialAhead = 50.0f, FarPhialAhead = 100.0f;
		constexpr uint8 NearPhialNumber = 0x23, FarPhialNumber = 0x24;
		/** How many views the zone map is raised by, over the lessons' words. */
		constexpr uint32 MapOverWords = 9;
		/** Her POW spent in each step of the lesson on running out: four times so much with the option it lasts by, which spends a
		 * quarter. */
		constexpr int32 LastingPow = 0x1AA;
		constexpr float SpentInLesson = 3.0f, SpentLasting = 12.0f;
		/** The area of the first lessons: passed over, its first wave is not fought. */
		constexpr int32 FirstLessonsArea = 4, FirstWave = 1;
	}

	std::optional<bool> FClassicChapter::PassOver(const FStageCommand& Command, IClassicScript& Script)
	{
		switch (Command.Code)
		{
		case StageCommands::Wait:
		case StageCommands::RemoveActor:
		case StageCommands::BeginGenerator:
		case StageCommands::SendWave:
		case StageCommands::WaitFoes:
		case StageCommands::WaitShown:
		case StageCommands::Lesson:
		case StageCommands::Teach:
		case StageCommands::EndTeaching:
		case StageCommands::FreeOnlyThing:
		case StageCommands::FreeOnlyPhial: return true;
		case StageCommands::PushOfKind: Script.Push(0.0f); return true;
		case StageCommands::FightWave:
			if (Command.Whole(0) == FirstWave && Script.AreaNumber() == FirstLessonsArea) { return true; }
			return std::nullopt;
		default: return std::nullopt;
		}
	}

	std::optional<bool> FClassicChapter::RunLesson(const FStageCommand& Command, int32 Passes)
	{
		switch (Command.Code)
		{
		case StageCommands::Lesson: return Lesson(Command.Whole(0), Passes);
		case StageCommands::Teach:
		{
			const int32 Message = StageCommands::FirstLine + Command.Whole(0), For = Command.Whole(1);
			if (For == 0)
			{
				if (Passes == 0) { Parts.Windows.Teach(Message, true); }
				return true;
			}
			Parts.Windows.Teach(Message, false);
			return For < Passes;
		}
		case StageCommands::EndTeaching: Parts.Windows.EndTeaching(); return true;
		case StageCommands::OfferSkip: return OfferSkip(Passes);
		case StageCommands::EndLessons:
			Lessons.bOn = false;
			if (Parts.AnyEnded && Parts.AnyEnded()) { bSkips = false; }
			return true;
		case StageCommands::LetFall: return LetFall(Command);
		case StageCommands::FreeOnlyThing:
			if (const int32 Item = Command.Whole(0); Item == 0) { Lessons.FreeAll(); }
			else { Lessons.FreeOnly(static_cast<uint16>(Item)); }
			return true;
		case StageCommands::HoldBack:
		case StageCommands::LetGo: Bar(Command.Whole(0), Command.Code == StageCommands::HoldBack); return true;
		case StageCommands::FreeOnlyPhial: Lessons.FreeOnlyPhials(Command.Whole(0)); return true;
		case StageCommands::MendAtStart: bMendsFirst = true; return true;
		default: return std::nullopt;
		}
	}

	bool FClassicChapter::Lesson(int32 Number, int32 Passes)
	{
		const bool bFirst = Passes == 0;
		if (LessonStep::FirstPanel <= Number && Number <= LessonStep::LastPanel)
		{
			if (const int32 Kind = PanelKinds[static_cast<std::size_t>((Number - LessonStep::FirstPanel) / 2)]; 0 <= Kind)
			{
				if ((Number & 1) != 0)
				{
					Panel.reset();
					return true;
				}
				if (bFirst) { Panel.emplace(Parts.Pen, Kind); }
				return Panel.has_value();
			}
		}
		switch (Number)
		{
		case LessonStep::Darkens:
			if (bFirst && !Shade) { Shade.emplace(Parts.Pen, FClassicLessonPanel::Dark); }
			return Shade.has_value();
		case LessonStep::Lightens:
			if (bFirst && Shade) { Shade->Close(); }
			return !Shade;
		case LessonStep::TakesPad: bLessonsHold = true; return true;
		case LessonStep::FreesPad: bLessonsHold = false; return true;
		case LessonStep::BarsBag:
		case LessonStep::FreesBag:
			if (Number == LessonStep::BarsBag) { Lessons.BarPiece(ClassicPiece::Bag); }
			else { Lessons.FreePiece(ClassicPiece::Bag); }
			RefuseBarred();
			return true;
		case LessonStep::NearPhial:
		case LessonStep::FarPhial: GivePhial(Number == LessonStep::FarPhial); return true;
		case LessonStep::RaisesMap: MapRaised = MapOverWords; return true;
		case LessonStep::LowersMap: MapRaised = 0; return true;
		case LessonStep::Spends:
			if (Who == nullptr) { return true; }
			Who->Spend(Parts.Game.Flags.Word(LastingPow) == 0 ? SpentInLesson : SpentLasting);
			return Who->Pow() <= 0.0f;
		case LessonStep::NoFoes: return World == nullptr || ClassicFoesLeft(*World) == 0;
		default:
			if (bFirst) { Lessons.Wait(Number); }
			return Lessons.IsDone();
		}
	}

	bool FClassicChapter::OfferSkip(int32 Passes)
	{
		Lessons.bOn = true;
		if (!Parts.AnyEnded || !Parts.AnyEnded()) { return true; }
		if (Passes == 0)
		{
			Parts.Windows.Ask(AsksSkip, FClassicYesNo::EChoice::Neither, false);
			bLessonsHold = true;
		}
		const FClassicYesNo::EAnswer Answer = Parts.Windows.TakeAnswer();
		if (Answer == FClassicYesNo::EAnswer::None) { return false; }
		bSkips = Answer == FClassicYesNo::EAnswer::Yes;
		bLessonsHold = false;
		return true;
	}

	bool FClassicChapter::LetFall(const FStageCommand& Command)
	{
		const int32 Degree = Command.Whole(1);
		const std::optional<FClassicCarried> What = FClassicCarried::Of(static_cast<uint16>(Command.Whole(0)), Degree != 0 ? Degree : 1);
		if (World == nullptr || !What) { return true; }
		if (!bSkips)
		{
			const float Ahead = Who != nullptr ? Who->Side * FallsAhead + Who->Place[0] : 0.0f;
			Lessons.Dropped = &FClassicItem::Given(*World, Parts.Game.Flags, *What, {Ahead, FallsFrom});
			return true;
		}
		// Passed over, only what is read is given her, straight into her hands, once she has read what was given before.
		if (Who == nullptr) { return true; }
		if (Who->State() == ClassicDoes::Reads) { return false; }
		if (What->How() == EClassicUse::Read) { Who->TakeGiven(FClassicItem::Given(*World, Parts.Game.Flags, *What, Who->Place)); }
		return true;
	}

	void FClassicChapter::GivePhial(bool bFar)
	{
		std::optional<FClassicCarried> Phial = FClassicCarried::Of(ClassicItem::Phial);
		if (World == nullptr || Camera == nullptr || !Phial) { return; }
		Phial->Number = bFar ? FarPhialNumber : NearPhialNumber;
		const float Side = Who != nullptr ? Who->Side : 0.0f;
		const float Ahead = Side * (bFar ? FarPhialAhead : NearPhialAhead) + Camera->Place[0];
		Lessons.Dropped = &FClassicItem::Given(*World, Parts.Game.Flags, *Phial, {Ahead, FallsFrom});
	}

	void FClassicChapter::Bar(int32 Number, bool bBarred)
	{
		const auto Hold = [this, bBarred](int32 What)
		{
			if (bBarred) { Lessons.HoldBack(What); }
			else { Lessons.LetGo(What); }
		};
		switch (Number)
		{
		case 0:
			Hold(ClassicHeld::Leap);
			Hold(ClassicHeld::Strike);
			break;
		case 1: Lessons.BarUse(EClassicUse::Eaten, bBarred); break;
		case 2: Lessons.BarUse(EClassicUse::Drunk, bBarred); break;
		case 3: Lessons.BarUse(EClassicUse::Planted, bBarred); break;
		case 4: Hold(ClassicHeld::DrawsIn); break;
		default: break;
		}
		RefuseBarred();
	}

	void FClassicChapter::RefuseBarred()
	{
		const bool bNoStrike = Lessons.IsHeldBack(ClassicHeld::Strike), bShut = World != nullptr && World->AreWindowsShut();
		for (const EClassicButton Strikes : {EClassicButton::Strike, EClassicButton::StrikeHeld, EClassicButton::MercedesHolds,
			EClassicButton::OswaldHolds, EClassicButton::VelvetHolds})
		{
			Parts.Pad.Refuse(Strikes, bNoStrike);
		}
		Parts.Pad.Refuse(EClassicButton::Jump, Lessons.IsHeldBack(ClassicHeld::Leap));
		Parts.Pad.Refuse(EClassicButton::Bag, bShut || Lessons.IsPieceBarred(ClassicPiece::Bag));
		for (const EClassicButton Button : {EClassicButton::Mixing, EClassicButton::MixingToo}) { Parts.Pad.Refuse(Button, bShut || Lessons.IsPieceBarred(ClassicPiece::Board)); }
		for (const EClassicButton Button : {EClassicButton::Ring, EClassicButton::ZoneMap}) { Parts.Pad.Refuse(Button, bShut); }
	}

	void FClassicChapter::EndLessons()
	{
		Lessons = {};
		Shade.reset();
		Panel.reset();
		bSkips = bMendsFirst = bLessonsHold = false;
		MapRaised = 0;
		RefuseBarred();
	}

	void FClassicChapter::StepLessons()
	{
		for (std::optional<FClassicLessonPanel>* Each : {&Shade, &Panel})
		{
			if (!*Each) { continue; }
			(*Each)->Step();
			if ((*Each)->IsGone()) { Each->reset(); }
		}
		if (Map) { Map->Raise(MapRaised); }
	}

	void FClassicChapter::DrawLessons(FDisplayList& List)
	{
		const bool bInterface = IsHere() && bShowsWindows && !bTalksAway && !Lessons.IsPieceBarred(ClassicPiece::Lessons)
			&& InPlay->ShowsGauge(*Who);
		if (Shade) { Shade->Draw(List, bInterface); }
		if (Panel) { Panel->Draw(List, bInterface, bInterface ? InPlay->MarksOff(Panel->Kind()) : std::array<float, 2>{}); }
	}
}
