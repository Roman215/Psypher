#include "CockpitGauges.h"

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <string>

namespace Psypher::Presentation
{
	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t LabelScale = 6565, MainLabelAside = 6566;
			/** The label's place by the gauge's size, across then down; how far the gauges stand from each other by how
			 * many there are; the reserve's place across by the gauge's size, and down. */
			constexpr std::size_t LabelPlace = 6567, Apart = 6573, ReserveAcross = 6576, ReserveDown = 6579;
		}

		/** The sizes: alone, two, and more. Each one's two layers (what is left, and what is shown going), and the shares
		 * between which neither end of the bar is drawn. */
		constexpr int32 Sizes = 3, MostBosses = 4;
		constexpr int32 LeftPictures[Sizes] = {0xFF, 0x102, 0x105}, GoingPictures[Sizes] = {0x100, 0x103, 0x106};
		constexpr int32 ReserveLeft = 0x108, ReserveGoing = 0x109, ReserveEnds = 3;
		constexpr float LowestShares[] = {0.006f, 0.0105f, 0.015f, 0.015f}, HighestShares[] = {0.984f, 0.972f, 0.96f, 0.96f};
	}

	FBossesShown BossesOf(const FBossGauges& Gauges)
	{
		FBossesShown Made;
		for (std::size_t Index = 0; Index < Made.size(); ++Index)
		{
			const FBossGauge& Gauge = Gauges.All()[Index];
			Made[Index] = {Gauge.bInUse, Gauge.bMain, Gauge.Colour, std::nullopt, Gauge.Bar, Gauge.BarMost, Gauge.Reserve, Gauge.ReserveMost};
			if (Gauge.Body != nullptr)
			{
				Made[Index].Level = Gauge.Body->Level() + 1;
			}
		}
		return Made;
	}

	class FBossBars::FBoss final : public FWidget
	{
	public:
		explicit FBoss(const FInterfaceArtwork& Artwork)
			: Label(Carry<FTextWidget>(Artwork, EGameFont::C)), Points(*this, Artwork), Reserve(*this, Artwork)
		{
			Colour.Now[3] = 0;
		}

		/** Stands in its place at its size, its pictures begun anew. */
		void StandAt(float Across, int32 InSize, bool bInMain, const FRefinedParameters& Parameters)
		{
			Size = InSize;
			bMain = bInMain;
			Position = {Across, 0.0f};
			Points.Pose(LeftPictures[Size], GoingPictures[Size]);
			Points.Ends = Size;
			Reserve.Pose(bMain ? ReserveLeft : -1, bMain ? ReserveGoing : -1);
			Reserve.Ends = ReserveEnds;
			const std::array<float, 2> Place{Parameters.Float(Parameter::ReserveAcross + static_cast<std::size_t>(Size)),
				Parameters.Float(Parameter::ReserveDown)};
			Reserve.Left->Position = Reserve.Going->Position = Place;
			const std::size_t LabelAt = Parameter::LabelPlace + 2 * static_cast<std::size_t>(Size);
			Label.Position = {Parameters.Float(LabelAt) + (bMain ? Parameters.Float(Parameter::MainLabelAside) : 0.0f),
				Parameters.Float(LabelAt + 1)};
			Label.SetScale(Parameters.Float(Parameter::LabelScale));
		}

		void Follow(const FBossShown& Shown)
		{
			Colour.Now = Shown.Colour;
			if (Shown.Level)
			{
				Level = Shown.Level;
			}
			if (Shown.Colour[3] == 0)
			{
				return;
			}
			if (Level)
			{
				Label.SetText("Lv" + std::to_string(*Level));
			}
			Points.Show(Shown.Bar, Shown.BarMost);
			Reserve.Show(Shown.Reserve, Shown.ReserveMost);
		}

	protected:
		void StepOwn() override
		{
			Points.Bar.Step();
			Reserve.Bar.Step();
		}

	private:
		struct FLayers
		{
			FLayers(FBoss& Boss, const FInterfaceArtwork& Artwork)
				: Left(&Boss.Carry<FSpriteWidget>(Artwork, -1)), Going(&Boss.Carry<FSpriteWidget>(Artwork, -1))
			{
			}

			void Pose(int32 LeftPicture, int32 GoingPicture)
			{
				Left->Change(LeftPicture);
				Going->Change(GoingPicture);
			}

			void Show(int32 Value, int32 Most)
			{
				Bar.Target = static_cast<float>(Value);
				Bar.Most = static_cast<float>(Most);
				const auto Place = [this](float Part, float Whole)
				{
					if (Whole <= 0.0f)
					{
						return 0.0f;
					}
					const float Share = Part / Whole;
					const float Lowest = LowestShares[Ends], Highest = HighestShares[Ends];
					const bool bBetween = 0.0f < Share && Share < 1.0f;
					return (bBetween ? std::clamp(Share, Lowest, Highest) : Share) * 100.0f;
				};
				Left->StandAtTime(Place(Bar.Target, Bar.Most));
				Going->StandAtTime(Place(Bar.Shown, Bar.Most));
			}

			FSpriteWidget *Left, *Going;
			FGaugeBar Bar;
			int32 Ends = 0;
		};

		FTextWidget& Label;
		FLayers Points, Reserve;
		int32 Size = 0;
		std::optional<int32> Level;
		bool bMain = false;
	};

	FBossBars::FBossBars(const FInterfaceArtwork& Artwork)
	{
		for (int32 Index = 0; Index < MostBosses; ++Index)
		{
			Bosses.push_back(&Carry<FBoss>(Artwork));
		}
	}

	void FBossBars::Follow(const FCockpitFrame& Frame)
	{
		const FBossGauges& Gauges = Frame.Objects.Gauges();
		Show(BossesOf(Gauges), Gauges.Pair(), Frame.Objects.Parameters());
	}

	void FBossBars::Show(const FBossesShown& Shown, const std::optional<std::size_t>& Pair, const FRefinedParameters& Parameters)
	{
		const std::size_t Count = static_cast<std::size_t>(std::ranges::count_if(Shown, &FBossShown::bStands));
		const std::optional<std::size_t> NowPaired = Count == 3 ? Pair : std::nullopt;
		if ((Count != InUse || NowPaired != Paired) && Count != 0)
		{
			// The whole row makes room.
			const auto Stand = [&](std::size_t Index, std::size_t Places, float Place, int32 Size)
			{
				const float Apart = Places == 1 ? 0.0f : Parameters.Float(Parameter::Apart + Places - 2);
				Bosses[Index]->StandAt((Place - 0.5f * static_cast<float>(Places - 1)) * Apart, Size, Shown[Index].bMain, Parameters);
			};
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				// Two that belong together share a half of it, as two of four; the third has the other, as one of two.
				if (NowPaired)
				{
					const bool bPaired = Index == *NowPaired || Index == *NowPaired + 1;
					Stand(Index, bPaired ? 4 : 2, static_cast<float>(bPaired ? Index + *NowPaired : Index / 2), bPaired ? 2 : 1);
					continue;
				}
				Stand(Index, Count, static_cast<float>(Index), std::min(static_cast<int32>(Count), Sizes) - 1);
			}
		}
		InUse = Count;
		Paired = NowPaired;
		for (std::size_t Index = 0; Index < Bosses.size(); ++Index)
		{
			Bosses[Index]->Follow(Shown[Index]);
		}
	}
}
