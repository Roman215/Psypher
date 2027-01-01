#pragma once

#include "Presentation/Interface/ShapeWidget.h"
#include "Simulation/Interface/ManualScreen.h"

#include <array>
#include <map>

namespace Psypher::Presentation
{
	/** The manual as its screen plays it: the page shown and those beside it passing over the dark. */
	class FManualView
	{
	public:
		PSYPHERCORE_API FManualView();

		/** Its pages' pictures, by their numbers, those that are read. */
		PSYPHERCORE_API void Follow(const FManualScreen& Screen, const std::map<int32, uint32>& Pictures);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		void Step() { Root.Step(); }

		/** The page before the one shown, that one and the next. */
		const FPictureWidget& Page(std::size_t Index) const { return *Pages[Index]; }
		const FBoxWidget& Shade() const { return Dark; }

	private:
		FWidget Root;
		FBoxWidget& Dark;
		std::array<FPictureWidget*, 3> Pages{};
		bool bUp = false, bLeaves = false;
	};
}
