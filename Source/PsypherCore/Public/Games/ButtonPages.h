#pragma once

#include "Input/ButtonStyle.h"
#include "Input/KeyBindings.h"
#include "Presentation/Interface/TextIcons.h"

#include <array>
#include <memory>
#include <utility>
#include <vector>

namespace Psypher
{
	struct FScenePictures;

	struct FPortOptions;

	/** The buttons a game shows: whose they are, whose the pad's list shows, and how the player has given them. */
	struct FButtonsShown
	{
		EButtonStyle Style = EButtonStyle::PlayStation, OfPad = EButtonStyle::PlayStation;
		FKeyBindings Keys;
		FPadButtons PadButtons;

		/** By the options, or else the device that is played with now; the list's are the last pad's. */
		void Follow(const FPortOptions& Port, EButtonStyle PlayedWith);
		bool operator==(const FButtonsShown&) const = default;
	};

	/** The port's own pictures of the buttons as a game shows them, drawn as they are first asked for: the pads' by family, and the
	 * keyboard's anew for each set of keys. */
	class FButtonPages
	{
	public:
		/** Those shown; `Sheet` is the game's own, whose buttons they move as, and `Pictures` the scene's, among which their pages
		 * lie. */
		Presentation::FButtonSheets Of(const FButtonsShown& Shown, const FSpriteAnimationSet& Sheet, FScenePictures& Pictures);

	private:
		Presentation::FButtonSheets::FSheet OfPad(EButtonStyle Style, const FSpriteAnimationSet& Sheet, FScenePictures& Pictures);

		std::array<std::pair<std::unique_ptr<Presentation::FButtonPictures>, uint32>, static_cast<std::size_t>(EButtonStyle::Count)> Pads;
		std::vector<std::unique_ptr<Presentation::FButtonPictures>> Drawn;
		FKeyBindings KeysDrawn;
		uint32 KeyPage = 0;
	};
}
