#pragma once

#include "Presentation/Interface/SpriteWidget.h"

#include <array>

namespace Psypher::Presentation
{
	/** A part that is a number in pictures of digits: its last digit at its place, the others before it. */
	class FNumberWidget final : public FWidget
	{
	public:
		/** The larger digits, and the smaller. */
		static constexpr int32 Large = 220, Small = 221;

		/** As many digits as the number has, or always so many. */
		PSYPHERCORE_API FNumberWidget(const FInterfaceArtwork& Artwork, int32 Picture, int32 InDigits = 0);

		PSYPHERCORE_API void Show(int32 Value);
		/** From each digit to the one after it across. */
		float Across = 25.0f;

	private:
		static constexpr std::size_t MostDigits = 10;

		const int32 Digits;
		std::array<FSpriteWidget*, MostDigits> Places{};
	};
}
