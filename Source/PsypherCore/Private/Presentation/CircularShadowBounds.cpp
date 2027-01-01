#include "Presentation/CircularShadow.h"

#include "Simulation/Sprites/PosedBox.h"

namespace Psypher::Presentation
{
	namespace
	{
		std::optional<std::array<float, 2>> BoxEdges(const Simulation::FSprite& Sprite, float Scale)
		{
			if (const auto Box = Simulation::FindPosedBox(Sprite, 0x201, Simulation::ESpriteSpace::Local))
			{
				const float First = Scale * Box->Corner(0, Simulation::EMultiplyAdd::Rounded)[0];
				const float Last = Scale * Box->Corner(3, Simulation::EMultiplyAdd::Rounded)[0];
				return Last < First ? std::array{Last, First} : std::array{First, Last};
			}
			return std::nullopt;
		}
	}

	std::optional<std::array<float, 2>> FCircularShadowBounds::Update(const Simulation::FSprite& Sprite,
		float HorizontalScale, float Radius, std::optional<FShadowDamageBounds> Damage)
	{
		auto Target = Edges;
		if (const auto Box = BoxEdges(Sprite, HorizontalScale))
		{
			Target = *Box;
		}
		else if (Damage)
		{
			Target = {Damage->Scale * Damage->Left - Damage->Padding, Damage->Scale * Damage->Right + Damage->Padding};
		}
		if (Target[0] == Unset)
		{
			Target[0] = -Radius;
		}
		if (Target[0] != Unset)
		{
			if (Target[1] == Unset)
			{
				Target[1] = Radius;
			}
			if (Edges[0] == Unset)
			{
				Edges = Target;
			}
			else
			{
				for (std::size_t I = 0; I < Edges.size(); ++I)
				{
					Edges[I] = Target[I] * 0.1f + Edges[I] * 0.9f;
				}
			}
		}
		if (Edges[0] == Unset)
		{
			return std::nullopt;
		}
		return Edges;
	}
}
