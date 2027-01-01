#pragma once

#include "Simulation/Interface/ListValue.h"
#include "Simulation/Interface/MenuScreen.h"

#include <optional>

namespace Psypher
{
	/**
	 * A menu whose items each hold a value (Refined), gone over with up and down and changed with left and right, more of them
	 * than it has rows: the list goes round and keeps a row of margin. Its last item sets every value as a new game has it.
	 */
	class PSYPHERCORE_API FListScreen : public FMenuScreen
	{
	public:
		/** The items there are, the one chosen, and the first of those seen. */
		int32 ItemCount() const { return Count; }
		int32 Choice() const { return Chosen; }
		int32 Top() const { return WindowTop; }
		/** Its items show: they go at once as it closes, before its backdrop and its title. */
		bool ListShown() const { return Step() != ScreenStep::Closing; }
		virtual FListValue Value(int32 Place) const = 0;

	protected:
		using FMenuScreen::FMenuScreen;

		/** A list of so many items, the first chosen. */
		void List(int32 InCount);
		/** Round from either end. */
		void Select(int32 Place);
		/** The last is chosen: the one that sets the others. */
		bool AtLast() const { return Chosen == Count - 1; }
		/** An item's line. */
		virtual int32 LineOf(int32 Place) const = 0;
		/** Another number of items while it runs, one of them chosen: the rows that come to have one come in, those left without
		 * go. */
		void Relist(int32 InCount, int32 Place);

		/** A frame of it running: up and down go over it, left and right change the item chosen, confirm takes one that is to be
		 * taken, cancel closes it. False as it closes. */
		bool RunList(FScreenFrame& Frame);
		/** The item chosen taken to either side. */
		virtual void Change(FScreenFrame&, int32) {}
		/** The item chosen does something as it is taken, most lists' last alone; and what it does. */
		virtual bool MayTake() const { return AtLast(); }
		virtual void Take() {}
		/** Cancel goes back to a list this one was opened from, and it runs on. */
		virtual bool GoesBack() { return false; }

		/** The last item's line and help where it sets the others as a new game has them. */
		static constexpr int32 DefaultsLine = 0x28C;
		static constexpr int32 DefaultsHelp = 0x298;

	private:
		int32 Count = 0, Chosen = 0, WindowTop = 0;
	};
}
