#pragma once

#include "Simulation/GameOptions.h"
#include "Simulation/Interface/ListScreen.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace Psypher
{
	/**
	 * Which button does what (Refined), an action to an item, each changed by left and right to the next button it may have.
	 * It works on a copy, taken over once it is confirmed as the list closes; with two that clash it closes only with
	 * nothing taken.
	 */
	class PSYPHERCORE_API FButtonsScreen final : public FListScreen
	{
	public:
		FButtonsScreen();

		const FButtonCodes& Codes() const { return Wanted; }
		/** The action of an item (the default's: none). */
		std::optional<std::size_t> Action(int32 Place) const;
		FListValue Value(int32 Place) const override;
		int32 Help() const override;

		/** How an action's button clashes with those of the others among some: the number of what is told of it, or none. */
		static std::optional<int32> Clash(const FButtonCodes& Codes, std::span<const std::size_t> Among, std::size_t Action);

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		void Change(FScreenFrame& Frame, int32 By) override;

	private:
		void Choose(FScreenFrame& Frame);
		/** On its way out: what there is to ask first. */
		void Leave(FScreenFrame& Frame);

		FButtonCodes Wanted = DefaultButtons, Given = DefaultButtons;
		std::vector<std::size_t> Actions;
		/** The clash asked about. */
		int32 Clashing = 0;
	};
}
