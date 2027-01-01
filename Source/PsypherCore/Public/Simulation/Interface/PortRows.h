#pragma once

#include "Simulation/Interface/ListValue.h"

namespace Psypher
{
	struct FPortOptions;

	/** A page of the port's own options, whichever mode's menu shows it: its lines, what each is set to, and the last, which sets
	 * the page as a new game has it. */
	class IPortRows
	{
	public:
		virtual ~IPortRows() = default;

		virtual int32 Title() const = 0;
		virtual int32 Count() const = 0;
		virtual int32 LineOf(int32 Place) const = 0;
		virtual int32 HelpOf(int32 Place) const = 0;
		virtual FListValue Value(int32 Place) const = 0;
		/** To its next value on a side, where it has one there; the page may have other rows then. */
		virtual void Change(int32 Place, int32 Side) = 0;
		virtual void SetBack() = 0;
		/** What it sets, as it stands, is among the options. */
		virtual void Hand(FPortOptions& Into) const = 0;

		bool IsLast(int32 Place) const { return Place == Count() - 1; }
		/** A row does something as it is taken, on most pages the last alone; and it does. */
		virtual bool MayTake(int32 Place) const { return IsLast(Place); }
		virtual void Take(int32) { SetBack(); }
	};
}
