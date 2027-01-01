#pragma once

#include "Simulation/Interface/ListScreen.h"
#include "Simulation/Interface/PortList.h"

namespace Psypher
{
	/**
	 * The port's own lists among the options, made as the game's settings are. A page that names characters, or goes through the
	 * fixes, opens once a warning has been answered, and cancel goes back from there; a control's key, or its button on the pad, is
	 * changed for the next one struck. A choice is the game's at once.
	 */
	class PSYPHERCORE_API FPortOptionsScreen final : public FListScreen
	{
	public:
		using EKind = FPortList::EPage;

		explicit FPortOptionsScreen(EKind InKind);

		EKind Kind() const { return Page.Page(); }
		const FPortItem& ItemAt(int32 Place) const { return Page.ItemAt(Place); }
		FListValue Value(int32 Place) const override;
		int32 Help() const override;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		void Change(FScreenFrame& Frame, int32 By) override;
		bool MayTake() const override;
		void Take() override;
		bool GoesBack() override;

	private:
		/** The next key or button struck is the chosen control's; one of the other device's that takes or cancels leaves it as it was. */
		void Strike(FScreenFrame& Frame);
		bool Strikes(int32 Place) const;
		/** The choices as they stand are the game's. */
		void Hand(FScreenFrame& Frame) const;
		/** The items there are now, where they are others, one of them chosen. */
		void Renew(int32 Place);
		/** Its items gone, and those of another page coming in once they have. */
		void TurnTo(EKind To);
		void Turn();

		FPortList Page;
		EKind Coming;
	};
}
