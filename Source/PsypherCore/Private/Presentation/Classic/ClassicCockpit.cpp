#include "Presentation/Classic/ClassicCockpit.h"

#include "Presentation/Classic/ClassicLabels.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<float, 2> TimeAt{245.0f, -194.0f};
		/** Where no phozons are told of. */
		constexpr int32 Cafe = 36, Restaurant = 37;
		constexpr int32 SoundOfHundred = 0x159;
	}

	FClassicCockpit::FClassicCockpit(const FParts& InParts, int32 InArea, bool bInDark)
		: Parts(InParts), Area(InArea), bDark(bInDark), Radar(InParts.Pen, InParts.Edges, InArea == ClassicArea::Groundless)
		, Gauge(InParts.Pen.PlacedBy(AtLeft), InParts.Pen.PlacedBy(AtRight)), Chain(InParts.Pen.PlacedBy(AtLeft), FClassicLabels::Of(InParts.Language))
		, Ailments(InParts.Pen.PlacedBy(AtLeft)), Bosses(InParts.Pen), Risings(InParts.Pen)
		, Ring(InParts.Pen, InParts.Things, InParts.Flags), Board(InParts.Pen, InParts.Things), Spells(InParts.Pen), Time(InParts.Pen.PlacedBy(AtRight), ClassicViews::Gauge, TimeAt, 1.0f)
	{
		Wear(Parts.Refined);
	}

	void FClassicCockpit::Wear(const std::optional<FRefinedGaugeParts>& Refined)
	{
		if (Refined.has_value() == InRefined.has_value()) { return; }
		if (Refined) { InRefined.emplace(*Refined); }
		else { InRefined.reset(); }
	}

	std::array<float, 2> FClassicCockpit::MarksOff(int32 Mark) const
	{
		const std::array<float, 2> Worn = InRefined ? FClassicInRefined::MarksOff(Mark) : std::array<float, 2>{};
		return {AtLeft.Off[0] + Worn[0], Worn[1]};
	}

	bool FClassicCockpit::ShowsGauge(const FClassicPlayer& Her) const { return !bPutAway && !bCovered && Her.Board().IsGone(); }

	void FClassicCockpit::Tell(const FClassicActor& Of, int32 Amount, bool bMended, bool bHers)
	{
		if (InRefined) { InRefined->Tell(Of, Amount, bMended, bHers); }
		else { Risings.Tell(Of, Amount, bMended); }
	}

	void FClassicCockpit::Ailed(const FClassicActor& Of, EClassicAilment Which, int32 Degree)
	{
		const FClassicLabels& Labels = FClassicLabels::Of(Parts.Language);
		const char* const Words = (0 < Degree ? Labels.Ails : Labels.Recovers)[static_cast<std::size_t>(Which)];
		if (Words != nullptr) { Risings.Tell(Of, ClassicNumberText(Words, Degree)); }
	}

	void FClassicCockpit::Resisted(const FClassicActor& Of, EClassicAilment Which)
	{
		/** The numbers of the words, by the ailment: paralysis's is any number's, so they rise only over other words. */
		static constexpr std::array<int32, 7> Words{1, 2, 3, 4, 0, 5, 6};
		const std::size_t Index = static_cast<std::size_t>(Which);
		Risings.Resisted(Of, FClassicLabels::Of(Parts.Language).Resists[Index], Words[Index]);
	}

	void FClassicCockpit::TellResults(const FClassicResults::FOf& Of) { Told.emplace(Parts.Pen, FClassicLabels::Of(Parts.Language), Of, Parts.Plays); }

	void FClassicCockpit::Step(const FNow& Now)
	{
		FLibraryRand& Random = Now.World.Random;
		Zoom = Now.Zoom;
		bCalm = Now.bCalm;
		bNoRadar = Now.bNoRadar;
		AtLeft.Off[0] = -Now.Beside;
		AtRight.Off[0] = Now.Beside;
		const bool bPhozons = Parts.Flags.Word(ClassicWord::CountsPhozons) != 0 && Area != Cafe && Area != Restaurant;
		FClassicStanding Standing = FClassicStanding::Of(Now.Her);
		if (bPhozons) { Standing.Phozons = FClassicPhozon::About(Now.World); }
		if (Gauge.Step(Standing, Now.World.Frame, Random)) { Parts.Plays(SoundOfHundred); }
		const bool bStands = Now.World.HoldsOthers();
		if (!bStands && Chain.Step(Random)) { Now.Her.DrawsLuck(); }
		Ailments.Step(FClassicAilmentRows::Of(Now.Her));
		if (!bStands) { Risings.Step(Now.World, Zoom, Random); }
		if (Now.Time && Parts.Flags.Word(ClassicWord::Timer) != 0) { Time.Set(ClassicClockText(*Now.Time)); }
		else { Time.Clear(); }
		if (Growth && !bStands)
		{
			if (const int32 Sound = Growth->Step(Now.World, Zoom); Sound != 0) { Parts.Plays(Sound); }
			if (Growth->IsOver()) { Growth.reset(); }
		}
		if (Told) { Told->Step(Now.Pad, Random); }
		if (InRefined && !bStands) { InRefined->Step({Now.World, Now.Her, Chain, Bosses, bCalm, Now.Beside}); }
		Ring.Step(Now.World, Now.Her, Zoom, Parts.Windows);
		Board.Step(Now.Her, Parts.Windows);
		Spells.Step(Now.Her, Parts.Windows);
	}

	void FClassicCockpit::Draw(FDisplayList& List, const FClassicWorld& World, const FClassicPlayer& Her)
	{
		const bool bGauge = ShowsGauge(Her), bUncovered = !bCovered && Her.Board().IsGone(), bMiddle = !bPutAway && !bCovered;
		const bool bRow = bUncovered && Her.Ring().IsShut() && Her.SpellRing().IsShut();
		if (!bCalm)
		{
			if (!InRefined) { DrawClassicLifeGauges(List, World, &Her, Parts.Flags.Word(ClassicWord::TwoGauges) != 0); }
			if (bMiddle) { Radar.Draw(List, World, Zoom, bNoRadar || (bDark && !Her.IsUnder(ClassicCharm::LightsTheDark)), AtRight.Off[0]); }
		}
		Risings.Draw(List);
		if (InRefined) { InRefined->Draw(List, {.bGauge = bGauge, .bBosses = bMiddle, .bRow = bRow}); }
		else
		{
			if (bGauge) { Gauge.Draw(List); }
			if (bRow) { Chain.Draw(List); }
			if (bUncovered) { Ailments.Draw(List); }
			if (bMiddle) { Bosses.Draw(List); }
		}
		if (bUncovered) { Time.Draw(List); }
		Ring.Draw(List, World, Her);
		Board.Draw(List, Her);
		Spells.Draw(List, World, Her);
		if (Growth) { Growth->Draw(List); }
		if (Told) { Told->Draw(List); }
	}
}
