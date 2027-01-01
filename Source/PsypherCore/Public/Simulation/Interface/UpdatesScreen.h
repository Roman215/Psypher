#pragma once

#include "Simulation/Interface/ListScreen.h"
#include "Simulation/Interface/UpdateList.h"

namespace Psypher
{
	/** The port's newest version among the title's options. */
	class PSYPHERCORE_API FUpdatesScreen final : public FListScreen
	{
	public:
		FUpdatesScreen();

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
		FUpdateList Page;
	};
}
