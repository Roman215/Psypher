#include "Presentation/NpcInteractionIndicator.h"

#include <algorithm>

namespace Psypher::Presentation
{
	std::optional<FNpcIndicatorFrame> FNpcInteractionIndicator::Update(bool Enabled, uint16 Action,
		std::array<float,2> Position, const FNpcInteraction& Definition, const FRefinedParameters& Parameters)
	{
		if (!Enabled || Definition.Kind == 6 || Action == 1) { return {}; }
		if (Opacity < Target) { Opacity = std::min(Opacity + 30.f, Target); }
		else if (Opacity > Target) { Opacity = std::max(Opacity - 16.f, Target); }
		Opacity = std::clamp(Opacity, 0.f, 255.f);
		Target = 0;
		if (Opacity <= 0) { return {}; }
		Position[1] -= static_cast<float>(Definition.IndicatorHeight);
		return FNpcIndicatorFrame{Position, {Position[0]+Parameters.Float(6602),Position[1]+Parameters.Float(6603)},
			static_cast<uint8>((Opacity / 255.f) * 255.f)};
	}
}
