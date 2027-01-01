#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <vector>

namespace Psypher
{
	/**
	 * The equipment screen: her three places for accessories beside the accessories of her bag. An accessory is put in
	 * the place chosen, two places' accessories change over, or one is taken off; what the cursor is on is worn at once
	 * to show what it gives, and put back when it is let go of.
	 */
	class PSYPHERCORE_API FEquipScreen final : public FInterfaceScreen
	{
	public:
		/** Its own steps: her places gone through, an accessory chosen for one, two places changed over. */
		static constexpr uint16 AtPlaces = 5;
		static constexpr uint16 AtList = 6;
		static constexpr uint16 Changing = 7;

		/** Her place the cursor is on, and the accessory of the list's. */
		int32 Place() const { return Cursor; }
		int32 Row() const { return ListRow; }
		/** The place whose accessory is being chosen or changed over, or -1 before any. */
		int32 Chosen() const { return From; }
		/** Her accessories, by their serials, in her bag's order. */
		const std::vector<uint16>& List() const { return Accessories; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		void ReadPlaces(FScreenFrame& Frame);
		void ReadList(FScreenFrame& Frame);
		void ReadChange(FScreenFrame& Frame);
		/** Up or down read in a column of a length: whether the cursor was to move. */
		static bool MoveCursor(FScreenFrame& Frame, int32& At, int32 Length);
		/** What she wears now, to go back to. */
		void Remember(const FRefinedPlayer& Player);
		void PutBack(FRefinedPlayer& Player) const;
		/** The list's accessory worn in the place chosen, changing over with that place's when it is worn in another. */
		void TryOn(FRefinedPlayer& Player);
		/** The accessories of the place chosen and of the cursor's changed over. */
		void TryChange(FRefinedPlayer& Player);

		static constexpr int32 Places = 3;
		std::vector<uint16> Accessories;
		std::array<uint16, Places> Remembered{};
		int32 Cursor = 0, ListRow = 0, From = -1;
		/** The serials of the accessory worn in the place chosen as it was, and of the one last tried on. */
		uint16 Held = 0, Tried = 0;
	};
}
