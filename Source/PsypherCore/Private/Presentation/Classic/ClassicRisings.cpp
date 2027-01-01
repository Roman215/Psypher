#include "Presentation/Classic/ClassicRisings.h"

#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr FSpriteColour LostColour{255, 215, 180, 255}, MendedColour{128, 255, 215, 255}, WordsColour{255, 255, 255, 255};
		constexpr float WordsSize = 0.66f, WordsUp = 100.0f, RisesBy = 3.0f;
		constexpr int32 WordsLast = 120, NextAfter = 14;

		constexpr std::string_view LifeGrown = "LEVELUP_1_00", StrengthGrown = "LEVELUP_2_00";
		constexpr float GrownUp = 120.0f, LevelSize = 1.6f;
		/** Where the first of its two figures stands from the middle. */
		constexpr std::array<float, 2> LevelOff{17.0f, 15.0f};
		constexpr int32 LevelFrom = 5, LevelFor = 51, SoundOfGrowth = 0x158;

		/** Where a place of the area's is on the screen. */
		std::array<float, 2> OnScreen(const FClassicWorld& World, const std::array<float, 2>& At, float Zoom)
		{
			return {std::trunc((World.Around(At[0]) - World.View[0] - World.PictureAside) * Zoom), std::trunc((At[1] - World.View[1]) * Zoom)};
		}
	}

	void FClassicRisings::Tell(const FClassicActor& Of, int32 Amount, bool bMended)
	{
		Risings.push_back({&Of, ClassicNumberText("%d", Amount), bMended ? MendedColour : LostColour, false,
			FClassicFigures(Pen, ClassicViews::Risings, {}, 1.0f), std::nullopt});
	}

	void FClassicRisings::Tell(const FClassicActor& Of, std::string Words)
	{
		Risings.push_back({&Of, std::move(Words), WordsColour, true, FClassicFigures(Pen, ClassicViews::Risings, {}, WordsSize), std::nullopt});
	}

	void FClassicRisings::Resisted(const FClassicActor& Of, std::string Words, int32 Word)
	{
		const auto Last = std::ranges::find(Risings | std::views::reverse, &Of, &FRising::Of);
		if (Last != std::ranges::rend(Risings) && Last->Word == Word) { return; }
		Tell(Of, std::move(Words));
		Risings.back().Word = Word;
	}

	void FClassicRisings::Step(const FClassicWorld& World, float Zoom, FLibraryRand& Random)
	{
		std::erase_if(Risings, [&World](const FRising& One)
		{
			return std::ranges::none_of(World.Actors(), [&One](const auto& Actor) { return Actor.get() == One.Of; });
		});
		for (std::size_t Each = 0; Each < Risings.size(); ++Each)
		{
			FRising& One = Risings[Each];
			const std::array<float, 2> At = OnScreen(World, One.Of->Place, Zoom);
			if (!One.Clock)
			{
				const auto First = Risings.begin(), Mine = First + static_cast<std::ptrdiff_t>(Each);
				const auto Before = std::find_if(std::make_reverse_iterator(Mine), Risings.rend(), [&One](const FRising& Other) { return Other.Of == One.Of; });
				if (Before != Risings.rend() && Before->Clock.value_or(0) <= NextAfter) { continue; }
				One.Clock = 0;
				One.Figures.Fit();
				One.Figures.Say(One.Text);
				One.Figures.Tint(One.Colour);
				// A number's go up again as soon as they have come.
				if (!One.bWords) { One.Figures.Go(FClassicFigures::EGoes::Up); }
			}
			One.Figures.MoveTo({At[0], At[1] - (One.bWords ? WordsUp : RisesBy * static_cast<float>(*One.Clock))});
			One.Figures.Step(Random);
			++*One.Clock;
		}
		std::erase_if(Risings, [](const FRising& One) { return One.Clock && (One.bWords ? WordsLast <= *One.Clock : One.Figures.IsGone()); });
	}

	void FClassicRisings::Draw(FDisplayList& List)
	{
		for (FRising& One : Risings)
		{
			if (One.Clock) { One.Figures.Draw(List); }
		}
	}

	FClassicLevelUp::FClassicLevelUp(const FClassicPen& InPen, const FClassicActor& InOf, int32 Level, bool bOfLife)
		: Pen(InPen), Of(InOf), Sprite(InPen.Sprite(bOfLife ? LifeGrown : StrengthGrown, ClassicViews::Cockpit)), Figures(InPen, ClassicViews::Cockpit, {}, LevelSize)
	{
		Figures.Set(ClassicNumberText("%2d", Level + 1));
	}

	int32 FClassicLevelUp::Step(const FClassicWorld& World, float Zoom)
	{
		bOver = bOver || (Sprite.Flags & SpriteFlags::Marked) != 0;
		const std::array<float, 2> At = OnScreen(World, Of.Place, Zoom);
		Sprite.Matrix.Rows[3] = {At[0], At[1] - GrownUp, 0.0f, 1.0f};
		Figures.MoveTo({At[0] + LevelOff[0], At[1] - GrownUp + LevelOff[1]});
		return Clock++ == LevelFrom ? SoundOfGrowth : 0;
	}

	void FClassicLevelUp::Draw(FDisplayList& List)
	{
		if (bOver) { return; }
		Pen.Draw(List, Sprite);
		// The step that shows it has been counted.
		if (LevelFrom < Clock && Clock <= LevelFrom + LevelFor) { Figures.Draw(List); }
	}
}
