#include "Simulation/Sprites/PosedBox.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		std::optional<FPosedBox> FindBox(const FSprite& Sprite, std::optional<uint32> Kind, ESpriteSpace Space, uint32 Occurrence)
		{
			const auto Count = std::min<std::size_t>(Sprite.BoxesUsed, Sprite.Boxes.size());
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const auto& Box = Sprite.Boxes[Index];
				if ((!Kind || Box.Box.Kind == *Kind) && Box.Track < Sprite.Tracks.size())
				{
					if (Occurrence == 0)
					{
						const auto& Track = Sprite.Tracks[Box.Track];
						return FPosedBox{Box, Space == ESpriteSpace::World ? Track.World : Track.Local};
					}
					--Occurrence;
				}
			}
			return std::nullopt;
		}
	}

	std::optional<FPosedBox> FindPosedBox(const FSprite& Sprite, uint32 Kind, ESpriteSpace Space, uint32 Occurrence)
	{
		return FindBox(Sprite, Kind, Space, Occurrence);
	}

	std::optional<FPosedBox> FindPosedBox(const FSprite& Sprite, ESpriteSpace Space, uint32 Occurrence)
	{
		return FindBox(Sprite, std::nullopt, Space, Occurrence);
	}

	std::array<float, 2> FPosedBox::Corner(std::size_t Index, EMultiplyAdd Arithmetic) const
	{
		const auto [X, Y] = Box.Corners[Index];
		const auto& M = Matrix.Rows;
		return {MultiplyAdd(X, M[0][0], Y * M[1][0], Arithmetic) + M[3][0],
			MultiplyAdd(X, M[0][1], Y * M[1][1], Arithmetic) + M[3][1]};
	}
}
