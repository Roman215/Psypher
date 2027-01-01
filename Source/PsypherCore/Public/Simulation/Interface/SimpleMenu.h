#pragma once

#include "Simulation/Interface/MenuScreen.h"

#include <array>

namespace Psypher
{
	/**
	 * A simple menu the pause menu opens (Refined): a few items in a list, gone over with up and down. An item asks its
	 * question, and answered yes the menu leaves its answer with the pause menu and closes, which closes that too; or it opens
	 * a screen of its own and comes back to the list once that has gone. Cancel or the pause button closes it with no answer.
	 */
	class PSYPHERCORE_API FSimpleMenu final : public FMenuScreen
	{
	public:
		/** The retry (the stage again, or the one she came from); the way back (the world map, or the base); the options (the
		 * game's settings, the buttons, the display's, the manual, then the port's own, the last three of which only the title offers); the system (save, load, the title, the attic);
		 * and the attic's, the options with the title after them. */
		enum class EKind : uint8 { Retry, Home, Options, System, Attic };
		/** The most items one lists. */
		static constexpr std::size_t MostItems = 12;
		/** Its own steps: each item's way, the first's first. */
		static constexpr uint16 FirstWay = 5;
		/** The answers it leaves: the retry's two, the way back's, and the system's: a saved game taken up, the title, the
		 * attic. The last is the archive's, a scene out of it. */
		enum EAnswer : int32 { NoAnswer, StageAgain, StageBefore, WorldMap, Base, LoadedGame, ToTitle, ToAttic, ArchivedScene };

		explicit FSimpleMenu(EKind InKind);

		/** Opened over the pause menu or a stage, which keeps its answer. */
		void OpenFor(int32& InAnswer);

		EKind Kind() const { return Which; }
		int32 Choice() const { return Cursor; }
		int32 Help() const override { return Helps[static_cast<std::size_t>(Cursor)]; }

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		/** An item's question asked, the answer it leaves once it has closed on a yes (a no goes back to the list). */
		void Ask(FScreenFrame& Frame, int32 Message, EAnswer Given, bool bNoFirst = false);
		/** A screen of the options' opened, and the list shown again once it has gone. */
		void OptionsWay(FScreenFrame& Frame, uint16 Place);
		/** The saved games in the dark, to save to or to load from; then it closes itself. */
		void SavesWay(FScreenFrame& Frame, bool bLoads);
		void GoBack();
		void Choose(int32 Index);

		EKind Which;
		/** The first of its kind's items it lists. */
		int32 FirstItem = 0;
		std::array<int32, MostItems> Helps{};
		/** What each of the options does, by its place. */
		std::array<uint16, MostItems> Ways{};
		int32* Answer = nullptr;
	};
}
