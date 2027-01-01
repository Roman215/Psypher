#pragma once

#include "Simulation/Interface/DeviceFiles.h"
#include "Simulation/Interface/ListScreen.h"
#include "Simulation/Story/SaveDate.h"

#include <array>
#include <vector>

namespace Psypher
{
	struct FConsoleGames;
	enum class EBackedUp : uint8;

	/**
	 * What there is to do with all of the saved games, among the title's options: those saved on a console are brought in, a copy of
	 * them all is made, and each copy made before is there to go back to. On a device whose folders the player cannot reach they pick
	 * what is brought in, a copy as well, and one is made to be put elsewhere.
	 */
	class PSYPHERCORE_API FSavedGamesScreen final : public FListScreen
	{
	public:
		/** The items before the copies, the last of them only where files go through dialogs. */
		enum EItem : int32 { Import, BackUp, PackUp };

		FSavedGamesScreen();

		FListValue Value(int32) const override { return {}; }
		/** The newest copy's place. */
		int32 FirstBackup() const { return Files != nullptr ? PackUp + 1 : BackUp + 1; }
		int32 Help() const override;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		bool MayTake() const override { return true; }
		void Take() override;

	private:
		/** What there is of a console's games told or asked. */
		void Look(FScreenFrame& Frame, const FConsoleGames& Games);
		void TellBackUp(FScreenFrame& Frame, EBackedUp Made);
		/** A question that has closed: yes was answered. */
		bool Agreed(FScreenFrame& Frame);
		void Tell(FScreenFrame& Frame, int32 Line, std::array<int32, 2> Figures = {});
		/** The copies there are now, the list with them. */
		void Renew(FScreenFrame& Frame);

		/** Null where the player reaches the folders. */
		IDeviceFiles* Files = nullptr;
		std::vector<FSaveDate> Backups;
	};
}
