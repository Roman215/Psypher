#include "Games/ButtonPages.h"

#include "Games/SceneResources.h"
#include "Simulation/PortOptions.h"

namespace Psypher
{
	namespace
	{
		/** The button of the game's own sheet that the port's move as. */
		constexpr int32 CircleAnimation = 6;
	}

	void FButtonsShown::Follow(const FPortOptions& Port, EButtonStyle PlayedWith)
	{
		Style = Port.ButtonStyle.value_or(PlayedWith);
		if (Style != EButtonStyle::Keyboard) { OfPad = Style; }
		Keys = Port.Keys;
		PadButtons = Port.PadButtons;
	}

	Presentation::FButtonSheets::FSheet FButtonPages::OfPad(EButtonStyle Style, const FSpriteAnimationSet& Sheet, FScenePictures& Pictures)
	{
		using namespace Presentation;
		constexpr std::array Names{"a PlayStation pad's buttons", "an Xbox pad's buttons", "a Nintendo pad's buttons"};
		const std::size_t Which = static_cast<std::size_t>(Style);
		auto& [Buttons, Page] = Pads[Which];
		if (!Buttons)
		{
			Buttons = std::make_unique<FButtonPictures>(DrawPadButtons(Style, Sheet, CircleAnimation));
			Page = Pictures.Put(Names[Which], {Buttons->Page});
		}
		return {Buttons.get(), Page};
	}

	Presentation::FButtonSheets FButtonPages::Of(const FButtonsShown& Shown, const FSpriteAnimationSet& Sheet, FScenePictures& Pictures)
	{
		using namespace Presentation;
		if (Drawn.empty() || KeysDrawn != Shown.Keys)
		{
			KeysDrawn = Shown.Keys;
			// Those before are still shown by texts not yet laid out anew.
			Drawn.push_back(std::make_unique<FButtonPictures>(DrawKeys(Shown.Keys, Sheet, CircleAnimation)));
			KeyPage = Pictures.Put("the keyboard's keys", {Drawn.back()->Page});
		}
		FButtonSheets Sheets{.Keys = {Drawn.back().get(), KeyPage}, .Pad = OfPad(Shown.OfPad, Sheet, Pictures), .Buttons = Shown.PadButtons};
		Sheets.Device = Shown.Style == EButtonStyle::Keyboard ? Sheets.Keys : Sheets.Pad;
		return Sheets;
	}
}
