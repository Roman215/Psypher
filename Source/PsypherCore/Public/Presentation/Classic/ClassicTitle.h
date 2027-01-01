#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicTitleArt.h"
#include "Simulation/Classic/ClassicFade.h"

#include <optional>
#include <string_view>
#include <vector>

namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	class FDisplayList;
	class FPortMark;

	/** The Classic game's title: its sign, its picture as the music begins, then the menu, a row for each item. Left alone it goes dark,
	 * and the game may show something of itself. */
	class FClassicTitle
	{
	public:
		/** From the top. Going on is there where there is a game to go on with. */
		enum class EItem : uint8 { Continue, NewGame, Load, Modes, Options, Exit };
		static constexpr std::string_view AnimationFile = "TITLE.MBS", PictureFile = "TITLE.FTX";
		static constexpr int32 Music = 2;
		/** The view it is drawn in. */
		static constexpr uint32 View = 0;

		/** What a step of it is to be heard as: a sound (none: 0), and its music begun. */
		struct FHeard
		{
			int32 Sound = 0;
			bool bMusic = false;
		};

		/** The title's own art; and that of the menu's items, those dressed anew, and their words. */
		struct FPens
		{
			FClassicPen Title, Items, Dressed, Written;
		};
		PSYPHERCORE_API explicit FClassicTitle(const FPens& InPens);

		/** `bGoesOn`: there is a game to go on with. */
		PSYPHERCORE_API FHeard Step(const Simulation::FClassicPad& Pad, bool bMusicPlays, bool bGoesOn);
		/** With the port's mark on its picture, where there is one. */
		PSYPHERCORE_API void Draw(FDisplayList& List, FPortMark* Mark);
		/** The menu comes, from its beginning: it stands on an item, or at its top. */
		PSYPHERCORE_API void OpenMenu(bool bGoesOn, EItem StandsOn = EItem::Continue);

		/** The menu is there, or on its way in or out. */
		bool ShowsMenu() const { return bMenu && Phase != EPhase::Taken; }
		/** The menu can be chosen from; the item it stands on. */
		bool CanChoose() const { return Phase == EPhase::Chooses; }
		EItem Chosen() const { return Items[Row]; }
		const std::vector<EItem>& Shown() const { return Items; }
		/** The item taken, once the menu has gone. */
		std::optional<EItem> Taken() const { return Phase == EPhase::Taken ? std::optional(Chosen()) : std::nullopt; }
		/** It was left alone, and all is dark. */
		bool IsLeftAlone() const { return Phase == EPhase::Dark; }

	private:
		enum class EPhase : uint8 { Sign, AsksMusic, Picture, Comes, Chooses, Goes, Taken, Darkens, Dark };

		/** An item's strip with its word, or with that written over it. */
		struct FRow
		{
			Simulation::FSprite Bar;
			std::optional<Simulation::FSprite> Word;
		};

		void Darken();
		/** Every row as it is in a stage of the menu, about the one chosen. */
		void Show(FClassicTitleItem::EStage Stage);

		FPens Pens;
		EPhase Phase = EPhase::Sign;
		std::vector<EItem> Items{EItem::NewGame};
		std::vector<FRow> Rows;
		std::size_t Row = 0;
		/** The steps until it counts as left alone. */
		int32 Waits = 0;
		Simulation::FClassicFade Screen;
		/** The picture; what lies under the menu; and what else its own picture shows: whose the game is, and the dark as an item is taken. */
		Simulation::FSprite Picture, Under, Rest;
		bool bMenu = false;
	};
}
