#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <deque>
#include <optional>

namespace Psypher
{
	/** A picture a message shows before its words: an animation of one of the stage's sheets, moved and sized. */
	struct FDialogPicture
	{
		/** The sheets a picture is drawn from: the interface's, the items' (the on-memory sheet), the effects', the item
		 * box's. */
		enum class ESheet : uint8 { Interface, Items, Effects, ItemBox };
		ESheet Sheet = ESheet::Interface;
		int32 Animation = -1;
		/** Moved from its place before the words. */
		std::array<float, 2> Offset{};
		float Scale = 1.0f;
		/** Drawn whole while the panel fades in and out. */
		bool bKeepsOpacity = false;
		/** The icon of the item the message names, of the items' sheet, in place of the animation. */
		bool bItemIcon = false;

		bool operator==(const FDialogPicture&) const = default;
	};

	/**
	 * A message shown over the stage: one the player closes with any of the menus' buttons once it has been up a moment
	 * (the other screens read no button until it has gone), or one that goes by itself after some frames. The stage stands
	 * still under it unless it is let play on.
	 */
	class PSYPHERCORE_API FMessageDialog final : public FInterfaceScreen
	{
	public:
		/** A message that waits for a button, an item named in it, and the numbers it gives. */
		void Show(int32 InMessage, int32 InItem = 0, std::array<int32, 2> InFigures = {});
		/** Another shown once those before it have gone, opened in their place as each closes: its words alone, on the
		 * messages' own panel. */
		void Follow(int32 InMessage, int32 InItem) { Queue.push_back({InMessage, InItem}); }
		/** A message that goes by itself. */
		void ShowFor(int32 InMessage, int32 Frames, int32 InItem = 0, std::array<int32, 2> InFigures = {});
		/** One that waits for a button, after the least frames given, and goes by itself after the most. */
		void ShowBriefly(int32 InMessage, uint32 Least, int32 Most);
		/**
		 * A message aside, at the left of the view: its words come letter by letter at a pace until they have all
		 * appeared (the reveal's end its layout gives), then it stands its frames and goes; the stage plays on under it.
		 * Its panel stands higher than the middle by Up.
		 */
		void ShowAside(int32 InMessage, int32 Frames, float Pace, float InRevealEnd, float InUp);
		/** A message under a title's panel, its words lower: one that waits for a button, or one that goes by itself
		 * with the stage playing on. */
		void ShowTitle(int32 InMessage, bool bButton, int32 Frames);
		/** The picture it shows before its words, until its next page. */
		void SetPicture(const FDialogPicture& InPicture) { Pictured = InPicture; }
		const std::optional<FDialogPicture>& Picture() const { return Pictured; }
		/** A phozon glows before its words, until its next page. */
		void LetGlow() { bGlows = true; }
		bool Glows() const { return bGlows; }
		/** How long it is up before a button closes it. */
		void SetLeastFrames(uint32 Frames) { LeastFrames = Frames; }
		/** The skill its words name (its name in the abilities' sheet), until another message is made; or -1. */
		void NameSkill(int32 Name) { SkillNamed = Name; }
		int32 SkillName() const { return SkillNamed; }
		/** The line of the game's its words name in the item's place, and the number they give after it, until another
		 * message is made. */
		void NameLine(int32 Line, int32 InFigure)
		{
			LineNamed = Line;
			Numbers[0] = InFigure;
		}
		int32 NamedLine() const { return LineNamed; }
		/** The number its words give, which name nothing, until another message is made. */
		void GiveNumber(int32 InFigure)
		{
			bNamesNothing = true;
			Numbers[0] = InFigure;
		}
		bool NamesNothing() const { return bNamesNothing; }
		/** Its panel stands lower than the middle by this, until another message is made. */
		void Lower(float By) { Down = By; }
		float Lowered() const { return Down; }
		/** The stage plays on under this one. */
		void LetStagePlay() { bHoldsStage = false; }
		/** It is up and the stage stands still under it. */
		bool HoldsStage() const { return bHoldsStage && !Closed(); }
		/** It has gone: a message ends with the frame it closes in (the closed step's first). */
		bool Gone() const { return Closed() && 1 < Sequence.Ages()[0]; }
		/** Taken away at once, whatever it shows. */
		void Dismiss();
		/** The message shown (its number in the game's sheet), or -1. */
		int32 Message() const { return Shown; }
		/** The item it names, or 0. */
		int32 Item() const { return Named; }
		const std::array<int32, 2>& Figures() const { return Numbers; }
		/** It is up and waits for a button: no other screen reads one. */
		bool Waits() const { return bUp && bAsksButton; }
		/** It stands aside, and the clock its letters appear by. */
		bool Aside() const { return bAside; }
		float RevealClock() const { return Revealed; }
		/** How high an aside's panel stands. */
		float AsideUp() const { return Up; }
		/** It is shown under a title's panel. */
		bool Titled() const { return bTitle; }
		/** How many messages have been made: a message made since another shows the other no more. */
		uint32 Made() const { return MadeCount; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		void Begin(int32 InMessage);
		/** Its panel's animation as it opens (it stands by the next and closes by the one after). */
		int32 PanelFirst() const;

		int32 Shown = -1, Named = 0, SkillNamed = -1, LineNamed = -1;
		float Down = 0.0f;
		std::optional<FDialogPicture> Pictured;
		/** The frames it is up before a button closes it. */
		uint32 LeastFrames = 30;
		uint32 MadeCount = 0;
		bool bAside = false, bTitle = false, bGlows = false;
		float Up = 0.0f;
		/** The pace its letters appear at, its reveal's clock and the clock's end (-1: shown whole). */
		float Pace = 0.0f, Revealed = -1.0f, RevealEnd = 0.0f;
		std::array<int32, 2> Numbers{};
		bool bNamesNothing = false;
		struct FNotice { int32 Message, Item; };
		std::deque<FNotice> Queue;
		bool bUp = false, bAsksButton = false, bHoldsStage = true;
		/** Frames it has left by itself, or -1. */
		int32 Left = -1;
	};

