#include "Simulation/Combat/BossGauge.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Combat/Data/CombatTableData.h"
#include "Simulation/Objects/RefinedObject.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** Whether every gauge shows, in use or not; the frames after the player is struck that the clock runs; the
			 * share of the reserve's most below which it is spent. */
			constexpr std::size_t ShowAll = 0x19A4, ClockFrames = 0x19B4, SpentShare = 0x19B5;
		}

		/** The kinds of gauge read by kind, and the stage manager's modes a round boss's is read by. */
		constexpr int32 KindCount = 5, ModeCount = 7;
		/** The fade in's frames, the fade out's, and those of the colour a gauge turns to (grey once bar and reserve are
		 * both empty, white again after). */
		constexpr int32 FadeInFrames = 4, FadeOutFrames = 20, ColourFrames = 30;

		/** A fade of the screen's colour toward another over some frames (none: at once). */
		void FadeTo(FBossGauge& Gauge, std::array<uint8, 4> Target, int32 Frames)
		{
			Gauge.FadeTarget = Target;
			Gauge.FadeFrames = Frames;
			if (Frames == 0)
			{
				Gauge.Colour = Target;
			}
		}

		/** Its alpha faded toward full or none, unless such a fade is already asked or it is there. */
		void FadeIn(FBossGauge& Gauge)
		{
			if (!Gauge.bFadingIn && Gauge.Colour[3] != 0xFF)
			{
				Gauge.bFadingIn = true;
				FadeTo(Gauge, {Gauge.Colour[0], Gauge.Colour[1], Gauge.Colour[2], 0xFF}, FadeInFrames);
			}
		}

		void FadeOut(FBossGauge& Gauge)
		{
			if (!Gauge.bFadingOut && Gauge.Colour[3] != 0)
			{
				Gauge.bFadingOut = true;
				FadeTo(Gauge, {Gauge.Colour[0], Gauge.Colour[1], Gauge.Colour[2], 0}, FadeOutFrames);
			}
		}

		/** A step of the fade: each byte by its gap to the target over the frames left (truncated), a frame fewer; with
		 * none left, the asked fades let go. */
		void StepFade(FBossGauge& Gauge)
		{
			if (Gauge.FadeFrames != 0)
			{
				for (std::size_t Byte = 0; Byte < 4; ++Byte)
				{
					const int32 Gap = static_cast<int32>(Gauge.FadeTarget[Byte]) - static_cast<int32>(Gauge.Colour[Byte]);
					Gauge.Colour[Byte] = static_cast<uint8>(Gauge.Colour[Byte] + static_cast<int8>(Gap / Gauge.FadeFrames));
				}
				--Gauge.FadeFrames;
			}
			if (Gauge.FadeFrames == 0)
			{
				Gauge.bFadingIn = Gauge.bFadingOut = false;
			}
		}
	}

	void FBossGauges::Assign(FRefinedObject& Body, bool bMain, int32 Kind, int32 StageLevel, int32 StageMode)
	{
		if (Of(Body) != nullptr)
		{
			return;
		}
		const auto Free = std::ranges::find_if(Gauges, [](const FBossGauge& Gauge) { return !Gauge.bInUse; });
		if (Free == Gauges.end())
		{
			return;
		}
		// One whose owner has a gauge stands beside that: next after the first's, the others making room for it.
		std::size_t Place = static_cast<std::size_t>(Free - Gauges.begin());
		const auto Owners = Body.OwnedBy() != nullptr ? std::ranges::find(Gauges, Body.OwnedBy(), &FBossGauge::Body) : Gauges.end();
		const std::size_t OwnerAt = static_cast<std::size_t>(Owners - Gauges.begin());
		PairAt.reset();
		if (1 < Place && Owners != Gauges.end())
		{
			if (OwnerAt == 0 ? Gauges.back().bInUse : OwnerAt + 1 != Place)
			{
				return;
			}
			if (Place == 2)
			{
				PairAt = OwnerAt;
			}
			if (OwnerAt == 0)
			{
				std::ranges::rotate(Gauges.begin() + 1, Gauges.end() - 1, Gauges.end());
				Place = 1;
			}
		}
		FBossGauge& Gauge = Gauges[Place];
		Gauge.Body = &Body;
		Gauge.bInUse = true;
		Gauge.bMain = Gauge.bActive = bMain;
		if (!bMain)
		{
			Gauge.Bar = Gauge.BarMost = Body.HitPoints;
			Gauge.Reserve = Gauge.ReserveMost = 0;
			return;
		}
		Gauge.Running = Gauge.SinceStruck = 0;
		// Its entry by its kind, or a round boss's by the stage manager's mode, and the stage's level (the last level's
		// beyond it).
		Gauge.Scale = 0.0f;
		Gauge.Seconds = 0;
		const CombatTableData::FBossGaugeEntry* Entry = nullptr;
		if (Kind == RoundBossKind)
		{
			if (0 <= StageLevel && 0 <= StageMode && StageMode < ModeCount)
			{
				Entry = &CombatTableData::BossGaugesByMode[StageMode][std::min(StageLevel, 7)];
			}
		}
		else if (0 <= Kind && Kind < KindCount && 0 <= StageLevel)
		{
			Entry = &CombatTableData::BossGaugesByKind[Kind][std::min(StageLevel, 7)];
		}
		if (Entry != nullptr)
		{
			Gauge.Scale = Entry->Scale;
			Gauge.Seconds = Entry->Seconds;
		}
		// The body's hit points and their most scaled; the bar theirs, the reserve five bars.
		const int32 Points = static_cast<int32>(Gauge.Scale * static_cast<float>(Body.HitPoints));
		const int32 Most = static_cast<int32>(Gauge.Scale * static_cast<float>(Body.MostHitPoints()));
		Body.TakeGaugeScale(Most, Points);
		Gauge.Bar = Points;
		Gauge.BarMost = Most;
		Gauge.Reserve = Points * 5;
		Gauge.ReserveMost = Most * 5;
	}

	const FBossGauge* FBossGauges::Of(const FRefinedObject& Body) const
	{
		const auto Found = std::ranges::find_if(Gauges, [&Body](const FBossGauge& Gauge) { return Gauge.Body == &Body; });
		return Found != Gauges.end() ? &*Found : nullptr;
	}

	FBossGauge* FBossGauges::StandingFor(const FRefinedObject& Body)
	{
		const auto Found = std::ranges::find_if(Gauges, [&Body](const FBossGauge& Gauge)
		{
			return Gauge.bActive && Gauge.Body == &Body;
		});
		return Found != Gauges.end() ? &*Found : nullptr;
	}

	bool FBossGauges::Damage(FBossGauge& Gauge, int32 Amount)
	{
		if (!Gauge.bActive)
		{
			return false;
		}
		const int32 Most = Gauge.BarMost;
		const int32 Left = Gauge.Bar - Amount;
		if (Left < 0)
		{
			Gauge.Bar = 0;
		}
		else
		{
			Gauge.Bar = std::min(Left, Most);
			if (0 < Gauge.Bar)
			{
				return false;
			}
		}
		if (Gauge.Reserve == 0)
		{
			return false;
		}
		// The bar broke: a bar taken from the reserve, and besides a share of the reserve's most by how long its clock
		// has run, up to half its time.
		const int32 Time = static_cast<int32>(static_cast<float>(Gauge.Seconds) * 60.0f);
		const int32 Ran = std::min(Gauge.Running, Time / 2);
		Gauge.Reserve = (Gauge.Reserve - Most)
			- static_cast<int32>((static_cast<float>(Ran) / static_cast<float>(Time))
				* (static_cast<float>(Gauge.ReserveMost) * 0.6f));
		Gauge.Running = Gauge.SinceStruck = 0;
		// Spent, it stands aside.
		if (Gauge.Reserve <= static_cast<int32>(Parameters.Float(Parameter::SpentShare)
			* static_cast<float>(Gauge.ReserveMost)))
		{
			Gauge.Reserve = 0;
			Gauge.bActive = false;
		}
		if (Gauge.Body != nullptr)
		{
			++Gauge.Body->GaugeBreaks;
			Gauge.Body->GaugeBroken();
		}
		Gauge.Bar = Gauge.BarMost;
		return true;
	}

	void FBossGauges::Update()
	{
		constexpr uint16 Death = 15;
		const bool bShowAll = Parameters.Float(Parameter::ShowAll) != 0.0f;
		const int32 ClockFrames = Parameters.Int(Parameter::ClockFrames);
		for (FBossGauge& Gauge : Gauges)
		{
			// A bar not standing in for its body mirrors the body's hit points (none in its death).
			if (Gauge.Body != nullptr && (!Gauge.bMain || !Gauge.bActive))
			{
				Gauge.Bar = Gauge.Body->Action() != Death ? Gauge.Body->HitPoints : 0;
				Gauge.BarMost = Gauge.Body->MostHitPoints();
			}
			if (bShowAll || Gauge.bInUse)
			{
				if (Gauge.Bar == 0 && Gauge.Reserve == 0)
				{
					if (Gauge.FadeFrames == 0)
					{
						FadeTo(Gauge, {0x60, 0x60, 0x60, 0xFF}, ColourFrames);
					}
				}
				else
				{
					if (Gauge.FadeFrames == 0 && Gauge.Colour[0] != 0xFF)
					{
						FadeTo(Gauge, {0xFF, 0xFF, 0xFF, 0xFF}, ColourFrames);
					}
					FadeIn(Gauge);
				}
			}
			else
			{
				FadeOut(Gauge);
			}
			if (Gauge.Shown() && Gauge.SinceStruck < ClockFrames)
			{
				++Gauge.Running;
				++Gauge.SinceStruck;
			}
		}
		for (FBossGauge& Gauge : Gauges)
		{
			StepFade(Gauge);
		}
	}

	void FBossGauges::PlayerStruck()
	{
		for (FBossGauge& Gauge : Gauges)
		{
			Gauge.SinceStruck = 0;
		}
	}

	void FBossGauges::Release()
	{
		for (FBossGauge& Gauge : Gauges)
		{
			if (Gauge.Body != nullptr)
			{
				Gauge.Body = nullptr;
				Gauge.bMain = Gauge.bActive = false;
			}
			Gauge.bInUse = false;
		}
	}

	void FBossGauges::PutAway()
	{
		Release();
		for (FBossGauge& Gauge : Gauges)
		{
			Gauge.Colour[3] = Gauge.FadeTarget[3] = 0;
			Gauge.FadeFrames = 0;
			Gauge.bFadingIn = false;
			Gauge.bFadingOut = true;
		}
	}

	void FBossGauges::Forget(const FRefinedObject& Gone)
	{
		for (FBossGauge& Gauge : Gauges)
		{
			if (Gauge.Body == &Gone)
			{
				Gauge.Body = nullptr;
			}
		}
	}
}
