#pragma once

#include "Simulation/Interface/DeviceFiles.h"
#include "Simulation/Interface/GameMods.h"
#include "Simulation/Interface/ListScreen.h"

#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	/** The player's mods among the title's options, each switched on or off; under them what of the game can be written out for
	 * making one. On a device whose folders they cannot reach they pick a mod to add instead, and one that is taken is deleted. */
	class PSYPHERCORE_API FModsScreen final : public FListScreen
	{
	public:
		FModsScreen();

		FListValue Value(int32 Place) const override;
		int32 Help() const override;
		/** The export an item is (none: it is a mod, tells that there is none, or adds one). */
		std::optional<EExport> ExportAt(int32 Place) const;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		void Change(FScreenFrame& Frame, int32 By) override;
		bool MayTake() const override { return Files != nullptr || ExportAt(Choice()).has_value(); }
		void Take() override;

	private:
		/** The items before the exports, or the one that adds a mod: the mods, or the one that tells there is none where none can be picked. */
		int32 Above() const;
		bool Adds(int32 Place) const { return Files != nullptr && Place == Above(); }
		/** The mods there are now, and all the items by them: how many. */
		int32 Gather(const FScreenFrame& Frame);
		void Tell(FScreenFrame& Frame, int32 Line);

		IGameMods* Mods = nullptr;
		/** Null where the player reaches the folders. */
		IDeviceFiles* Files = nullptr;
		/** Their names, as they are and as they are shown; and which are on. */
		std::vector<std::string> Names;
		std::vector<int32> Lines;
		std::vector<bool> On;
	};
}
