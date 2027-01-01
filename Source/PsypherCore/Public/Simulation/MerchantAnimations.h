#pragma once

#include "Foundation/Types.h"

#include <optional>

namespace Psypher
{
	struct FCharacterFields;

	/** The stage's merchants by their looks, and the animation each plays for a request (Cornelius has his own). */
	enum class EMerchantAppearance { Merchant, Ghost, Goblin, Town, Pooka, PookaSecond };
	PSYPHERCORE_API std::optional<EMerchantAppearance> MerchantAppearance(const FCharacterFields& Character);
	PSYPHERCORE_API int32 MerchantAnimationNumber(EMerchantAppearance Appearance, int32 Request, bool Cornelius);
}
