#pragma once

#include "Simulation/Interface/ChoiceDialog.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <memory>

namespace Psypher
{
	class FStoryArchive;

	/**
	 * The archive of the story as it is gone over (Refined): a cursor moves about its table, a scene that is open is taken, it is
	 * asked whether it is to be seen alone or on to the end, and once more whether it is to be played at all; then the screen
	 * stays dark for whoever plays it. The staff roll goes by over the archive itself.
	 */
	class PSYPHERCORE_API FArchiveScreen final : public FInterfaceScreen
	{
	public:
		/** Where it was gone to from: each keeps the dark behind which it opens its own way. */
		enum class EFrom : uint8 { Attic, Menu };

		/** Opened as it is made: for the first time, or once more after a scene that was played out of it. */
		FArchiveScreen(FStoryArchive& InStory, EFrom InFrom, bool bInBack);

		const FStoryArchive& Story() const { return Table; }
		/** It covers what it was opened from. */
		bool Shown() const { return bShown; }
		/** How the scene is to be played, while that is asked (none: null). */
		const FChoiceDialog* How() const { return Choice.get(); }
		/** The staff roll is to go by, until it is told that it has. */
		bool Rolls() const { return Step() == StaffRollGoes; }
		void EndRoll() { bRolled = true; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		static constexpr uint16 StaffRollGoes = 5;
		/** Its steps while it runs. */
		enum EStep : uint16 { Comes, Goes, Chooses, AsksHow, AsksWhether, Decides };

		void Choose(FScreenFrame& Frame);
		/** A move of the cursor or the view, which goes further at once the longer it is held. */
		template <typename FMove>
		void Move(FScreenFrame& Frame, int32 Times, FMove&& Moves);

		FStoryArchive& Table;
		EFrom From;
		bool bBack, bShown = false, bRolled = false;
		/** The moves made while a button is held, and the frames until it counts as let go. */
		int32 HeldMoves = 0, HeldFor = 0;
		std::unique_ptr<FChoiceDialog> Choice;
	};
}
