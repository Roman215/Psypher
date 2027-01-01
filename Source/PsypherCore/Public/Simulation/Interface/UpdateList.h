#pragma once

#include "Simulation/Interface/PortRows.h"

namespace Psypher
{
	class IGameUpdates;

	/** The port's newest version among its options: what is known of it, asked for as that row is taken, or its page opened once it is a
	 * newer one; and whether it is asked for each time the game starts. */
	class PSYPHERCORE_API FUpdateList final : public IPortRows
	{
	public:
		/** What a menu calls the page, its help the line after: a newer version is told of there already. */
		static int32 NameOf(const IGameUpdates& Updates);

		/** The versions outlast it. */
		void Read(IGameUpdates& InUpdates, const FPortOptions& Options);

		int32 Title() const override;
		int32 Count() const override { return RowCount; }
		int32 LineOf(int32 Place) const override;
		int32 HelpOf(int32 Place) const override;
		FListValue Value(int32 Place) const override;
		void Change(int32 Place, int32 Side) override;
		void SetBack() override;
		void Hand(FPortOptions& Into) const override;
		bool MayTake(int32 Place) const override { return Place == Newest || IsLast(Place); }
		void Take(int32 Place) override;

	private:
		enum : int32 { Newest, AtStart, Defaults, RowCount };

		IGameUpdates* Updates = nullptr;
		bool bAtStart = true;
	};
}
