#include "Simulation/Effects/LightRing.h"

#include "Presentation/DisplayList.h"
#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr int32 Pieces = 32;
		constexpr std::array<uint8, 3> Light{0xFF, 0xF5, 0xC8};

		/** A band of a ring about a place, from one radius to another and from one strength to another. */
		void QueueBand(Presentation::FDisplayList& List, const Simulation::FSprite& Placed, std::array<float, 2> Place,
			std::array<float, 2> Radii, std::array<uint8, 2> Strengths)
		{
			std::array<Presentation::FShapeVertex, (Pieces + 1) * 2> Vertices;
			float Turned = 0.0f;
			for (std::size_t Spoke = 0; Spoke <= Pieces; ++Spoke)
			{
				const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Turned);
				for (std::size_t Rim = 0; Rim < 2; ++Rim)
				{
					Presentation::FShapeVertex& Vertex = Vertices[Spoke * 2 + Rim];
					Vertex.Position = {Way[0] * Radii[Rim], Way[1] * Radii[Rim], 0.0f};
					Vertex.Colour = {Light[0], Light[1], Light[2], Strengths[Rim]};
				}
				Turned += 6.2831855f / static_cast<float>(Pieces);
			}
			Presentation::FShapeDrawItem Item;
			Item.World.Rows[3][0] = Place[0];
			Item.World.Rows[3][1] = Place[1];
			Item.Kind = static_cast<uint32>(Presentation::EShapeKind::TriangleStrip);
			Item.Blend = 1;
			Item.Vertices = Vertices;
			List.Queue(static_cast<uint32>(Placed.DisplayList), Placed.Priority, 0, Item);
		}
	}

	FLightRing::FLightRing(FStageEffects& Manager, int32 Kind, uint16 Serial, EWay InWay)
		: FStageEffect(Manager, Kind, Serial), Way(InWay)
	{
		Flags |= StageEffectFlags::KeepsSprite;
		Layer = 4;
	}

	void FLightRing::ClassStep(uint16 /*Step*/)
	{
		if (Lasts() <= Sequence.Ages()[0])
		{
			End();
		}
	}

	void FLightRing::DrawShapes(Presentation::FDisplayList& List) const
	{
		const int32 Age = static_cast<int32>(Sequence.Ages()[0]), Last = static_cast<int32>(Lasts());
		float Within = 0.0f, Middle = 0.0f, Outer = 0.0f;
		uint8 Strength = 0;
		if (Way == EWay::Spreading)
		{
			Within = static_cast<float>(Age) * 32.0f;
			Middle = Within + 16.0f;
			Outer = Middle + 16.0f;
			Strength = static_cast<uint8>(std::clamp(0x80 - (Age << 7) / Last, 0, 0xFF));
		}
		else
		{
			Middle = static_cast<float>(Last - Age) * 64.0f;
			Outer = Middle + 64.0f;
			Strength = 0x40;
		}
		QueueBand(List, Sprite(), Place, {Within, Middle}, {0, Strength});
		QueueBand(List, Sprite(), Place, {Middle, Outer}, {Strength, 0});
	}
}
