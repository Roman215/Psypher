#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <span>
#include <string>

namespace Psypher::Presentation
{
	/**
	 * What the start button asks while a scene of the story plays: whether it goes on, ends, or all of them do. A choice
	 * of a few rows, with a line of words under it on what the chosen row does.
	 */
	class FClassicQuestion
	{
	public:
		enum class EAnswer : uint8 { GoesOn, EndsScene, EndsAll };
		/** Of the story as it is told; of one scene out of the archive; of those that play on from one to the end. */
		enum class EKind : uint8 { Story, Archived, ArchivedToEnd };

		/** The Classic interface's art, the second font's picture and the messages of the game's own sheet. */
		PSYPHERCORE_API FClassicQuestion(const FLettering& Letters, const FSpriteSheet& Art, uint32 FontPicture,
			std::span<const std::string> Messages, EKind InKind = EKind::Story);

		/** A step of it; the number of the sound to be heard (none: 0). */
		int32 Step(const FLogicalInputs& Inputs) { return Rows.Step(FClassicAsks::Of(Inputs)); }
		/** Drawn, and a step of its animations and letters. */
		void Draw(FDisplayList& List) { Rows.Draw(List); }
		/** It has closed, the answer given; and the line under it as well, a moment later. */
		bool IsOver() const { return Rows.IsOver(); }
		bool IsGone() const { return Rows.IsGone(); }
		PSYPHERCORE_API EAnswer Answer() const;
		/** It can be answered. */
		bool IsOpen() const { return Rows.Choice.IsOpen(); }
		int32 Chosen() const { return Rows.Choice.Chosen(); }
		std::size_t RowCount() const { return Rows.Choice.RowCount(); }

	private:
		EKind Kind;
		FClassicToldChoice Rows;
	};
}
