#pragma once

#include "Simulation/Interface/ListScreen.h"
#include "Simulation/Interface/WindowList.h"

namespace Psypher
{
	/** The game's language and window among the options, as the game's settings are. */
	class PSYPHERCORE_API FWindowScreen final : public FListScreen
	{
	public:
		using EItem = FWindowList::EItem;

		FWindowScreen();

		EItem ItemAt(int32 Place) const { return Page.ItemAt(Place); }
		const FWindowShape& Shape() const { return Page.Shape(); }
		FListValue Value(int32 Place) const override { return Page.Value(Place); }
		int32 Help() const override;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		void Change(FScreenFrame& Frame, int32 By) override;
		bool MayTake() const override { return Page.MayTake(Choice()); }
		void Take() override { Page.Take(Choice()); }

	private:
		FWindowList Page;
	};
}
