#pragma once

#include "Presentation/Interface/MenuView.h"
#include "Presentation/SceneBalloon.h"
#include "Simulation/Interface/ListScreen.h"

#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/** A menu whose items hold a value, as its simulation plays it: each value beside its item, and a bar for how far down the
	 * list it stands. */
	class FListView final : public FMenuView
	{
	public:
		/** Made as its screen opens; a list may come up out of nothing over some frames. */
		PSYPHERCORE_API FListView(const FInterfaceArtwork& InArtwork, const FListScreen& Screen, const FRefinedParameters& Parameters,
			int32 ListComesIn = 0);

		PSYPHERCORE_API void Follow(const FListScreen& Screen, const FRefinedParameters& Parameters, FFootHelp& Foot);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		/** A row's value as it is written, its bar, and the arrow to its left or its right; and the bar of the list. */
		const FTextWidget& ValueWords(int32 Row) const { return *Values[static_cast<std::size_t>(Row)].Words; }
		const FSpriteWidget& ValueBar(int32 Row) const { return *Values[static_cast<std::size_t>(Row)].Bar; }
		const FSpriteWidget& Arrow(int32 Row, bool bRight) const { return *Values[static_cast<std::size_t>(Row)].Arrows[bRight ? 1 : 0]; }
		bool ValueShown(int32 Row) const { return !Values[static_cast<std::size_t>(Row)].Group->bHidden; }
		const FSpriteWidget& Slider() const { return Bar; }
		bool BalloonShown() const { return BalloonRow.has_value(); }

	private:
		struct FValue
		{
			FWidget* Group = nullptr;
			FSpriteWidget* Bar = nullptr;
			FWidget* Choice = nullptr;
			FTextWidget* Words = nullptr;
			std::array<FSpriteWidget*, 2> Arrows{};
		};
		void Follow(FValue& Told, const FListValue& Value);

		std::vector<FValue> Values;
		FSpriteWidget& Bar;
		/** The speech balloon that shows the colours chosen, its place from its row's, and the row it is on now with them. */
		FSceneBalloonStyle BalloonStyle;
		std::optional<FSceneBalloon> Balloon;
		std::optional<int32> BalloonRow;
		uint8 BalloonTheme = FirstBalloonTheme;
	};
}
