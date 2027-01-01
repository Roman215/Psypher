#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <cstddef>
#include <optional>

namespace Psypher
{
	class FStageExits;

	/**
	 * The round's map to travel by: a cursor on the stages whose check points she knows, from the one she stands on, moved
	 * by their places on the map; taken at another stage's check point, she goes there.
	 */
	class PSYPHERCORE_API FCheckPointScreen final : public FInterfaceScreen
	{
	public:
		/** The stage she stands on and the one the cursor is at, by their places among the round's. */
		std::size_t Here() const { return From; }
		std::size_t Cursor() const { return At; }
		/** Up: from its running until it has closed. */
		bool Up() const { return Step() == ScreenStep::Running || Step() == ScreenStep::Closing; }
		/** The cursor has stood at a check point that may be taken, since it opened: its buttons are named from then on. */
		bool Offered() const { return bOffered; }
		/** The check point taken, by its index, once it has closed; none when sent away. */
		std::optional<uint16> Chosen() const { return Taken; }

		/** The stage the cursor goes to from one, by a direction on the map: of those with a check point she knows and
		 * not behind it, the nearest, those straight ahead weighed lighter and those aside heavier. */
		static std::optional<std::size_t> Toward(const FStageExits& Exits, std::size_t Stage, int32 Across, int32 Down);

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		std::size_t From = 0, At = 0;
		std::optional<uint16> Taken;
		bool bOffered = false;
	};
}
