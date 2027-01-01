#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	/** The game's artworks, which its whole story told lays on the shelf: one at a time, passed from one to the next behind a
	 * fade, round from either end. Each is read as it is come to. */
	class PSYPHERCORE_API FArtworksScreen final : public FInterfaceScreen
	{
	public:
		static constexpr int32 Count = 33;

		FArtworksScreen() { Open(); }

		/** The picture shown, or come to; and whether it waits for it to be read. */
		int32 Picture() const { return Asked; }
		bool Wants() const { return bWants && !bRead; }
		void BeginShowing() { bRead = true; }
		/** A picture stands over the shelf. */
		bool Shown() const { return bShown; }
		/** Its buttons are told of. */
		bool TellsButtons() const { return Running() || Step() == Turns; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		static constexpr uint16 Turns = 5;

		/** Behind a fade to the picture asked for, or to none; whether that is done. */
		bool Change(FScreenFrame& Frame, bool bTo);

		int32 Asked = 0;
		bool bWants = false, bRead = false, bShown = false;
	};
}