	/** A question with a yes and a no, the yes chosen first unless it is asked otherwise. */
	class PSYPHERCORE_API FQuestionDialog final : public FInterfaceScreen
	{
	public:
		/** What was answered, once it has closed. */
		enum class EAnswer : int32 { None = 0, Yes = 2, No = 3 };

		void Ask(int32 InMessage, bool bInNoFirst = false);
		/** The skill its words name (its name in the abilities' sheet) and the number they give, until it is asked
		 * again. */
		void Fill(int32 InSkillName, int32 InFigure)
		{
			SkillNamed = InSkillName;
			Number = InFigure;
		}
		/** The line of the game's its words name in a skill's place, until it is asked again. */
		void NameLine(int32 Line) { LineNamed = Line; }
		int32 NamedLine() const { return LineNamed; }
		/** The number alone its words give, until it is asked again. */
		void GiveNumber(int32 InFigure)
		{
			bNamesNothing = true;
			Number = InFigure;
		}
		bool NamesNothing() const { return bNamesNothing; }
		int32 Message() const { return Shown; }
		int32 SkillName() const { return SkillNamed; }
		int32 Figure() const { return Number; }
		EAnswer Answer() const { return Given; }
		/** What its yes and no show: appearing, each chosen or taken, going. */
		int32 ChoicePicture() const { return Choice.Playing(); }

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		int32 Shown = -1, SkillNamed = -1, LineNamed = -1, Number = 0;
		bool bNoFirst = false, bNamesNothing = false;
		EAnswer Chosen = EAnswer::None, Given = EAnswer::None;
		/** The yes and the no, beside the question's own panel. */
		FScreenSprite Choice;
	};
}
