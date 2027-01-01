#pragma once

#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Player/Skills.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher
{
	/** A colour taken toward another over some frames, each frame by its share of what is left. */
	struct FColourFade
	{
		using FColour = std::array<uint8, 4>;
		FColour Colour{0xFF, 0xFF, 0xFF, 0xFF}, Target{0xFF, 0xFF, 0xFF, 0xFF};
		/** The frames left. */
		int32 Frames = 0;

		/** Toward a colour over some frames; over none, there at once. */
		PSYPHERCORE_API void Start(const FColour& To, int32 Over);
		PSYPHERCORE_API void Step();
	};

	/** Where a wheel's rows stand: about a centre, so far each way, from a first angle on by a step (in degrees); and how
	 * far its chosen row parts those after it. */
	struct FWheelShape
	{
		std::array<float, 2> Centre{}, Reach{};
		float First = 0.0f, Step = 0.0f;
		float Parting = -4.0f;
	};

	/** How a wheel's rows come in as it opens: a slot's angle from an offset to none, the first slot first and the rest
	 * after a wait, over so many frames eased in and out by so many. */
	struct FWheelOpening
	{
		float From = 0.0f;
		int32 Wait = 0, Frames = 0, EaseIn = 0, EaseOut = 0;
	};

	/** How a wheel turns by a row: its speed's gain and most, and where it begins to brake (in ten-thousandths of a row). */
	struct FWheelReel
	{
		int32 MostSpeed = 0, Gain = 0, Gathers = 0, Brakes = 0;
	};

	/**
	 * A list shown as a wheel: a window of rows over its entries, one of them chosen; the window moved by a row as the
	 * choice leaves it, and the curve its rows stand on turning with it, eased, while the row that leaves is drawn too.
	 * The entries wrap from the last to the first. Its rows are made and let go by its owner as its entries come and go,
	 * so that they may for a while be more or fewer than its window.
	 */
	class PSYPHERCORE_API FSkillWheel
	{
	public:
		/** A place on the curve: its angle's offset, the offsets its opening goes from and to, its angle and its alpha. */
		struct FSlot
		{
			float Offset = 0.0f, From = 0.0f, To = 0.0f, Angle = 0.0f, Alpha = 0.0f;
		};
		/** A row: the entry it shows; how far it parts the rows after it (eased toward its own part while it is chosen);
		 * where it stands, and its alpha. */
		struct FRow
		{
			int32 Entry = 0;
			float Parting = 0.0f;
			std::array<float, 2> Place{};
			uint8 Alpha = 0;
		};
		/** How it moves: still, turning up a row or down one, a page down or up. */
		enum class EMotion : int32 { Still, Up, Down, PageDown, PageUp };

		/** Made over so many entries, its window as many rows as there are, but at most so many. */
		void Make(int32 InCount, int32 MostRows, const FWheelShape& InShape, const FWheelReel& InReel);
		/** Its entries come to so many, its window to as many rows as there are (at most its most); its rows as they were. */
		void Resize(int32 InCount);
		/** A row made after the rest, showing an entry, and a place on the curve for it. */
		void AddRow(int32 Entry);
		/** A row let go, and the curve's last place with it. */
		void RemoveRow(int32 Row);
		/** The window and the choice as they were left: its top held to the entries, and the row chosen within it. */
		void Restore(int32 SavedTop, int32 SavedRow);

		int32 Count() const { return EntryCount; }
		int32 Choice() const { return Chosen; }
		int32 Top() const { return WindowTop; }
		/** The row of the window chosen; the one marked as chosen (-1 none). */
		int32 Shown() const;
		int32 Marked() const { return bMarksChoice ? Shown() : -1; }
		/** How far its chosen row parts those after it. */
		float ChosenParting() const { return Shape.Parting; }
		const std::vector<FRow>& Rows() const { return Window; }
		/** The rows its window holds (its rows may for a while be more). */
		int32 WindowRows() const { return RowCount; }
		const std::vector<FSlot>& Slots() const { return Curve; }
		/** The row that leaves as it turns, while it does. */
		const std::optional<FRow>& Leaving() const { return Left; }
		/** How far it has still to turn, in ten-thousandths of a row (up below 0). */
		int32 Turned() const { return Offset; }
		/** An entry is held apart (-1 none): its row blinks. */
		int32 Held = -1;
		/** Its entries that are none (the only one there is, when there are none). */
		bool bEmpty = false;
		/** The row that leaves as it turns is made and drawn; its chosen row is marked (none while it is not in use). */
		bool bLeavingRow = true, bMarksChoice = true;

		/** The choice moved to an entry, wrapped (or held to the ends), and the window as little as keeps it in. */
		void Select(int32 Index, bool bHeldToEnds = false);
		/** The next entry chosen (the first after the last); false when there is no other. */
		bool Next();
		bool Previous();
		/** A page down or up: from the window's last (first) row, only the next (the one before). */
		void PageDown();
		void PageUp();
		/** Its rows filled again from the window's entries, and the row that leaves made anew while it turns. */
		void Refresh();
		/** One pass of its motion by the buttons repeated (up, down, right, left); whether it is to be passed again this
		 * frame, a motion begun (a second pass carries it out). */
		bool Turn(bool bUp, bool bDown, bool bRight, bool bLeft, bool bAgain);

		/** Its opening begun: every slot from the opening's offset. */
		void Open(const FWheelOpening& InOpening);
		/** Its slots brought in by the screen's age; whether its opening is through. */
		bool Opening(int32 Age);
		/** Its slots and rows placed for the frame: the chosen row parts the rest while the wheel is in use. */
		void Place(bool bInUse);

	private:
		/** Whether a row of the window stays within it as the choice moves there. */
		bool InWindow(int32 Row) const;

		int32 EntryCount = 0, Chosen = 0, WindowTop = 0, RowCount = 0, MostRowCount = 0;
		/** The rows kept between the chosen and the window's edge. */
		int32 Margin = 1;
		FWheelShape Shape;
		FWheelReel Reel;
		FWheelOpening Opened;
		std::vector<FSlot> Curve;
		std::vector<FRow> Window;
		std::optional<FRow> Left;
		EMotion Motion = EMotion::Still;
		/** Rows asked for and not yet turned (up above 0), how far it is still to turn and how fast. */
		int32 Pending = 0, Offset = 0, Speed = 0;
	};

	/** An entry of the skill menu: a skill she has learned and may use (none: -1), and the place it is sorted by. */
	struct FSkillMenuEntry
	{
		int32 Skill = -1;
		const FSkillRecord* Record = nullptr;
		uint8 Order = 0;
	};

	/**
	 * The chooser of the way a new shortcut is called by: ten ways in two columns, of the first ten (a button alone) or
	 * the other ten, on the ground and in the air or in the air only; those a shortcut already takes are barred.
	 */
	class PSYPHERCORE_API FShortcutChooser
	{
	public:
		static constexpr int32 Ways = 10;
		static constexpr int32 Columns = 2;

		/** The skill it binds. */
		int32 Skill = -1;
		int32 Choice = 0;
		/** Its ways are the first ten (else the other ten); it binds for the air only; it is closing. */
		bool bFirstTen = true, bAirOnly = false, bLeaving = false;
		/** Its colour: shown over some frames as it opens, let go as it closes. */
		FColourFade Fade{{0xFF, 0xFF, 0xFF, 0}, {0xFF, 0xFF, 0xFF, 0}, 0};

		/** The logical input of a way, by the game's number. */
		int32 Input(int32 Way) const;
		/** A shortcut already takes the way (for the air as this one is). */
		bool Taken(int32 Way, const std::vector<FSkillShortcut>& Bound) const;
		/** The choice moved a row up or down (wrapping into the other end's row), or to the next or the one before. */
		void Up();
		void Down();
		void Next();
		void Previous();
	};

	/**
	 * The skill menu (Refined): opened by L1 held, a wheel of the skills she has learned and may use, by the order the
	 * save keeps; one used at once, or two changed about. Beside it a second wheel of her shortcuts, the skills bound to
	 * a button or two together: on its own page one is bound to the chosen skill, or let go, or a new one added by its
	 * way. It holds the whole stage while it is up.
	 */
	class PSYPHERCORE_API FSkillMenu final : public FInterfaceScreen
	{
	public:
		/** Its lines: the buttons' help, and while an entry is held apart. */
		static constexpr int32 KeysLine = 0x1C9;
		static constexpr int32 HeldKeysLine = 0x1CA;
		static constexpr int32 NoneLine = 0x1CE;
		/** The shortcuts' help by the chosen one: one of the first four with no skill, one with a skill, a later one with
		 * none, the one to add; and the chooser's help at the foot. */
		static constexpr int32 FirstEmptyLine = 0x1EF;
		static constexpr int32 BoundLine = 0x1F0;
		static constexpr int32 EmptyLine = 0x1F1;
		static constexpr int32 AddLine = 0x1F2;
		static constexpr int32 ChooserLine = 0x20F;
		/** The lesson under which it may not be put away. */
		static constexpr int32 SkillsLesson = 6;

		/** Its wheel: there from its opening until it has closed. */
		const std::optional<FSkillWheel>& Wheel() const { return Skills; }
		const std::vector<FSkillMenuEntry>& Entries() const { return Shown; }
		/** The line of its buttons' help. */
		int32 KeyLine() const { return Keys; }
		/** Its bar's colour; the wheel's own. */
		const FColourFade::FColour& BarColour() const { return BarFade.Colour; }
		const FColourFade::FColour& WheelColour() const { return WheelFade.Colour; }
		/** What lies under it, darkened. */
		const FColourFade::FColour& Backdrop() const { return BackdropFade.Colour; }
		/** Her chosen skill's help (-1 none), while it runs. */
		int32 Help() const;
		/** For each entry: its skill may be used now; she falls short of what it costs. */
		struct FEntryState
		{
			bool bUsable = false, bShort = false;
		};
		const std::vector<FEntryState>& EntryStates() const { return States; }

		/** The shortcuts' wheel, with its entries: hers as the save keeps them, and on their page one to add last. */
		const std::optional<FSkillWheel>& ShortcutWheel() const { return Shortcuts; }
		const std::vector<FSkillShortcut>& ShortcutEntries() const { return Bound; }
		/** An entry is the one to add. */
		bool Blank(int32 Entry) const;
		const FColourFade::FColour& ShortcutColour() const { return ShortcutFade.Colour; }
		/** The line of the shortcuts' help by the chosen one (-1 none yet). */
		int32 ShortcutKeyLine() const { return ShortcutKeys; }
		/** The chooser of a new shortcut's way, while it is up. */
		const std::optional<FShortcutChooser>& Chooser() const { return Ways; }
		/** A system line told at the foot this frame (-1 none). */
		int32 FootLine() const { return Foot; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		/** Her skills gathered and sorted, the wheel made over them, its window as she left it. */
		void Make(FScreenFrame& Frame);
		/** The skills page: the wheel turned, a skill used, an entry held apart, two changed about. */
		void RunSkills(FScreenFrame& Frame);
		/** The held entry and the chosen change places; their order stays with the places. */
		void Exchange();
		void LetGo();
		/** The shortcuts' page: the skills' wheel dimmed, the shortcuts' in use; its list, its way back, its chooser. */
		void RunShortcuts(FScreenFrame& Frame);
		void RunShortcutList(FScreenFrame& Frame);
		void RunChooser(FScreenFrame& Frame);
		/** The entries with no input let go (the one to add); their rows too while the list is shorter than its window. */
		void Compact();
		/** The page taken up for a skill: a last entry to add, a row for it while there is room. */
		void Offer(int32 Skill);
		/** The chosen shortcut bound to the skill; let go of its skill, or itself when it has none (not the first four);
		 * either written back as it changes. */
		void Bind(FScreenFrame& Frame);
		void Unbind(FScreenFrame& Frame);
		/** The shortcuts written back to the save, those past the last as none. */
		void WriteBack(FScreenFrame& Frame) const;
		/** The skill of the skills' chosen entry (-1 none). */
		int32 ChosenSkill() const;
		/** The chosen entry. */
		const FSkillMenuEntry* ChosenEntry() const;

		std::vector<FSkillMenuEntry> Shown;
		std::optional<FSkillWheel> Skills;
		std::vector<FEntryState> States;
		FColourFade BackdropFade{{0, 0, 0, 0}, {0, 0, 0, 0}, 0}, WheelFade, BarFade{{0, 0, 0, 0xFF}, {0, 0, 0, 0xFF}, 0};
		int32 Keys = KeysLine;
		/** Each wheel is in use: its chosen row parts the rest. */
		bool bInUse = false, bShortcutsInUse = false;
		std::vector<FSkillShortcut> Bound;
		std::optional<FSkillWheel> Shortcuts;
		FColourFade ShortcutFade;
		/** The skill the shortcuts' page binds. */
		int32 Binding = -1;
		int32 ShortcutKeys = -1, Foot = -1;
		/** The chooser's help was told this frame. */
		bool bChooserTold = false;
		std::optional<FShortcutChooser> Ways;
	};
}
