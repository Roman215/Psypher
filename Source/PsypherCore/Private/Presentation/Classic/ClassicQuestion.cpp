#include "Presentation/Classic/ClassicQuestion.h"

#include <array>

namespace Psypher::Presentation
{
	namespace
	{
		/** A row's answer, and the sheet's messages: its words, and what it does. */
		struct FRowMessages
		{
			FClassicQuestion::EAnswer Answer;
			FClassicChoice::FRow Row;
		};
		using enum FClassicQuestion::EAnswer;
		constexpr FRowMessages GoingOn{GoesOn, {0x525, 0x528}}, Scene{EndsScene, {0x523, 0x526}};
		constexpr std::array StoryRows{GoingOn, Scene, FRowMessages{EndsAll, {0x524, 0x527}}};
		constexpr std::array ArchivedRows{GoingOn, FRowMessages{EndsAll, {0x529, 0x52A}}};
		constexpr std::array ToEndRows{GoingOn, Scene, FRowMessages{EndsAll, {0x529, 0x52A}}};

		std::span<const FRowMessages> RowsOf(FClassicQuestion::EKind Kind)
		{
			switch (Kind)
			{
			case FClassicQuestion::EKind::Archived: return ArchivedRows;
			case FClassicQuestion::EKind::ArchivedToEnd: return ToEndRows;
			default: return StoryRows;
			}
		}

		FClassicChoice::FAsked Asked(FClassicQuestion::EKind Kind)
		{
			FClassicChoice::FAsked Made;
			for (const FRowMessages& Of : RowsOf(Kind)) { Made.Rows.push_back(Of.Row); }
			Made.bPauseLeaves = true;
			return Made;
		}
	}

	FClassicQuestion::FClassicQuestion(const FLettering& Letters, const FSpriteSheet& Art, uint32 FontPicture,
		std::span<const std::string> Messages, EKind InKind)
		: Kind(InKind), Rows(FClassicPen(Letters, Art, FontPicture, Messages), Asked(InKind))
	{
	}

	FClassicQuestion::EAnswer FClassicQuestion::Answer() const
	{
		const int32 Taken = Rows.Choice.Answer();
		return Taken == FClassicChoice::LeftIt ? GoesOn : RowsOf(Kind)[static_cast<std::size_t>(Taken)].Answer;
	}
}
