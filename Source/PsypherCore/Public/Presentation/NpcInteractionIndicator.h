#pragma once

#include "Formats/RefinedParameters.h"
#include "Games/RefinedSpriteResource.h"

#include <array>

namespace Psypher::Presentation
{
	struct FNpcIndicatorFrame
	{
		std::array<float,2> SpritePosition, ButtonPosition;
		uint8 Alpha;
		static constexpr int32 Animation = 319, View = 46, ButtonLayer = 4;
		static constexpr std::string_view ButtonText = "@#(0)";
	};

	/** The NPC's post-draw indicator. A gated pass retains the pending target. */
	class PSYPHERCORE_API FNpcInteractionIndicator
	{
	public:
		void Highlight() { Target = 255; }
		std::optional<FNpcIndicatorFrame> Update(bool Enabled, uint16 Action, std::array<float,2> Position,
			const FNpcInteraction& Definition, const FRefinedParameters& Parameters);
		float Opacity = 0, Target = 0;
	};
}
