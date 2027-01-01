#include "Simulation/Props/StageGrowth.h"

#include "Formats/ItemTree.h"
#include "Simulation/Props/HiddenItem.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageFloors.h"

#include "../Combat/CombatRandom.h"

#include <cmath>
#include <numeric>
#include <optional>
#include <utility>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t Kinds = FMandragora::Variants;
		/** The stage level each kind starts to grow at, in the first story's first telling. */
		constexpr int32 FirstLevels[Kinds] = {7, 2, 2, 3, 5};
		/** The record of a stage outside the story's rounds, which grows nothing hidden. */
		constexpr std::size_t OutsideRecord = 1;

		/** A floor's height at a place across it. */
		float HeightOn(const FFloorFields& Floor, float X)
		{
			const float Width = Floor.Point1[0] - Floor.Point0[0];
			return std::fabs(Width) < 1.1920929e-07f ? 100000.0f
				: Floor.Point0[1] + ((X - Floor.Point0[0]) / Width) * (Floor.Point1[1] - Floor.Point0[1]);
		}

		/** The stage's kinds put in another order, as the C library's draws shuffle them. */
		void Shuffle(std::array<int32, Kinds>& Order, Simulation::FLibraryRand& Library)
		{
			constexpr uint32 Widest = 0x3FFFFFFF;
			for (uint32 Count = 2; Count <= Order.size(); ++Count)
			{
				uint32 Drawn;
				do
				{
					do
					{
						Drawn = Library.Next();
					}
					while (Widest < Drawn);
				}
				while (Widest / Count <= Drawn / Count && Widest % Count != Count - 1);
				std::swap(Order[Count - 1], Order[Drawn % Count]);
			}
		}

		/** A place drawn well within the stage's bounds, on the floor below it, clear of the floor's ends; three tries. */
		std::optional<std::array<float, 2>> DrawPlace(FRefinedObjects& Objects)
		{
			constexpr float Within = 300.0f, Clear = 40.0f;
			constexpr int32 Tries = 3;
			const FStageCameraLayout& Stage = Objects.Stage();
			for (int32 Try = 0; Try < Tries; ++Try)
			{
				float X = Combat::RandomBetween(Objects.Random(), Stage.Bounds.Left + Within, Stage.Bounds.Right - Within);
				const float Y = Combat::RandomBetween(Objects.Random(), Stage.Bounds.Top + Within,
					Stage.Bounds.Bottom - Within);
				FStageFloorContact Contact;
				const float Height = Stage.Floors->HeightAt(X, Y, {}, &Contact);
				if (!Contact.LinkedFloor)
				{
					continue;
				}
				const FFloorFields& Floor = Stage.Floors->LinkedFloors()[*Contact.LinkedFloor].Fields;
				const float Left = std::fabs(X - Floor.Point0[0]), Right = std::fabs(X - Floor.Point1[0]);
				if (Left + Right < Clear * 2.0f)
				{
					continue;
				}
				if (Clear <= Left && Clear <= Right)
				{
					return std::array<float, 2>{X, Height};
				}
				X = Right <= Left ? Floor.Point1[0] - Clear : Floor.Point0[0] + Clear;
				return std::array<float, 2>{X, HeightOn(Floor, X)};
			}
			return std::nullopt;
		}

		/** One thing hidden in the ground of a floor drawn from all, anywhere across it but near the stage's ends. */
		void HideOne(FRefinedObjects& Objects, const FSpriteAnimationSet& OnMemory)
		{
			constexpr float Within = 200.0f;
			const FStageCameraLayout& Stage = Objects.Stage();
			const std::span<const FLinkedStageFloor> Floors = Stage.Floors->LinkedFloors();
			if (Floors.empty())
			{
				return;
			}
			// The floors that let a body through come first among those drawn from, then the solid ones.
			const std::size_t Solid = static_cast<std::size_t>(std::ranges::count_if(Floors,
				[](const FLinkedStageFloor& Floor) { return (Floor.Fields.Flags & 3) == 0; }));
			const std::size_t Drawn = static_cast<std::size_t>(Combat::RandomBelow(Objects.Random(),
				static_cast<int32>(Floors.size())));
			const FFloorFields& Floor = Floors[(Solid + Drawn) % Floors.size()].Fields;
			float X = Combat::RandomBetween(Objects.Random(), Floor.Point0[0], Floor.Point1[0]);
			if (!Stage.Loop)
			{
				X = std::min(X, Stage.Bounds.Right - Within);
				X = std::max(X, Stage.Bounds.Left + Within);
			}
			auto Fresh = std::make_unique<FHiddenItem>(OnMemory, Objects.Parameters(), Objects.Random(), 0);
			FHiddenItem& Hidden = *Fresh;
			Objects.Adopt(std::move(Fresh));
			Hidden.Prepare(0, Objects.Settings.Difficulty);
			Hidden.Body.Motion.Position = {X, HeightOn(Floor, X)};
			Hidden.Body.Motion.Previous = Hidden.Body.Motion.Position;
		}
	}

	void GrowStage(FRefinedObjects& Objects, const FMapStageFields& Map,
		std::span<const std::array<FMandraDraw, 5>> Records, int32 Character)
	{
		constexpr int32 Rounds = 8;
		const FCombatSettings& Settings = Objects.Settings;
		const FSpriteAnimationSet* OnMemory = Objects.ItemAnimations();
		std::size_t Record = Map.MandraIndex;
		if (Record == 0)
		{
			Record = 1 <= Settings.Round && Settings.Round <= Rounds ? static_cast<std::size_t>(Settings.Round) + 1
				: OutsideRecord;
		}
		if (OnMemory == nullptr || !Objects.Stage().Floors || Records.size() <= Record)
		{
			return;
		}
		const bool bByLevel = Character == 0 && !Settings.bSecondGame;
		const auto Grows = [&Settings, bByLevel](int32 Kind)
		{
			return !bByLevel || FirstLevels[static_cast<std::size_t>(Kind)] <= Settings.StageLevel;
		};
		std::array<int32, Kinds> Order;
		std::iota(Order.begin(), Order.end(), 0);
		for (std::size_t Index = 0; Index < Kinds; ++Index)
		{
			const FMandraDraw& Draw = Records[Record][Index];
			int32 Count = Draw.Base;
			for (int32 Try = 0; Try < Draw.Tries; ++Try)
			{
				Count += Objects.Random().Next() % 100 < Draw.Chance ? 1 : 0;
			}
			if (Count == 0)
			{
				continue;
			}
			// A kind not yet to grow gives its place to the first of the others, shuffled, that is.
			int32 Kind = static_cast<int32>(Index);
			if (!Grows(Kind))
			{
				Shuffle(Order, Objects.LibraryRandom());
				const auto Other = std::ranges::find_if(Order, Grows);
				if (Other == Order.end())
				{
					break;
				}
				Kind = *Other;
			}
			for (; 0 < Count; --Count)
			{
				if (const auto Place = DrawPlace(Objects))
				{
					auto Fresh = std::make_unique<FMandragora>(*OnMemory, Objects.Parameters(), Objects.Random(),
						Kind);
					FMandragora& Grown = *Fresh;
					Objects.Adopt(std::move(Fresh));
					Grown.Enter(*Place, {0.0f, 0.0f});
				}
			}
		}
		if (Record != OutsideRecord && Settings.Round != 0)
		{
			HideOne(Objects, *OnMemory);
		}
	}
}
