#include "Simulation/Interface/ResultsScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		constexpr int32 BackComes = 449, BackGoes = 450, PanelComes = 451, PanelOfGrade = 452;
		/** The frames before the first part gives way, and those after the scores have rolled by. */
		constexpr uint32 FirstWait = 30, LaterWait = 60;
		/** Hurried past them all, it goes by itself this long after the last. */
		constexpr uint32 LeavesAfter = 30;
		/** The rolling lines: where they start and how far past the last they roll; where they stand once hurried. */
		constexpr float RollsFrom = 200.0f, RollsPast = 250.0f, RollHurriedTo = 300.0f, RollScale = 0.5f;
		constexpr int32 TicksASecond = 60, TicksAMinute = 3600;

		namespace Parameter
		{
			constexpr std::size_t ShowsAll = 6287, RollSpeed = 6288, RowHeight = 6320;
		}
	}

	bool FRollingNumber::Step()
	{
		if (Shown == Value)
		{
			return false;
		}
		if (Value < Shown || bAtOnce)
		{
			Shown = Value;
			return false;
		}
		constexpr float Share = 0.05f;
		Shown += std::max(static_cast<int32>(static_cast<float>(Value - Shown) * Share), 1);
		return true;
	}

	void FResultsScreen::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Back.SetAnimations(Set);
	}

	void FResultsScreen::Show(const FEncounterScore& InScore, std::span<const uint32> Asked, const FRefinedParameters& Parameters,
		bool bInAreaMastered)
	{
		Clear();
		Scored = InScore;
		bAreaMastered = bInAreaMastered;
		const int32 Ticks = static_cast<int32>(Scored.StageTicks);
		TimeParts[0].Value = Ticks / TicksAMinute;
		TimeParts[1].Value = Ticks / TicksASecond % TicksASecond;
		TimeParts[2].Value = Ticks % TicksASecond * 100 / TicksASecond;
		LongestChain.Value = static_cast<int32>(Scored.Tallies[static_cast<std::size_t>(EScoreTally::LongestChain)]);
		PageScoreShown.Value = static_cast<int32>(Scored.Score);
		for (std::size_t Index = 0; Index < GradeScores.size() && Index < Asked.size(); ++Index)
		{
			GradeScores[Index].Value = static_cast<int32>(Asked[Index]);
		}
		for (std::size_t Index = 0; Index < Scored.Parts.size(); ++Index)
		{
			const FLine Line{static_cast<int32>(Index), static_cast<int32>(Scored.Tallies[Index]),
				static_cast<int32>(Scored.Parts[Index])};
			if (std::numeric_limits<float>::epsilon() <= std::fabs(Scored.Parts[Index]))
			{
				RollingLines.push_back(Line);
			}
			if (Line.Points != 0 || Parameters.Float(Parameter::ShowsAll) != 0.0f)
			{
				ListedLines.push_back(Line);
			}
		}
		Open();
	}

	void FResultsScreen::Clear()
	{
		TimeParts = {};
		LongestChain = ScoreShown = PageScoreShown = {};
		GradeScores = {};
		RollingLines.clear();
		ListedLines.clear();
		ChosenLine = FirstLine = 0;
		Furthest = TimeAndChain;
		Wait = FirstWait;
		bHurried = bOpenAsked = bCloseAsked = false;
		Sequence.SetStep(0, ScreenStep::Closed);
	}

	void FResultsScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Screens.Map.Close();
			Frame.Objects.FrameStageClear();
			Panel.Restart(PanelComes, 1.0f);
			Back.Restart(BackComes, 1.0f);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FResultsScreen::WaitFor(EPart Next)
	{
		if (Wait < Sequence.Ages()[1])
		{
			Sequence.SetStep(1, Next);
		}
	}

	void FResultsScreen::WhileRunning(FScreenFrame& Frame)
	{
		const bool bSquare = Frame.Pressed(ELogicalInput::MenuSquare);
		const bool bCircle = !bSquare && Frame.Pressed(ELogicalInput::Circle);
		bHurried = bHurried || bCircle;
		if (bSquare || bCircle)
		{
			Wait = 0;
		}
		Furthest = std::max(Furthest, Part());
		switch (Part())
		{
		case TimeAndChain:
			WaitFor(Scores);
			break;
		case Scores:
			RollScores(Frame, bSquare || bHurried);
			break;
		case Thresholds:
			WaitFor(Grade);
			break;
		case Grade:
			if (Sequence.OnEntry(1, true))
			{
				Panel.Change(PanelOfGrade);
			}
			if (Panel.Marked())
			{
				Sequence.SetStep(1, Treasures);
			}
			break;
		case Treasures:
			WaitFor(Coins);
			break;
		case Coins:
			if (Sequence.OnEntry(1, true) && bAreaMastered && Frame.Objects.Lessons.Running() == nullptr)
			{
				Frame.Objects.Trophies.MasterArea();
			}
			// Once Gwendolyn's story is under way, the tip of the score and its rank comes first; the screen waits until
			// no tip is told or waits.
			if (Sequence.Steps()[2] == 0)
			{
				FRefinedObjects& Objects = Frame.Objects;
				if (Objects.Settings.GwendolynChapter != 0)
				{
					if (Sequence.OnEntry(2, true))
					{
						Objects.Tips.Ask(Objects, Tip::ScoreRank);
					}
					if (!Objects.Tips.Idle())
					{
						break;
					}
				}
				Sequence.NextStep(2);
				break;
			}
			if (!bHurried)
			{
				WaitFor(MainPage);
			}
			else if (LeavesAfter < Sequence.Ages()[1])
			{
				Sequence.SetStep(0, ScreenStep::Closing);
			}
			break;
		case ScorePage:
		case MainPage:
			TurnPages(Frame);
			break;
		}
		CountNumbers(Frame);
	}

	void FResultsScreen::RollScores(const FScreenFrame& Frame, bool bHurriedNow)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		if (Sequence.OnEntry(1, true))
		{
			ScoreShown.Value = static_cast<int32>(Scored.Score);
			RollY = RollsFrom;
			RollLeft = RollScale * static_cast<float>(RollingLines.size()) * Parameters.Float(Parameter::RowHeight) + RollsPast;
		}
		if (bHurriedNow)
		{
			ScoreShown.bAtOnce = true;
			RollY = RollHurriedTo;
			RollLeft = 0.0f;
		}
		const float Speed = Parameters.Float(Parameter::RollSpeed);
		RollY -= Speed;
		RollLeft -= Speed;
		if (RollLeft < 0.0f)
		{
			Wait = LaterWait;
			Sequence.SetStep(1, Thresholds);
		}
	}

	void FResultsScreen::TurnPages(const FScreenFrame& Frame)
	{
		const bool bScorePage = Part() == ScorePage;
		if (Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			Frame.PlaySound(MenuSound::ChangesPlaces);
			Sequence.SetStep(1, bScorePage ? MainPage : ScorePage);
			// The press that turned the page turns it once.
			Sequence.StopRepeating = true;
			return;
		}
		if (bScorePage && Frame.Repeated(ELogicalInput::LookUp))
		{
			Choose(ChosenLine - 1);
			return;
		}
		if (bScorePage && Frame.Repeated(ELogicalInput::LookDown))
		{
			Choose(ChosenLine + 1);
			return;
		}
		if (Frame.Pressed(ELogicalInput::Circle))
		{
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FResultsScreen::Choose(int32 Line)
	{
		const int32 Lines = static_cast<int32>(ListedLines.size());
		ChosenLine = std::clamp(Line, 0, std::max(Lines - 1, 0));
		// A line past it stays in sight either way.
		const int32 Above = FirstLine + 1, Below = FirstLine + RowsInSight - 2;
		FirstLine += Below < ChosenLine ? ChosenLine - Below : ChosenLine < Above ? ChosenLine - Above : 0;
		FirstLine = std::clamp(FirstLine, 0, std::max(Lines - RowsInSight, 0));
	}

	void FResultsScreen::CountNumbers(const FScreenFrame& Frame)
	{
		const auto Count = [&Frame](FRollingNumber& Number)
		{
			constexpr int32 CountSound = 342;
			if (Number.Step())
			{
				Frame.PlaySound(CountSound);
			}
		};
		// The page out of sight stands still, once the pages are there to turn between.
		if (Part() != MainPage)
		{
			Count(PageScoreShown);
		}
		if (Part() != ScorePage)
		{
			std::ranges::for_each(TimeParts, Count);
			Count(LongestChain);
			Count(ScoreShown);
			if (Thresholds <= Furthest)
			{
				std::ranges::for_each(GradeScores, Count);
			}
		}
	}

	void FResultsScreen::WhileClosing(FScreenFrame& Frame)
	{
		Back.Change(BackGoes);
		if (Back.Marked())
		{
			Frame.Objects.ReleaseStageClear();
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FResultsScreen::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		Back.Step();
	}
}
