#pragma once

#include "Formats/SpriteAnimation.h"
#include "Presentation/Interface/ButtonLayout.h"
#include "Presentation/Interface/ButtonPictures.h"
#include "Text/GameTables.h"
#include "Text/TextLayout.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher { class FStageSounds; }

namespace Psypher::Presentation
{
	/** An animation file with its picture of the scene's, and what its sprites are heard through (none: unheard). */
	struct FSpriteSheet
	{
		const FSpriteAnimationSet* Sprites = nullptr;
		uint32 Picture = 0;
		const FStageSounds* Sounds = nullptr;
	};

	/** The port's own pictures of the buttons, each with its picture of the scene's: those of the device that is played with
	 * (none: the game's own); and the keyboard's and the pad's, which their lists show whatever is played with. */
	struct FButtonSheets
	{
		struct FSheet
		{
			const FButtonPictures* Buttons = nullptr;
			uint32 Picture = 0;
		};
		FSheet Device, Keys, Pad;
		FPadButtons Buttons;

		/** The number whose picture stands for one the game asks for: on a pad that of the button the player presses for it. */
		PSYPHERCORE_API int32 StandsFor(const FSheet& Sheet, int32 Number) const;
	};

	/** The button that an animation of the interface's sheet shows, by its number, whichever of its three ways (none: -1): the sheets
	 * of both modes have the same. */
	PSYPHERCORE_API int32 ButtonShownBy(int32 Animation);
	/** The animation that shows a button in the way another shows its own (`Like` shows none: as in the texts; the game has none: -1). */
	PSYPHERCORE_API int32 ButtonAnimation(int32 Number, int32 Like);

	/** The number a text names a control's key by, the first or the second it has. */
	constexpr int32 KeyIcon(std::size_t Control, std::size_t Each) { return 120 + static_cast<int32>(Control * FKeyBindings::Each + Each); }

	/** The number a text names the pad's button by that is pressed for one the game asks for. */
	constexpr int32 PadIcon(EPadButton Asked) { return KeyIcon(PadControl::Count, 0) + static_cast<int32>(Asked); }

	/** The pictures the interface's texts hold by number: the pad's buttons, its sticks and arrows, coins, and the signs
	 * of the mixed potions. */
	class FTextIcons
	{
	public:
		struct FIcon
		{
			FSpriteSheet Sheet;
			int32 Animation = -1;
			/** The grade its item is drawn at; -1 for a picture that has none. */
			int32 Grade = -1;
		};

		FTextIcons() = default;
		PSYPHERCORE_API FTextIcons(const FSpriteSheet& Interface, const FSpriteSheet& Items, const FButtonLayout& Layout,
			const FButtonSheets& Buttons);

		std::span<const FIcon> All() const { return Icons; }
		/** Where a font's text places each of them. */
		std::span<const FTextIcon> Places(EGameFont Font) const { return Placed[static_cast<std::size_t>(Font)]; }

	private:
		std::vector<FIcon> Icons;
		std::array<std::vector<FTextIcon>, 3> Placed;
	};
}
