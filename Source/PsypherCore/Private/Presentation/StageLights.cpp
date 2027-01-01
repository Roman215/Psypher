#include "Presentation/StageLights.h"

#include "Presentation/ViewDraw.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr uint32 DarknessView = 42;
		constexpr float Cell = 24.0f;
		/** The cells of the grid the original's view shows, and where the grid's corner is drawn. */
		constexpr int32 FirstColumn = 25, LastColumn = 60, FirstRow = 7, LastRow = 26;
		constexpr float CornerX = -1000.0f, CornerY = -392.0f;
		/** The view's middle in the grid, as the lights are placed in it. */
		constexpr float MiddleX = static_cast<float>(FStageLights::Columns / 2) * Cell,
			MiddleY = static_cast<float>(FStageLights::Rows / 2) * Cell;

		/** The parameters of the curve the picture is drawn through (STAGE.T_COLOR_*): six colours, then the channels it
		 * acts on and its strength. */
		constexpr std::size_t FirstTone = 0x15FF, FirstToneChannel = 0x1617, ToneStrength = 0x161A;

		FToneCurves Contrast(const FRefinedParameters& Parameters)
		{
			FToneCurves Curves{};
			std::size_t Index = FirstTone;
			for (std::array<uint8, 4>& Point : Curves[0].Points)
			{
				for (uint8& Channel : Point)
				{
					Channel = static_cast<uint8>(std::clamp(Parameters.Int(Index++), 0, 255));
				}
			}
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				if (0 < Parameters.Int(FirstToneChannel + Channel))
				{
					Curves[0].Channels |= static_cast<uint8>(1u << Channel);
				}
			}
			Curves[0].Strength = Parameters.Float(ToneStrength);
			return Curves;
		}
	}

	std::vector<FStageLight> FStageLights::LightsOf(const FRefinedObjects& Objects)
	{
		std::vector<FStageLight> Lights;
		for (const FRefinedObject* Object : Objects.Objects())
		{
			for (const FStageLight& Light : Object->StageLights())
			{
				Lights.push_back(Light);
			}
		}
		constexpr float HitRadius = 150.0f, ItemRadius = 200.0f, PhozonRadius = 100.0f, NoFloor = 100000.0f;
		constexpr FColour White{255, 255, 255, 0}, Blue{0, 0, 255, 0};
		for (const FStageEffects* Effects : {&Objects.Effects(), &Objects.HitEffects()})
		{
			for (const std::shared_ptr<FStageEffect>& Effect : Effects->All())
			{
				const bool bHit = Effect->Kind() == StageEffectKind::Hit;
				if (!Effect->Ended() && (Effect->Flags & StageEffectFlags::Hidden) == 0
					&& (bHit || Effect->Kind() == StageEffectKind::ItemGet))
				{
					Lights.push_back({Effect->Place, bHit ? HitRadius : ItemRadius, NoFloor, White});
				}
			}
		}
		for (const FPhozon* Phozon : Objects.Phozons().Live())
		{
			if (static_cast<uint8>(static_cast<int32>(Phozon->Alpha * 255.0f)) != 0)
			{
				Lights.push_back({Phozon->Place, PhozonRadius, NoFloor, Blue});
			}
		}
		return Lights;
	}

	void FStageLights::Draw(FDisplayList& List, const FRefinedObjects& Objects) const
	{
		List.Queue(DarknessView, 0, 0, FScreenPassItem{FScreenPassItem::EPass::Take, {}});
		List.Queue(DarknessView, 0, 0, FScreenPassItem{FScreenPassItem::EPass::GiveBack, Contrast(Objects.Parameters())});
		const int32 Beside = static_cast<int32>(std::ceil((List.Screen.Across(400.0f) - 400.0f) / Cell));
		const int32 First = std::max(FirstColumn - Beside, 0), Last = std::min(LastColumn + Beside, Columns - 1);
		std::vector<FShapeVertex> Strip(static_cast<std::size_t>((Last - First + 1) * 2));
		for (int32 Row = FirstRow; Row <= LastRow; ++Row)
		{
			const std::size_t Odd = static_cast<std::size_t>(Row & 1);
			for (int32 Column = First; Column <= Last; ++Column)
			{
				const std::size_t Pair = static_cast<std::size_t>(Column - First) * 2;
				const float X = static_cast<float>(Column) * Cell + CornerX;
				const auto Vertex = [&](int32 Line) -> FShapeVertex
				{
					return {{X, static_cast<float>(Line) * Cell + CornerY, 0.0f}, At(Column, Line), {}};
				};
				Strip[Pair + (Odd ^ 1u)] = Vertex(Row);
				Strip[Pair + Odd] = Vertex(Row + 1);
			}
			FShapeDrawItem Band;
			Band.Kind = static_cast<uint32>(EShapeKind::TriangleStrip);
			Band.Flags = ShapeDrawFlags::Bilinear;
			Band.Vertices = Strip;
			List.Queue(DarknessView, 0, 0, Band);
		}
	}

	void FStageLights::Step(const FDisplayList& List, uint32 View, const FRefinedObjects& Objects,
		std::span<const FStageLight> Lights)
	{
		for (FColour& Colour : Grid)
		{
			constexpr int32 Fades = 20, MostDark = 250;
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				Colour[Channel] = static_cast<uint8>(std::max(0, Colour[Channel] - Fades));
			}
			Colour[3] = static_cast<uint8>(std::min(MostDark, Colour[3] + (Colour[3] < 32 ? 2 : 10)));
		}
		const Simulation::FMatrix44& From = List.Settings[View].Pixels;
		const Simulation::FMatrix44 To = Simulation::Invert(List.Settings[DarknessView].Pixels);
		for (const FStageLight& Light : Lights)
		{
			const float X = Objects.NearerTheView(Light.Place[0]);
			const auto Seen = [&](float Y) { return ConvertViewPoint({X, Y}, From, To, Simulation::EMultiplyAdd::Rounded); };
			const std::array<float, 2> Place = Seen(Light.Place[1]);
			const float Floor = Seen(Light.FloorHeight)[1];
			constexpr float ShrinksOver = 0.25f;
			const float Radius = Light.bOnFloor ? Light.Radius - std::fabs(Place[1] - Floor) * ShrinksOver : Light.Radius;
			if (!Light.bOnFloor || 0.0f <= Radius)
			{
				Shine(Place, Floor, Radius, Light);
			}
		}
		const std::array<FColour, static_cast<std::size_t>(Columns* Rows)> Before = Grid;
		for (int32 Row = 1; Row < Rows - 1; ++Row)
		{
			for (int32 Column = 1; Column < Columns - 1; ++Column)
			{
				const std::size_t Index = static_cast<std::size_t>(Row * Columns + Column);
				for (std::size_t Channel = 0; Channel < 4; ++Channel)
				{
					Grid[Index][Channel] = static_cast<uint8>((Before[Index][Channel] + Before[Index - 1][Channel]
						+ Before[Index + 1][Channel] + Before[Index - static_cast<std::size_t>(Columns)][Channel]
						+ Before[Index + static_cast<std::size_t>(Columns)][Channel]) / 5);
				}
			}
		}
	}

	void FStageLights::Shine(std::array<float, 2> Place, float Floor, float Radius, const FStageLight& Light)
	{
		const float FloorY = MiddleY + Floor;
		const float X = MiddleX + Place[0], Y = Light.bOnFloor ? FloorY : MiddleY + Place[1];
		const int32 Reach = static_cast<int32>(Radius / Cell * 0.5f), Tall = Light.bOnFloor ? Reach / 2 : Reach;
		const int32 Column = static_cast<int32>(X / Cell), Row = static_cast<int32>(Y / Cell);
		const float Alpha = static_cast<float>(Light.Colour[3]) * 0.003921569f;
		for (int32 Across = std::max(0, Column - 1 - Reach); Across <= std::min(Columns - 1, Column + 1 + Reach); ++Across)
		{
			const float FromX = static_cast<float>(Across) * Cell - X;
			for (int32 Down = std::max(0, Row - 1 - Tall); Down <= std::min(Rows - 1, Row + 1 + Tall); ++Down)
			{
				// Below the floor it falls off faster, and so does a light along the floor above it.
				float Level = static_cast<float>(Down) * Cell;
				const float Stretch = (Level - FloorY) * 2.5f;
				if (FloorY < Level)
				{
					Level += Stretch;
				}
				else if (Light.bOnFloor)
				{
					Level -= Stretch;
				}
				const float Distance = std::sqrt(FromX * FromX + (Level - Y) * (Level - Y)) / Radius;
				const float Dark = Distance + Distance;
				const float Share = 1.0f - (0.0f <= Dark ? std::min(1.0f, Dark) : 0.0f);
				const float Rest = 1.0f - Share;
				FColour& Colour = Grid[static_cast<std::size_t>(Down * Columns + Across)];
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					Colour[Channel] = static_cast<uint8>(static_cast<int32>(Rest * static_cast<float>(Colour[Channel])
						+ Alpha * Share * static_cast<float>(Light.Colour[Channel])));
				}
				Colour[3] = static_cast<uint8>(static_cast<int32>(Rest * static_cast<float>(Colour[3])
					+ Share * static_cast<float>(Light.Colour[3])));
			}
		}
	}
}
