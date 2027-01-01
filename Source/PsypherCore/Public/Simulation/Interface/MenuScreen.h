#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <memory>
#include <vector>

namespace Psypher
{
	/**
	 * An item of a menu, or its title: a picture of the interface's that comes in, rests, stands under the cursor
	 * while it is there and goes, each by its own animation; its line is shown on it once it has come in.
	 */
	class PSYPHERCORE_API FMenuItem final : public FInterfaceScreen
	{
	public:
		/** Its own step: under the cursor. */
		static constexpr uint16 UnderCursor = 5;

		/** Its animations: coming in, resting, under the cursor, going. */
		using FAnimations = std::array<int32, 4>;

		/** The item of a row of its menu, the row under the cursor read from where it stands; or the title, of none. */
		FMenuItem(const FAnimations& InAnimations, int32 InRow, const int32& InCursor)
			: Animations(InAnimations), Row(InRow), Cursor(InCursor)
		{
		}

		/** The line written on it (the system's lines). */
		int32 Line = -1;
		/** Its line shows. */
		bool WordsShown() const { return bWords; }
		const FScreenSprite& Picture() const { return Panel; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		bool UnderTheCursor() const { return Row == Cursor; }

		FAnimations Animations;
		int32 Row;
		const int32& Cursor;
		bool bWords = false;
	};

	/**
	 * What the menus over the pause menu are made of (Refined): a backdrop as high as their rows, an item to a row and a title,
	 * which come in and go together.
	 */
	class PSYPHERCORE_API FMenuScreen : public FInterfaceScreen
	{
	public:
		FMenuScreen(const FMenuScreen&) = delete;
		FMenuScreen& operator=(const FMenuScreen&) = delete;

		/** The most rows the original has a backdrop for: a menu of more has that one drawn higher. */
		static constexpr int32 MostBacked = 7;
		/** The rows it is laid out for, and those with an item. */
		int32 Rows() const { return Laid; }
		int32 ItemsShown() const { return Filled; }
		const FMenuItem& Item(int32 Row) const { return *Entries[static_cast<std::size_t>(Row)]; }
		const FMenuItem& Title() const { return Heading; }
		const FScreenSprite& Backdrop() const { return Panel; }
		/** The row under the cursor. */
		int32 CursorRow() const { return Cursor; }
		/** Not drawn: a question of its own, or a screen it has opened, is up in its stead. */
		bool Hidden() const { return bHidden; }
		/** The line told at the picture's foot while it runs. */
		virtual int32 Help() const = 0;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		FMenuScreen(int32 InRows, int32 InTitle);

		/** Its items as things stand, as it opens. */
		virtual void SetUp(const FScreenFrame& Frame) = 0;
		/** A row's line (none: -1). */
		void Write(int32 Row, int32 Line) { Entries[static_cast<std::size_t>(Row)]->Line = Line; }

		void WhileOpening(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

		int32 Cursor = 0, Filled;
		/** Laid out, as it opens, for fewer rows than it was made with. */
		void LayOutFor(int32 Count) { Laid = Filled = Count; }
		/** So many rows with an item from now on, as it runs. */
		void Fill(int32 Count);
		/** Its items and its title gone while it runs on; whether they have; and others coming in under another title. */
		void Empty();
		bool IsEmpty() const;
		void Head(int32 InTitle);
		bool bHidden = false;

	private:
		/** The backdrop's animation for its rows: it comes in by the one before and goes by the one after. */
		int32 BackdropAnimation() const;

		int32 Laid;
		std::vector<std::unique_ptr<FMenuItem>> Entries;
		FMenuItem Heading;
	};
}
