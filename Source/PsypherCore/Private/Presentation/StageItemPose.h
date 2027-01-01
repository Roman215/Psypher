#pragma once

#include "Presentation/Data/ItemIconAnimations.h"
#include "Simulation/RefinedSpriteEvents.h"

#include <algorithm>

namespace Psypher::Presentation
{
	inline bool ChangeItemAnimation(Simulation::FSprite& Sprite, int32 Item, FRefinedSpriteEvents* Events = nullptr)
	{
		const int32 Animation = Item >= 0 && static_cast<std::size_t>(Item) < std::size(ItemIconAnimations)
			? ItemIconAnimations[Item] : -1;
		return Animation != Sprite.Animation && SetRefinedSpritePose(Sprite,Animation,0,Events);
	}

	inline void ApplyItemGrade(Simulation::FSprite& Sprite, int32 Grade)
	{
		auto& Tracks = Sprite.Tracks;
		for (std::size_t I = 4; I < std::min<std::size_t>(Tracks.size(),13); ++I)
		{
			Tracks[I].Flags |= Simulation::SpriteTrackFlags::Hidden;
		}
		const auto Selected = static_cast<std::size_t>(4+Grade);
		if (Selected < Tracks.size()) { Tracks[Selected].Flags &= ~Simulation::SpriteTrackFlags::Hidden; }
	}
}
