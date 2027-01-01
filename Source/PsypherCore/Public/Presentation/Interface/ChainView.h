#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Formats/RefinedParameters.h"
#include "Simulation/Interface/ChainCounter.h"

#include <array>

namespace Psypher::Presentation
{
	/** Her chain as its counter shows it: its plate and its strikes, sliding to their place as it begins and fading as it
	 * runs out. */
	class FChainView
	{
	public:
		PSYPHERCORE_API explicit FChainView(const FInterfaceArtwork& Artwork);

		/** It slides in from the picture's right side, which lies so much farther out on a wider one. */
		PSYPHERCORE_API void Follow(const FChainCounter& Counter, const FRefinedParameters& Parameters, float Beside = 0.0f);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		FWidget Root;
		FWidget& Group;
		FWidget& Count;
		std::array<FSpriteWidget*, 3> Digits{};
		int32 Shown = -1;
	};
}
