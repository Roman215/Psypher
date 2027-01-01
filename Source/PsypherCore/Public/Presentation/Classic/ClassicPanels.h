#pragma once

#include "Games/GameId.h"
#include "Text/GameTables.h"
#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Interface/TextIcons.h"
#include "Simulation/Sprites/Sprite.h"
#include "Text/ClassicText.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher { class FLogicalInputs; }
namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	class FDisplayList;
	struct FSpriteLook;

	/** How a window of the Classic interface is answered in a step, whichever way the pad is read. */
	struct FClassicAsks
	{
		/** Pressed, or held long enough for the menu to go on. */
		bool bUp = false, bDown = false;
		bool bTakes = false, bLeaves = false, bPauses = false;

		PSYPHERCORE_API static FClassicAsks Of(const FLogicalInputs& Inputs);
		PSYPHERCORE_API static FClassicAsks Of(const Simulation::FClassicPad& Pad);
	};

	/** The sounds of the Classic interface's windows. */
	namespace ClassicSounds
	{
		constexpr int32 Move = 0x14D, Take = 0x14E, Cancel = 0x14F, Refuse = 0x151, Name = 0x15C;
	}

	/** Where the art of a pen is drawn when not at its own place: in another view (none: its own), so far off it, as far as it is seen. */
	struct FClassicPlacing
	{
		std::optional<uint32> View;
		std::array<float, 2> Off{};
		uint8 Opacity = 255;
	};

	/** The buttons of the device that is played with, in the place of those of Classic's own art. */
	class FClassicDevice
	{
	public:
		/** Those buttons are on the interface's sheet, and on no other. */
		PSYPHERCORE_API FClassicDevice(const FLettering& Letters, const FSpriteSheet& Interface);
		FClassicDevice(const FClassicDevice&) = delete;
		FClassicDevice& operator=(const FClassicDevice&) = delete;

		const FSpriteSheet& Art() const { return Buttons; }
		/** Another device's from now on (without pictures: the art's own), and the keyboard's keys as they are. */
		PSYPHERCORE_API void Follow(const FButtonSheets& InSheets);
		/** Cross takes and circle leaves, and not the other way round. */
		void SetCrossTakes(bool bTakes) { bCrossTakes = bTakes; }
		bool CrossTakes() const { return bCrossTakes; }

		/** A picture of the port's, on which sheet and its animation there; or another of the art's own (no sheet). */
		struct FShown
		{
			const FButtonSheets::FSheet* Sheet = nullptr;
			int32 Animation = -1;
		};
		/** What is shown in the place of an animation of the art's, or for one of the keys' own (none: the art's own is right). */
		PSYPHERCORE_API FShown Shows(int32 Animation) const;
		/** The number by which the words name a key of a control's, the first or the second it has. */
		static constexpr int32 KeyIcon(std::size_t Control, std::size_t Each)
		{
			return FClassicTextTables::FirstOwn + static_cast<int32>(Control * FKeyBindings::Each + Each);
		}
		/** The number for the pad's button that is pressed for one the game asks for. */
		static constexpr int32 PadIcon(EPadButton Asked) { return KeyIcon(PadControl::Count, 0) + static_cast<int32>(Asked); }
		/** The lettering's tables, whose icons are as wide as they are shown. */
		const FClassicTextTables& Tables() const { return Lettering; }

	private:
		/** The keys' animations are numbered past all of the art's, and the pad's buttons after them. */
		static constexpr int32 FirstKey = 0x8000;
		static constexpr std::size_t KeyCount = PadControl::Count * FKeyBindings::Each;
		/** What stands for a button's number on a sheet, in the way of an animation of the art's. */
		FShown Button(const FButtonSheets::FSheet& Sheet, int32 Number, int32 Like) const;

		FSpriteSheet Buttons;
		FButtonSheets Pictures;
		/** The game's own tables, and their icons. */
		FLettering Letters;
		std::span<const FClassicIcon> Own;
		std::vector<FClassicIcon> Icons, Keys;
		FClassicTextTables Lettering;
		bool bCrossTakes = false;
	};

	/** What the windows of the Classic interface are drawn and lettered with: its art, the second font's picture, the messages of
	 * the game's own sheet and the port's own lines. */
	class FClassicPen
	{
	public:
		struct FWords
		{
			FClassicTextLayout Text;
			FClassicTextBox Box;
		};

		/** `Messages` outlasts it. */
		PSYPHERCORE_API FClassicPen(const FLettering& Letters, const FSpriteSheet& Art, uint32 FontPicture, std::span<const std::string> Messages);

		/** The picture of the button each control has, by the number its words name it with (they outlast the pen). */
		void SetControlIcons(std::span<const uint8> Icons) { Settings.ControlIcons = Icons; }
		/** The port's own lines are told in it. */
		void SetLanguage(ELanguage To) { Language = To; }
		/** Its buttons, those among its words too, are those of a device, which outlasts it. */
		void SetDevice(const FClassicDevice& To)
		{
			Device = &To;
			Settings.Tables = &To.Tables();
			Icon.Set = To.Art().Sprites;
		}

		/** The same, but that its sprites are placed by another, which outlasts it. */
		FClassicPen PlacedBy(const FClassicPlacing& By) const
		{
			FClassicPen Made = *this;
			Made.Placing = &By;
			return Made;
		}

		/** One of the game's, or a line of the port's. */
		PSYPHERCORE_API std::string Message(int32 Number) const;
		/** The same as a row's words, or as the name of a page: the game's own are written for it, the port's made like them, in its
		 * smaller letters and a page's name in capitals. */
		PSYPHERCORE_API std::string Caption(int32 Number, bool bNamesPage = false) const;
		/** A message with its lines broken between words where they are wider than a width. */
		PSYPHERCORE_API std::string Broken(const std::string& Message, float MostWidth) const;
		/** A sprite of the art's that plays an animation; and another in its place: true when it plays that already. */
		PSYPHERCORE_API Simulation::FSprite Sprite(std::string_view Animation, uint32 View = ClassicViews::Interface) const;
		static bool Change(Simulation::FSprite& Sprite, std::string_view Animation);
		/** A sprite that shows how far something is: so far of its animation's length, and not played. */
		static void PoseShare(Simulation::FSprite& Sprite, float Share);
		/** The bar beside a list that is longer than what is seen of it. */
		static constexpr std::string_view ScrollBar = "SLIDER_A";
		/** A button's picture, by the number the words name it with. */
		PSYPHERCORE_API Simulation::FSprite Button(int32 Icon, uint32 View = ClassicViews::Interface) const;
		/** Words, come letter by letter or all at once. */
		PSYPHERCORE_API FWords Letter(const std::string& Message, uint32 View = ClassicViews::Interface, bool bWhole = false) const;

		/** Drawn as it is now, and a step of its animation. */
		PSYPHERCORE_API void Draw(FDisplayList& List, Simulation::FSprite& Sprite) const;
		PSYPHERCORE_API void Draw(FDisplayList& List, Simulation::FSprite& Sprite, const FSpriteLook& Look) const;
		/** Words from a place on, squeezed into a width; and a step of their letters. */
		PSYPHERCORE_API void Draw(FDisplayList& List, FWords& Words, float X, float Y, float MostWidth = AnyWidth) const;
		/** The same with a place in their middle. */
		void DrawMiddle(FDisplayList& List, FWords& Words, float X, float Y, float MostWidth = AnyWidth) const;

		static constexpr float AnyWidth = 100000.0f;

	private:
		/** A sprite posed and drawn as it plays an animation; of a button, the picture that the device that is played with has for it. */
		void Queue(FDisplayList& List, Simulation::FSprite& Sprite, const FSpriteLook& Look, int32 Animation) const;
		/** The lettering's settings as the device has them now. */
		FClassicTextSettings Now() const;

		FSpriteSheet Sheet;
		ELanguage Language{};
		const FClassicDevice* Device = nullptr;
		FLettering Letters;
		FClassicTextSettings Settings;
		uint32 Font;
		std::span<const std::string> Messages;
		const FClassicPlacing* Placing = nullptr;
		/** The icons among the words are drawn from a sprite of their own, posed anew for each. */
		Simulation::FSprite Icon;
	};

	/** A box of the interface's that opens, stands and closes. */
	class FClassicPanel
	{
	public:
		enum class EPhase : uint8 { Opening, Open, Closing, Gone };

		/** The boxes by their numbers: three heights at the foot, two more, then those of one to seven rows of words. */
		static constexpr int32 Foot = 0, FootOfChoice = 1, TallFoot = 2, OfRows = 4, MostRows = 7;

		FClassicPanel() = default;
		PSYPHERCORE_API FClassicPanel(const FClassicPen& Pen, int32 InKind, uint32 View = ClassicViews::Interface);

		/** A step; `bStays` while it is not to close. */
		PSYPHERCORE_API void Step(bool bStays);
		/** Another box in its place from its next step on. */
		void SetKind(int32 To) { Kind = To; }
		/** Where its words stand. */
		PSYPHERCORE_API std::array<float, 2> WordsAt() const;

		Simulation::FSprite Sprite;
		EPhase Phase = EPhase::Opening;
		/** The steps it has been in its phase. */
		int32 Steps = 0;

	private:
		int32 Kind = Foot;
	};

	/** The line at the foot of the screen: up to four messages asked for in a step, each up for two seconds in its turn; it goes
	 * once a step asks for none. */
	class FClassicHint
	{
	public:
		/** In one of the boxes at the foot. */
		PSYPHERCORE_API explicit FClassicHint(const FClassicPen& InPen, uint32 View = ClassicViews::Interface, int32 Kind = FClassicPanel::Foot);

		PSYPHERCORE_API void Ask(int32 Message);
		/** It is a choice's, in the box that is one lower; what the port says there may be longer, and has a taller one then. */
		void BeOfChoice()
		{
			bOfChoice = true;
			Panel.SetKind(FClassicPanel::FootOfChoice);
		}
		/** It stands until it is closed, asked for or not; and it closes. */
		void Stand() { bStands = true; }
		void Close() { bStands = bStays = false; }
		PSYPHERCORE_API void Step();
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsGone() const { return Panel.Phase == FClassicPanel::EPhase::Gone; }
		/** The message that is up (0: none yet). */
		int32 Shown() const { return Told; }

	private:
		static constexpr std::size_t Most = 4;

		FClassicPen Pen;
		FClassicPanel Panel;
		std::vector<int32> Asked;
		std::string MessageNow(int32 Number);

		bool bAsked = true, bStays = true, bStands = false, bOfChoice = false;
		uint32 Turns = 0;
		uint32 View;
		int32 Told = 0;
		FClassicPen::FWords Words;
	};

	/** A line of words in the middle of the screen, in a box as high as they are: for as long as each step asks for it, or until it
	 * is closed. */
	class FClassicLine
	{
	public:
		static constexpr float UsualY = -100.0f;

		PSYPHERCORE_API FClassicLine(const FClassicPen& InPen, int32 Message, bool bInWhileAsked, float InY = UsualY,
			uint32 InView = ClassicViews::Lines);

		PSYPHERCORE_API void Ask(int32 Message);
		/** In a box for so many rows, however many it has. */
		void BeOfRows(int32 Rows) { Panel.SetKind(FClassicPanel::OfRows + Rows); }
		/** It keeps its words, whoever asks for others. */
		void Keep() { bKeeps = true; }
		/** Once it has stood open so long, it goes. */
		void StayFor(int32 Drawings) { StaysFor = Drawings; }
		void Close() { bStays = false; }
		PSYPHERCORE_API void Step();
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsGone() const { return Panel.Phase == FClassicPanel::EPhase::Gone; }
		/** All its letters have come. */
		bool IsWhole() const { return Panel.Phase == FClassicPanel::EPhase::Open && Words.Text.RevealEnd <= Words.Box.Clock; }
		int32 Shown() const { return Told; }

	private:
		void Tell(int32 Message);

		FClassicPen Pen;
		float Y;
		uint32 View;
		bool bWhileAsked, bAsked = true, bStays = true, bKeeps = false;
		int32 StaysFor = 0, Stood = 0;
		int32 Told = 0;
		FClassicPen::FWords Words;
		FClassicPanel Panel;
	};

	/** A question answered by yes or no. */
	class FClassicYesNo
	{
	public:
		enum class EAnswer : uint8 { None, Yes, No, Left };
		enum class EChoice : uint8 { Neither, Yes, No };

		/** It stands on a choice from the start, and may be left without one. */
		PSYPHERCORE_API FClassicYesNo(const FClassicPen& InPen, int32 Message, EChoice InStandsOn = EChoice::Neither, bool bInMayLeave = true);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const FClassicAsks& Asks);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** Its answer, once it has closed. */
		EAnswer Answer() const { return Phase == EPhase::Done ? Given : EAnswer::None; }
		EChoice Chosen() const { return Choice; }
		bool IsOpen() const { return Phase == EPhase::Open && !bTaken; }
		/** Nothing is left of it, its line of words neither. */
		bool IsGone() const { return Phase == EPhase::Done && Line.IsGone(); }
		int32 Message() const { return Line.Shown(); }

	private:
		enum class EPhase : uint8 { Opening, Open, Closing, Done };

		FClassicPen Pen;
		FClassicLine Line;
		Simulation::FSprite Sprite;
		EPhase Phase = EPhase::Opening;
		EChoice StandsOn, Choice = EChoice::Neither;
		EAnswer Given = EAnswer::None;
		bool bMayLeave, bTaken = false;
	};

	/** A choice of a few rows in a panel, with its title over it and a line at the foot on what the chosen row does; of more rows than
	 * it shows, those about the one it stands on. */
	class FClassicChoice
	{
	public:
		/** What a row has beside its words: nothing; a box that is ticked, which taking it does not answer; a word between two arrows; a
		 * slider, of two kinds; a word that cannot be changed. */
		enum class EBeside : uint8 { Nothing, Tick, Word, Slider, LoudSlider, Told };

		/** The messages of a row: its words, and what is said of it (0: nothing). */
		struct FRow
		{
			int32 Label = 0, Does = 0;
			EBeside Beside = EBeside::Nothing;
			/** Its words are the name of the page it opens. */
			bool bNamesPage = false;
		};
		struct FAsked
		{
			std::vector<FRow> Rows;
			/** The most rows shown at a time. */
			int32 Shown = FClassicPanel::MostRows;
			int32 Title = 0;
			int32 StandsOn = 0;
			/** The rows' words begin at a place across, and do not stand in the middle. */
			std::optional<float> WordsFrom;
			bool bMayLeave = true;
			/** The button that pauses leaves it as well. */
			bool bPauseLeaves = false;
			/** A row is taken by whoever asks, not by the choice. */
			bool bTakesNone = false;
		};
		static constexpr int32 LeftIt = -1;

		PSYPHERCORE_API FClassicChoice(const FClassicPen& InPen, const FAsked& InAsked);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const FClassicAsks& Asks);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** It can be answered. */
		bool IsOpen() const { return Panel.Phase == FClassicPanel::EPhase::Open; }
		/** It has closed; the row taken, or `LeftIt`. */
		bool IsOver() const { return Panel.Phase == FClassicPanel::EPhase::Gone; }
		int32 Answer() const { return Taken; }
		int32 Chosen() const { return Row; }
		std::size_t RowCount() const { return Asked.Rows.size(); }
		/** The box of a row as it stands, by its place among those shown. */
		const Simulation::FSprite& Box(std::size_t Place) const { return Places[Place].Sprite; }
		/** What is to be said of the row it stands on. */
		int32 Does() const { return Asked.Rows[static_cast<std::size_t>(Row)].Does; }

		/** What a row has beside its words as it is now: its box ticked or not, its word, how far its slider is. */
		void SetTick(int32 Of, bool bTicked) { Beside(Of).Share = bTicked ? 1.0f : 0.0f; }
		void SetWord(int32 Of, int32 Message) { Beside(Of).Word = Message; }
		void SetShare(int32 Of, float Share) { Beside(Of).Share = Share; }
		/** The ink of a row's words; and what is said of it from now on. */
		void SetInk(int32 Of, const std::array<uint8, 4>& Ink) { Beside(Of).Ink = Ink; }
		void SetDoes(int32 Of, int32 Message) { Asked.Rows[static_cast<std::size_t>(Of)].Does = Message; }
		/** Other rows from now on, at least as many as it shows, standing on one of them; the panel stays as it is. */
		PSYPHERCORE_API void Relist(std::vector<FRow> To, int32 StandsOn);
		/** It is closed with this answer. */
		void Answer(int32 With)
		{
			Taken = With;
			bAnswered = true;
		}

	private:
		struct FShown
		{
			Simulation::FSprite Sprite;
			FClassicPen::FWords Label;
		};
		/** One of the rows there is room for: the words it has last shown, and what stands beside them. */
		struct FPlace : FShown
		{
			int32 LabelTold = 0, WordTold = 0;
			FClassicPen::FWords Word;
			Simulation::FSprite Tick, Slider, LoudSlider;
			std::array<Simulation::FSprite, 2> Arrows;
		};
		struct FBeside
		{
			int32 Word = 0;
			float Share = 0.0f;
			std::array<uint8, 4> Ink{255, 255, 255, 255};
		};

		FBeside& Beside(int32 Of) { return Besides[static_cast<std::size_t>(Of)]; }
		/** Where a place stands down the panel. */
		float PlaceAt(std::size_t Index) const;
		bool IsWide(const FRow& Of) const { return Of.Beside == EBeside::Nothing || Of.Beside == EBeside::Tick; }
		void DrawBeside(FDisplayList& List, FPlace& Place, const FRow& Of, const FBeside& Is);

		FClassicPen Pen;
		FAsked Asked;
		FClassicPanel Panel;
		std::vector<FBeside> Besides;
		std::vector<FPlace> Places;
		/** The row that the first place shows. */
		int32 First = 0;
		std::optional<Simulation::FSprite> Bar;
		std::optional<FShown> Title;
		int32 Row = 0;
		int32 Taken = LeftIt;
		bool bAnswered = false;
	};

	/** The hint under a choice: it comes as it is asked for, and stays from one choice to the next. */
	class FClassicChoiceHint
	{
	public:
		explicit FClassicChoiceHint(const FClassicPen& InPen) : Pen(InPen) {}

		PSYPHERCORE_API void Ask(int32 Message);
		void Step()
		{
			if (Hint) { Hint->Step(); }
		}
		void Draw(FDisplayList& List)
		{
			if (Hint) { Hint->Draw(List); }
		}
		bool IsGone() const { return !Hint || Hint->IsGone(); }
		int32 Shown() const { return IsGone() ? 0 : Hint->Shown(); }

	private:
		FClassicPen Pen;
		std::optional<FClassicHint> Hint;
	};

	/** A choice with the line at the foot that says what the row it stands on does. */
	class FClassicToldChoice
	{
	public:
		FClassicToldChoice(const FClassicPen& InPen, const FClassicChoice::FAsked& Asked) : Choice(InPen, Asked), Pen(InPen), Hint(InPen) {}

		/** Another choice in its place, over the same line. */
		void Ask(const FClassicChoice::FAsked& Asked) { Choice = FClassicChoice(Pen, Asked); }

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const FClassicAsks& Asks);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** It has closed, and the line under it as well, a moment later. */
		bool IsOver() const { return Choice.IsOver(); }
		bool IsGone() const { return IsOver() && Hint.IsGone(); }

		FClassicChoice Choice;

	private:
		FClassicPen Pen;
		FClassicChoiceHint Hint;
	};

	/** The name of a thing in the area, over it or under it, for as long as each step asks for it. */
	class FClassicNameTag
	{
	public:
		PSYPHERCORE_API explicit FClassicNameTag(const FClassicPen& InPen) : Pen(InPen) {}

		/** A message at a place on the screen, from its middle, over that place or on its free side; the sound to be heard as it
		 * comes (none: 0). */
		PSYPHERCORE_API int32 Ask(int32 Message, const std::array<float, 2>& At, bool bOver = false);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		int32 Shown() const { return Sprite ? Told : 0; }

	private:
		FClassicPen Pen;
		std::optional<Simulation::FSprite> Sprite;
		FClassicPen::FWords Words;
		int32 Told = 0;
		std::array<float, 2> Place{};
		bool bAsked = false;
		bool bAlwaysOver = false;
	};
}
