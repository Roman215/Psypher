#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextPanels.h"
#include "Presentation/Interface/TextWidget.h"

#include <vector>

namespace Psypher
{
	class FChoiceDialog;
}

namespace Psypher::Presentation
{
	/** Lines to choose from as their dialog plays them: its backdrop, and the list about its middle, which fades in and out. */
	class FChoiceView
	{
	public:
		PSYPHERCORE_API FChoiceView(const FInterfaceArtwork& InArtwork, const FChoiceDialog& Dialog, const FRefinedParameters& Parameters);

		/** The dialog followed; while it runs, the line under the cursor told of at the foot. */
		PSYPHERCORE_API void Follow(const FChoiceDialog& Dialog, const FRefinedParameters& Parameters, FFootHelp& Foot);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

		const FWidget& List() const { return Rows; }
		const FTextWidget& Words(std::size_t Index) const { return *Entries[Index].Words; }

	private:
		struct FEntry
		{
			FSpriteWidget* Plate = nullptr;
			FTextWidget* Words = nullptr;
		};

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Backdrop;
		FWidget& Rows;
		std::vector<FEntry> Entries;
		bool bUp = false, bGoes = false;
	};
}
