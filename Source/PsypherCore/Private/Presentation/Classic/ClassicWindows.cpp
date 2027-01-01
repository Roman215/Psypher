#include "Presentation/Classic/ClassicWindows.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	FClassicWindows::FClassicWindows(const FClassicPen& InPen, std::function<void(int32)> InPlays)
		: Pen(InPen), Plays(std::move(InPlays)), Tag(InPen)
	{
	}

	void FClassicWindows::Say(int32 Message)
	{
		if (Middle) { Middle->Ask(Message); }
		else { Middle.emplace(Pen, Message, true); }
	}

	void FClassicWindows::Tell(int32 Message)
	{
		constexpr int32 Stays = 180;
		if (Middle) { Middle->Ask(Message); }
		else { Middle.emplace(Pen, Message, false); }
		Middle->StayFor(Stays);
	}

	void FClassicWindows::SayForStage(int32 Message)
	{
		Say(Message);
		Middle->Keep();
	}

	void FClassicWindows::Hint(int32 Message)
	{
		if (bNoHints) { return; }
		if (!Foot) { Foot.emplace(Pen, ClassicViews::Lines); }
		Foot->Ask(Message);
	}

	void FClassicWindows::Teach(int32 Message, bool bStands)
	{
		// One that stands takes the place of whatever was taught before; one asked for again and again keeps it.
		if (bStands || !Lesson) { Lesson.emplace(Pen, ClassicViews::Lines, FClassicPanel::TallFoot); }
		if (bStands) { Lesson->Stand(); }
		Lesson->Ask(Message);
	}

	void FClassicWindows::ShowPlate(int32 Book, const FClassicBookStanding& Standing)
	{
		if (!Plate) { Plate.emplace(Pen); }
		Plate->Tell(Book, Standing);
	}

	void FClassicWindows::Ask(int32 Message, FClassicYesNo::EChoice StandsOn, bool bMayLeave)
	{
		Asked.emplace(Pen, Message, StandsOn, bMayLeave);
		bAnswered = false;
	}

	FClassicYesNo::EAnswer FClassicWindows::TakeAnswer()
	{
		const FClassicYesNo::EAnswer Answer = Asked && !bAnswered ? Asked->Answer() : FClassicYesNo::EAnswer::None;
		bAnswered = bAnswered || Answer != FClassicYesNo::EAnswer::None;
		return Answer;
	}

	void FClassicWindows::Choose(const FClassicChoice::FAsked& InAsked)
	{
		Rows.emplace(Pen, InAsked);
		bChosen = false;
	}

	std::optional<int32> FClassicWindows::TakeChosen()
	{
		if (!Rows || bChosen || !Rows->IsOver()) { return std::nullopt; }
		bChosen = true;
		return Rows->Choice.Answer();
	}

	void FClassicWindows::Step(const FClassicPad& Pad, const FClassicWorld* World, float Zoom)
	{
		const FClassicAsks Asks = FClassicAsks::Of(Pad);
		if (Middle) { Middle->Step(); }
		if (Foot) { Foot->Step(); }
		if (Lesson) { Lesson->Step(); }
		if (Asked) { Play(Asked->Step(Asks)); }
		if (Rows) { Play(Rows->Step(Asks)); }
		if (Table) { Play(Table->Step(Pad)); }
		if (Sign) { Sign->Step(); }
		if (Named && Named->Of == nullptr)
		{
			Play(Tag.Ask(Named->Message, Named->At, true));
			Named.reset();
		}
		if (Named && World != nullptr)
		{
			const std::array<float, 2>& At = Named->Of->Place;
			Play(Tag.Ask(Named->Message, {(World->Around(At[0]) - World->View[0] - World->PictureAside) * Zoom + Named->Aside, (At[1] - World->View[1]) * Zoom}));
			Named.reset();
		}
		if (Middle && Middle->IsGone()) { Middle.reset(); }
		if (Foot && Foot->IsGone()) { Foot.reset(); }
		if (Lesson && Lesson->IsGone()) { Lesson.reset(); }
		if (Asked && bAnswered && Asked->IsGone()) { Asked.reset(); }
		if (Rows && bChosen && Rows->IsGone()) { Rows.reset(); }
		if (Table && Table->IsGone()) { Table.reset(); }
		if (Sign && Sign->IsGone()) { Sign.reset(); }
	}

	void FClassicWindows::Draw(FDisplayList& List, const FClassicCovered& Covered)
	{
		if (Plate) { Plate->Draw(List); }
		Tag.Draw(List);
		if (Asked) { Asked->Draw(List); }
		// A hint and a lesson stand in one place.
		if (Foot && !Lesson && !Covered.bAll) { Foot->Draw(List); }
		if (Lesson && !Covered.bAll && !Covered.bLesson) { Lesson->Draw(List); }
		if (Middle && !Covered.bAll && !Covered.bMiddle) { Middle->Draw(List); }
		if (Rows) { Rows->Draw(List); }
		if (Table) { Table->Draw(List); }
		if (Sign) { Sign->Draw(List); }
	}
}
