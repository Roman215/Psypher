#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"

#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace Psypher
{
	struct FInventoryItem;
}

namespace Psypher::Presentation
{
	/** What a line of the game's leaves open: a name, a count or a measure. */
	using FLineFilling = std::variant<std::string_view, int32, float>;

	/** A line with its openings (%s, %d, %g, with the places each takes at least) filled in their order, each by the next of its
	 * own kind, since a language may turn a name and a number about; one left without a filling stays empty. */
	PSYPHERCORE_API std::string FillLine(std::string_view Line, std::span<const FLineFilling> Fillings);

	/** A line that names buttons and what each does, less one of them. */
	PSYPHERCORE_API std::string WithoutButton(std::string_view Line, std::string_view Button);

	/** A number with spaces before it, to take so many places at least. */
	std::string PaddedNumber(int32 Number, std::size_t Places);

	/** An accessory's bonus of a kind told with its value; a kind that is none, empty. */
	std::string BonusLine(int32 Kind, float Value, const FInterfaceArtwork& Artwork);

	/** An item as the help at the picture's foot tells it. */
	struct FItemDescription
	{
		std::string Text;
		/** An accessory's resistance. */
		std::optional<float> Resistance;
		/** A material's or a potion's grade, and how far its points bring it to the next. */
		std::optional<int32> Grade;
		float Progress = 0.0f;
	};

	PSYPHERCORE_API FItemDescription DescribeItem(const FInventoryItem& Record, const FInterfaceArtwork& Artwork);
}
