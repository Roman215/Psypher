#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <memory>

namespace Psypher
{
	class FSimpleMenu;

	/**
	 * An item of the pause menu: a picture of the interface's that comes in, rests, comes to the cursor and stands under
	 * it, is chosen, and leaves it, each by its own animation from the item's first; a barred item by its own set.
	 */
	class PSYPHERCORE_API FPauseItem final : public FInterfaceScreen
	{
	public:
		/** Its own steps: under the cursor, come in barred, going as the menu closes, gone so. */
		static constexpr uint16 UnderCursor = 5;
		static constexpr uint16 BarredComing = 6;
		static constexpr uint16 Going = 7;
		static constexpr uint16 Gone = 8;

		/** The item at a place in the menu, its animations from a first, the menu's cursor read from where it stands. */
		FPauseItem(int32 InFirst, int32 InPlace, const int32& InCursor) : First(InFirst), Place(InPlace), Cursor(InCursor) {}

		/** It may not be taken, and it has been. */
		bool bBarred = false, bTaken = false;

		void SetStep(uint16 Step) { Sequence.SetStep(0, Step); }
		const FScreenSprite& Picture() const { return Panel; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		/** Its animation by its offset from the first, a barred one's when it is barred. */
		void Show(int32 Offset, int32 BarredOffset);
		/** Its animation has played through. */
		bool Played() const { return Panel.Marked() || Panel.TurnedBack(); }
		bool UnderTheCursor() const { return Cursor == Place; }

		int32 First, Place;
		const int32& Cursor;
	};

	/**
	 * The pause menu (Refined): a list of eight items over its frame, gone over with up and down, each taken to open a
	 * screen of its own and come back to the list once that has gone; the skills screen behind a fade. Cancel or the pause
	 * button again closes it. Some items are barred by where she is.
	 */
	class PSYPHERCORE_API FPauseMenu final : public FInterfaceScreen
	{
	public:
		/** Its items, in the list's order. */
		enum EItem : int32 { Skills, Equipment, Retry, WayBack, Texts, Scenes, Options, System, ItemCount };
		/** Its own steps: each item's way, the skills' first. */
		static constexpr uint16 FirstWay = 5;
		/** The lesson under which only the skills stay open, and the next; under any other only the options do. */
		static constexpr int32 SkillsLesson = 6;

		FPauseMenu();

		/** Opened on one of its items, taken after a wait: the skills (1), the archive's texts (2) or the scenes (3);
		 * 0, as asked. */
		void OpenOn(int32 InStart);
		/** The item under the cursor. */
		int32 Choice() const { return Cursor; }
		const FPauseItem& Item(int32 Index) const { return *Items[static_cast<std::size_t>(Index)]; }
		/** Its frame's picture. */
		const FScreenSprite& Backing() const { return Panel; }
		/** Put away while a screen it opened is up. */
		bool Hidden() const { return bHidden; }
		/** What the retry, the way back, the system menu or the archive was answered, as it closes (one of the simple menu's
		 * answers). */
		int32 Answered() const { return Answer; }

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		/** The items barred where she is. */
		void Bar(const FScreenFrame& Frame);
		void Choose(int32 Index);
		/** The skills screen opened behind a fade, and the list shown again behind another once it has gone. */
		void SkillsWay(FScreenFrame& Frame);
		/** The equipment screen opened, and the list shown again once it has closed. */
		void EquipmentWay(FScreenFrame& Frame);
		/** Her shelf of books opened, and the list shown again as it closes. */
		void TextsWay(FScreenFrame& Frame);
		/** The archive of the story opened: a scene taken there, the menu is gone at once; else the list again. */
		void ScenesWay(FScreenFrame& Frame);
		/** A simple menu opened over the list: answered, the pause menu closes with the answer; else the list again. */
		void SimpleWay(FSimpleMenu& Menu);

		std::array<std::unique_ptr<FPauseItem>, ItemCount> Items;
		int32 Cursor = 0, Start = 0, Answer = 0;
		/** The frames before an item is taken when opened on one, and between an item taken and its way. */
		int32 StartWait = 60, TakenWait = 10;
		bool bHidden = false;
	};
}
