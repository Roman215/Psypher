#pragma once

#include "Foundation/Types.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** A number that rises from a body that has lost or regained hit points. */
	struct FDamageNumber
	{
		enum class EKind : uint8 { ToFoe, ToPlayer, Healed };
		EKind Kind = EKind::ToFoe;
		int32 Value = 0;
		std::array<float, 2> Place{};
		/** It stays where on the screen it was raised, the ground running away under the player. */
		bool bOnScreen = false;
	};

	/** The numbers raised since the last frame began, for the interface to show. */
	class FDamageNumbers
	{
	public:
		void Raise(const FDamageNumber& Number) { Raised.push_back(Number); }
		void BeginFrame() { Raised.clear(); }
		const std::vector<FDamageNumber>& All() const { return Raised; }

	private:
		std::vector<FDamageNumber> Raised;
	};
}
