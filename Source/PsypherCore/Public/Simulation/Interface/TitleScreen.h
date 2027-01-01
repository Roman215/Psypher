#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <optional>
#include <vector>

namespace Psypher
{
	class ISavePlaces;

	/** What the title's menu holds, from the top. */
	enum class ETitleItem : uint8
	{
		/** One of the games saved last gone on with, in the book it was saved in: only while there is one. */
		Continue,
		NewGame,
		/** A new story that keeps what a cleared game has found: only while one is saved. */
		NewFromCleared,
		Load,
		Classic,
		Options,
		Exit,
	};

	/**
	 * The title: its picture comes up, stands until a button is pressed, and the menu stands before it. Left alone, it gives
	 * way to the scenes that show the game. A game is loaded, and a cleared one chosen, on the saves' screen over it.
	 */
	class PSYPHERCORE_API FTitleScreen final : public FInterfaceScreen
	{
	public:
		/** The title's own animations: its picture as it comes, as it stands and behind the menu; the logo over the menu, and
		 * as it goes; then the menu's items, each with so many, by what the item does and by how many items there are. */
		static constexpr int32 Comes = 0x1E;
		static constexpr int32 Stands = 0x1F;
		static constexpr int32 Behind = 0x20;
		static constexpr int32 Logo = 0x21;
		static constexpr int32 LogoGoes = 0x22;
		static constexpr int32 FirstItem = 0x23;
		static constexpr int32 OfEachItem = 12;
		static constexpr int32 OfEachStage = 4;
		static constexpr int32 WithAll = 3;
		/** What an item does: it rests, or it has been taken. */
		static constexpr int32 Resting = 1;
		static constexpr int32 Taken = 2;
		/** The frames the menu is left alone before the game is shown. */
		static constexpr int32 LeftAlone = 720;

		/** Its choices made over the saved games, which outlast it. */
		FTitleScreen(ISavePlaces& InPlaces, const FSpriteAnimationSet* Sprites);

		/** The logo's animation, or -1. */
		int32 LogoPicture() const { return LogoShown; }
		/** The menu's items while it stands, the one chosen, and whether that is taken. */
		const std::vector<ETitleItem>& Items() const { return Menu; }
		std::size_t Choice() const { return Chosen; }
		bool IsTaken() const { return bTaken; }
		/** Counted up each time the menu's pictures begin anew. */
		uint32 Plays() const { return PlayCount; }

		/** Once it has closed: the item taken; or none, when it was left alone. */
		bool IsOver() const { return bOver && Closed(); }
		std::optional<ETitleItem> Answer() const { return Answered; }
		/** The place of the cleared game chosen. */
		int32 ClearedPlace() const { return Cleared; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		void Come(FScreenFrame& Frame);
		void Choose(FScreenFrame& Frame);
		void MakeMenu();
		/** The saves' screen over the title: back to the menu without an answer. */
		void AskSaves(FScreenFrame& Frame);
		/** The options over the title, and back to the menu. */
		void AskOptions(FScreenFrame& Frame);
		void Leave(FScreenFrame& Frame);
		void Play(bool bInTaken);
		void End(std::optional<ETitleItem> Item);

		ISavePlaces& Places;
		/** An item's picture, by which what follows its choice is timed. */
		FScreenSprite ItemPicture;
		int32 LogoShown = -1;
		std::vector<ETitleItem> Menu;
		std::size_t Chosen = 0;
		/** The item last taken. */
		ETitleItem Opened = ETitleItem::NewGame;
		int32 Untouched = LeftAlone;
		bool bTaken = false, bOver = false;
		uint32 PlayCount = 0;
		std::optional<ETitleItem> Answered;
		int32 Cleared = -1;
	};
}
