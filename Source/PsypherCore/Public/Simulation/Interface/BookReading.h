#pragma once

#include "Formats/BookPages.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <optional>
#include <string>

namespace Psypher
{
	/**
	 * A book of the shelf being read: its pages turned on and back, each whole once its paper lies. It waits until the script
	 * its entry names has been read.
	 */
	class PSYPHERCORE_API FBookReading
	{
	public:
		/** The scripts a place on the shelf has: one for each of the first pages of it that are found. */
		static constexpr int32 Levels = 4;

		explicit FBookReading(int32 InEntry) : Asked(InEntry) {}

		/** Its script, by the shelf's list. */
		int32 Entry() const { return Asked; }
		bool IsRead() const { return Sequence.Steps()[0] != Awaits; }
		void Begin(FBookPages InBook, const FSpriteAnimationSet* Sprites);

		const FBookPages& Book() const { return Pages; }
		int32 PageCount() const { return static_cast<int32>(Pages.Pages.size()); }
		/** The page shown, and the one it was turned to from. */
		int32 Page() const { return Shown; }
		int32 PageBefore() const { return Before; }
		/** One of the two keeps a frame of the other: nothing on them comes in by fading. */
		bool Holds() const;
		/** Its paper has come to lie, and bears all that is on it. */
		bool Lies() const { return Pages.Pages.empty() || Paper.Marked(); }
		/** What its paper plays, and how often it has been turned. */
		int32 PaperPlays() const { return Paper.Playing(); }
		uint32 Turns() const { return TurnCount; }
		/** Where a frame of it lies on its paper: its first corner, the one across from it, and the one under it (none: the paper
		 * turns, and does not show it). */
		std::optional<std::array<std::array<float, 2>, 3>> FrameCorners(int32 Frame) const;

		/** It is to be put away, once the page lies; and it is. */
		void End() { bEnds = true; }
		bool Over() const { return bOver; }

		void Logic(const FScreenFrame& Frame);
		void Finish() { Paper.Step(); }

	private:
		enum EStep : uint16 { Awaits = 0, Shows = 1, Ends = 2 };

		void Show(const FScreenFrame& Frame);
		void Turn(int32 To);
		/** An animation of its paper's by name; -1: there is none. */
		int32 Named(const std::string& Name) const { return Paper.Picture().FindAnimation(Name); }

		int32 Asked;
		FTaskSequence Sequence;
		FBookPages Pages;
		FScreenSprite Paper;
		/** The paper's own animation, which those that turn it follow. */
		int32 Own = -1;
		int32 Shown = 0, Before = 0;
		uint32 TurnCount = 0;
		bool bEnds = false, bOver = false;
	};
}
