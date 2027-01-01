#pragma once

#include "Presentation/DrawTypes.h"
#include "Presentation/RoundStageMarker.h"

namespace Psypher { class FGameFiles; }

namespace Psypher::Presentation
{
	class FDisplayList;

	struct FRoundIconStyle
	{
		std::array<float,2> Scale{1,1};
		FItemColour Tint{255,255,255,255};
		uint32 View = 0, TextureSet = 0;
		int32 Layer = 0;
		std::optional<FScreenMask> Mask;
	};

	/** The pieces every round's map is put together from, as areas of the picture the round's TexIndex selects. */
	struct FRoundMapArtwork
	{
		std::vector<FMapArea> Areas;

		PSYPHERCORE_API static TResult<FRoundMapArtwork> Load(const FGameFiles& Files);
		/** The picture's file; none has another number. */
		PSYPHERCORE_API static TResult<std::string> PicturePath(uint16 TexIndex);
		PSYPHERCORE_API bool Queue(FDisplayList& List, const FRoundStageIcon& Icon, const FRoundIconStyle& Style,
			Simulation::EMultiplyAdd Arithmetic) const;
	};
}
