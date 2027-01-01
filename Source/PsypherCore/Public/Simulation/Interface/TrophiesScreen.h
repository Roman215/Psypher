#pragma once

#include "Simulation/Interface/ListScreen.h"

#include <optional>

namespace Psypher
{
	/**
	 * The list of the game's trophies, the port's own page among the options: each with when it was earned and, for the one
	 * chosen, what it is for. Left and right go over it by its rows. The last item lets go of all that are earned, once that
	 * has been asked and answered yes.
	 */
	class PSYPHERCORE_API FTrophiesScreen final : public FListScreen
	{
	public:
		explicit FTrophiesScreen(int32 InTrophies);

		/** The trophy chosen (the last item's: none). */
		std::optional<int32> Trophy() const { return AtLast() ? std::nullopt : std::optional(Choice()); }
		FListValue Value(int32 Place) const override;
		int32 Help() const override;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		void Change(FScreenFrame& Frame, int32 By) override;
		void Take() override;

	private:
		int32 Trophies;
	};
}
