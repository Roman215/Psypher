#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/Interface/ItemWidget.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/PlayerPanel.h"

#include <array>

namespace Psypher::Presentation
{
	/**
	 * The player's panel as its simulation plays it: three plates down the screen's right, her figures written on the
	 * first, her stocks, money and keys on the second, her book and difficulty on the third, once they have come in.
	 */
	class FPlayerPanelView
	{
	public:
		PSYPHERCORE_API explicit FPlayerPanelView(const FInterfaceArtwork& Artwork);

		PSYPHERCORE_API void Follow(const FPlayerPanel& Panel, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** The most keys it shows: those of her bag's places that hold them. */
		static constexpr std::size_t MostKeys = 16;

	private:
		struct FPlate
		{
			FWidget* Group = nullptr;
			FSpriteWidget* Picture = nullptr;
			FWidget* Words = nullptr;
			int32 Shown = -1;
		};
		struct FKey
		{
			FItemIcon* Icon = nullptr;
			FTextWidget* Count = nullptr;
		};

		/** Her keys, gathered as it opens. */
		void GatherKeys(const FInterfaceFrame& Frame);
		/** The plates' pictures followed; as they come to rest, each posed as it rests. */
		void FollowPlates(const FPlayerPanel& Panel, const FInterfaceFrame& Frame);
		void Write(const FPlayerPanel& Panel, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		std::array<FPlate, FPlayerPanel::PlateCount> Plates;
		std::array<FTextWidget*, 10> Figures{};
		std::array<FTextWidget*, 6> Purse{};
		std::array<FSpriteWidget*, 7> Signs{};
		FWidget* Keys = nullptr;
		std::array<FKey, MostKeys> KeyRow{};
		std::array<int32, MostKeys> KeyItems{};
		std::size_t KeyCount = 0;
		FTextWidget* BookName = nullptr;
		FTextWidget* Chapter = nullptr;
		FTextWidget* PlaceName = nullptr;
		FTextWidget* Difficulty = nullptr;
		FTextWidget* GameTime = nullptr;
		FTextWidget* BookTime = nullptr;
		uint16 LastStep = 0;
		bool bShown = false;
	};
}
