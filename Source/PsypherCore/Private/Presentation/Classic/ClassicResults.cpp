#include "Presentation/Classic/ClassicResults.h"

#include "Presentation/Classic/ClassicLabels.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/PortOptions.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = ClassicViews::Lines;
		constexpr std::array<std::string_view, 3> Cloths{"B_FRAME_LA_1_00", "B_FRAME_LA_2_00", "B_FRAME_LA_3_00"};
		/** Where the cloth hangs and where it comes from, across the screen; and from where on, in its own places, it is nothing but black. */
		constexpr float ClothHangs = 90.0f, ClothComes = 500.0f, ClothBlack = 250.0f, ClothHalfHeight = 300.0f;
		constexpr std::array<std::string_view, 5> Grades{"LV_S_00", "LV_A_00", "LV_B_00", "LV_C_00", "LV_D_00"};
		constexpr std::array<float, 2> WordsAt{170.0f, 10.0f}, GradeAt{250.0f, 150.0f};
		constexpr float Lifts = 10.0f, LiftsFast = 40.0f, LiftedTo = -288.0f;
		constexpr int32 ComesSound = 0x15D, GradeSound = 0x155, CountSound = 0x156, WorthSound = 0x157;
		constexpr int32 Rests = 60, StaysFor = 0x77, GradeShines = 60, GradeGoes = 40, ClothWaits = 30;
		constexpr float SumSize = 2.0f;
		constexpr FSpriteColour SumColour{255, 255, 255, 255}, CountColour{237, 166, 86, 255};
		/** How fast the sum runs, and how much of what is left the others take; so much more with the button held. */
		constexpr int32 SumPace = 10, Faster = 4;
		constexpr double CountShare = 0.1;

		/** What is told one after another: a picture by its letter, so far down; or a number. */
		enum class ETold : uint8 { Logo, Worth, Sum, Time, ForTime, Lost, ForWounds, FromBefore };
		struct FPart
		{
			ETold Is;
			char Letter = 0;
			float X = 0.0f, Y = 0.0f;
		};
		constexpr float CountsX = 211.0f;
		constexpr std::array Parts{FPart{ETold::Logo, 'A'}, FPart{ETold::Sum, 0, 272.0f, -160.0f}, FPart{ETold::Logo, 'B'},
			FPart{ETold::Time, 0, CountsX, -90.0f}, FPart{ETold::ForTime, 0, CountsX, -60.0f}, FPart{ETold::Worth, 'E'}, FPart{ETold::Logo, 'C'},
			FPart{ETold::Lost, 0, CountsX, 0.0f}, FPart{ETold::Worth, 'F'}, FPart{ETold::ForWounds, 0, CountsX, 30.0f},
			FPart{ETold::Worth, 'E', 0.0f, 90.0f}, FPart{ETold::Logo, 'D'}, FPart{ETold::FromBefore, 0, CountsX, 90.0f},
			FPart{ETold::Worth, 'E', 0.0f, 150.0f}};
		/** Then how good it was, and all is left to be read. */
		constexpr std::size_t GradePart = Parts.size(), LastPart = GradePart + 1;

		bool IsLogo(const FPart& Of) { return Of.Is == ETold::Logo || Of.Is == ETold::Worth; }
		bool IsMarked(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0; }
		std::string LogoName(char Letter, char Phase) { return std::string("CLEAR_") + Letter + "_" + Phase + "_00"; }
	}

	FClassicResults::FClassicResults(const FClassicPen& InPen, const FClassicLabels& Labels, const FOf& InOf, std::function<void(int32)> InPlays)
		: Pen(InPen), Of(InOf), Plays(std::move(InPlays)), SaysFor(Labels.StageClearFor), Cloth(InPen.Sprite(Cloths[0], View))
		, Words(InPen, View, WordsAt, Labels.StageClearSize), WordsY(WordsAt[1])
	{
		Words.Fit();
		Words.Say(Labels.StageClear);
		Plays(ComesSound);
	}

	void FClassicResults::StepLogo(FLogo& Logo, bool bHeld)
	{
		const bool bMarked = IsMarked(Logo.Sprite);
		if (!Logo.bCome) { Logo.bCome = bMarked || bHeld; }
		if (!Logo.bCome) { return; }
		if (FClassicPen::Change(Logo.Sprite, LogoName(Logo.Letter, bLeaves ? '3' : '2')) && bLeaves) { Logo.bGone = Logo.bGone || bMarked; }
	}

	void FClassicResults::StepCount(FCount& Count, bool bHeld)
	{
		const int32 Left = Count.Goal - Count.Now;
		if (Left == 0) { return; }
		const int32 Pace = (Count.Kind == ECounts::Sum ? SumPace : std::max(1, static_cast<int32>(std::abs(Left) * CountShare))) * (bHeld ? Faster : 1);
		Count.Now = std::abs(Left) <= Pace ? Count.Goal : Count.Now + (Left < 0 ? -Pace : Pace);
		Plays(CountSound);
		Count.Figures.Set(Count.Kind == ECounts::Time ? ClassicClockText(Count.Now) : ClassicNumberText(Count.Kind == ECounts::Sum ? "%03d" : "%06d", Count.Now));
		Count.Figures.Tint(Count.Kind == ECounts::Sum ? SumColour : CountColour);
		if (Count.Kind != ECounts::Time) { Count.Figures.DimZeros(); }
	}

	void FClassicResults::BeginPart()
	{
		const FPart& Next = Parts[Part];
		if (IsLogo(Next))
		{
			FLogo& Made = Logos.emplace_back(Next.Letter, Pen.Sprite(LogoName(Next.Letter, '1'), View));
			Made.Sprite.Matrix.Rows[3][1] = Next.Y;
			if (Next.Is == ETold::Worth) { Plays(WorthSound); }
			return;
		}
		const auto Goal = [this](ETold Is)
		{
			switch (Is)
			{
			case ETold::Time: return Of.Steps;
			case ETold::ForTime: return Of.Score.ForTime;
			case ETold::Lost: return Of.Lost;
			case ETold::ForWounds: return Of.Score.ForWounds;
			case ETold::FromBefore: return Of.Score.FromBefore;
			default: return 0;
			}
		};
		const ECounts Kind = Next.Is == ETold::Sum ? ECounts::Sum : Next.Is == ETold::Time ? ECounts::Time : ECounts::Points;
		Counts.push_back({Kind, Goal(Next.Is), FClassicFigures(Pen, View, {Next.X, Next.Y}, Kind == ECounts::Sum ? SumSize : 1.0f)});
	}

	bool FClassicResults::IsPartDone(bool bHeld) const
	{
		if (Part < GradePart) { return IsLogo(Parts[Part]) ? Logos.back().bCome : Counts.back().Now == Counts.back().Goal; }
		return bHeld || Rests < Clock;
	}

	void FClassicResults::StepCounts(const FClassicPad& Pad, bool bHeld)
	{
		if (Part == LastPart)
		{
			if (Clock <= StaysFor && !Pad.Pressed(EClassicButton::Square)) { return; }
			bLeaves = true;
			GradeClock = 0;
			for (FCount& Count : Counts)
			{
				if (bHeld) { Count.Figures.Clear(); }
				else { Count.Figures.Go(FClassicFigures::EGoes::Away); }
			}
			Enter(EPhase::Closes);
			return;
		}
		if (Clock == 1 && Part < GradePart)
		{
			BeginPart();
			return;
		}
		if (!IsPartDone(bHeld)) { return; }
		if (Part < GradePart)
		{
			const ETold Is = Parts[Part].Is;
			if (Is == ETold::ForTime || Is == ETold::ForWounds || Is == ETold::FromBefore) { Counts[Sum].Goal += Counts.back().Goal; }
		}
		else if (!Grade)
		{
			Grade = Pen.Sprite(Grades[static_cast<std::size_t>(std::clamp(Of.Score.Rank, 0, static_cast<int32>(Grades.size()) - 1))], View);
			Grade->Matrix.Rows[3] = {GradeAt[0], GradeAt[1], 0.0f, 1.0f};
			Plays(GradeSound);
			// The same wait again.
			Clock = 0;
			return;
		}
		++Part;
		Clock = 0;
	}

	void FClassicResults::Step(const FClassicPad& Pad, FLibraryRand& Random)
	{
		const bool bHeld = Pad.Held(EClassicButton::Square);
		++Clock;
		++GradeClock;
		switch (Phase)
		{
		case EPhase::Opens:
			if (!IsMarked(Cloth)) { break; }
			FClassicPen::Change(Cloth, Cloths[1]);
			Enter(EPhase::Says);
			break;
		case EPhase::Says:
			if (bHeld) { Words.Rest(); }
			if (bHeld || SaysFor <= Clock) { Enter(EPhase::Lifts); }
			break;
		case EPhase::Lifts:
			WordsY -= bHeld ? LiftsFast : Lifts;
			Words.MoveTo({WordsAt[0], WordsY});
			if (WordsY < LiftedTo) { Enter(EPhase::Counts); }
			break;
		case EPhase::Counts: StepCounts(Pad, bHeld); break;
		case EPhase::Closes:
			if (Clock < ClothWaits) { break; }
			if (const bool bMarked = IsMarked(Cloth); FClassicPen::Change(Cloth, Cloths[2]) && bMarked) { Enter(EPhase::Over); }
			break;
		case EPhase::Over: return;
		}
		if (Phase == EPhase::Says || Phase == EPhase::Lifts) { Words.Step(Random); }
		for (FLogo& Logo : Logos) { StepLogo(Logo, bHeld); }
		for (FCount& Count : Counts)
		{
			if (!bLeaves) { StepCount(Count, bHeld); }
			Count.Figures.Step(Random);
		}
	}

	void FClassicResults::DrawClothBeside(FDisplayList& List)
	{
		const float Beside = GaugesBeside(List.Screen.Shown, EHudArea::Screen);
		if (Beside <= 0.0f) { return; }
		// It comes from just past the edge of the original's picture, which cuts it off as it hangs. A wider picture has it come from past
		// its own, and more of it hang there.
		Cloth.Matrix.Rows[3][0] = 0.0f;
		Cloth.Pose();
		const float Off = (Cloth.Tracks.back().World.Rows[3][0] - ClothHangs) / (ClothComes - ClothHangs);
		Cloth.Matrix.Rows[3][0] = Beside * std::clamp(Off, 0.0f, 1.0f);
		Cloth.Pose();
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255};
		const std::array<FShapeVertex, 2> Corners{{{{ClothBlack, -ClothHalfHeight, 0.0f}, Black, {}},
			{{ClothBlack + Beside * 2.0f + ClothComes, ClothHalfHeight, 0.0f}, Black, {}}}};
		FShapeDrawItem Item;
		Item.World = Cloth.Tracks.back().World;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Vertices = Corners;
		List.Queue(View, 0, 0, Item);
	}

	void FClassicResults::Draw(FDisplayList& List)
	{
		if (IsOver()) { return; }
		DrawClothBeside(List);
		Pen.Draw(List, Cloth);
		if (Phase == EPhase::Says || Phase == EPhase::Lifts) { Words.Draw(List); }
		for (FLogo& Logo : Logos)
		{
			if (!Logo.bGone) { Pen.Draw(List, Logo.Sprite); }
		}
		for (FCount& Count : Counts) { Count.Figures.Draw(List); }
		if (!Grade || (bLeaves && GradeGoes <= GradeClock)) { return; }
		FSpriteLook Look;
		if (bLeaves) { Grade->Colours[0].A = static_cast<uint8>(255 - 255 * GradeClock / GradeGoes); }
		else if (const int32 Shone = static_cast<int32>(Grade->TimeSinceSet); Shone < GradeShines)
		{
			Look.FogSwitch = 1;
			Look.FogAmount = static_cast<uint8>(255 - 255 * Shone / GradeShines);
		}
		Pen.Draw(List, *Grade, Look);
	}
}
