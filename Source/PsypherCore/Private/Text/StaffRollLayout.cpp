#include "Text/StaffRollLayout.h"

#include "Simulation/Sprites/Sprite.h"

#include <optional>

namespace Psypher
{
	namespace
	{
		constexpr int32 FirstLetter = 0x20;
		constexpr float NoAdvance = -100000.0f;
		/** Where a line's centre stands until it is known. */
		constexpr float UnsetCentre = 100000.0f;
		constexpr float Hundredth = 0.01f;
		constexpr std::size_t LongestNumber = 15;

		bool IsDigit(char Letter)
		{
			return Letter >= '0' && Letter <= '9';
		}

		/** The digits from At on as the game reads them (none: nothing), At moved past them. */
		TResult<std::optional<uint64>> ReadNumber(std::string_view Line, std::size_t& At)
		{
			std::optional<uint64> Number;
			std::size_t Digits = 0;
			while (At < Line.size() && IsDigit(Line[At]))
			{
				if (++Digits > LongestNumber)
				{
					return MakeError("staff roll: a code's number has more digits than the game reads");
				}
				Number = Number.value_or(0) * 10 + static_cast<uint64>(Line[At] - '0');
				++At;
			}
			return Number;
		}
	}

	TResult<FStaffRollFonts> MeasureStaffRollFonts(const FSpriteAnimationSet& Set)
	{
		if (Set.Animations.size() < FStaffRollFonts::Count)
		{
			return MakeError("staff roll: its sprite lacks the letter sets");
		}
		FStaffRollFonts Fonts;
		for (std::array<float, 256>& Advances : Fonts.Advances)
		{
			Advances.fill(NoAdvance);
		}

		// The roll measures once its sprite has loaded, which leaves the sprite playing: a start time then steps into the
		// animation, to the letter's own keyframe.
		Simulation::FSprite Sprite;
		Sprite.Set = &Set;
		Sprite.Flags = Simulation::SpriteFlags::Playing;
		for (std::size_t Font = 0; Font < FStaffRollFonts::Count; ++Font)
		{
			const FSpriteAnimation& Animation = Set.Animations[Font];
			const std::size_t Main = std::size_t{Animation.FirstSequence} + Animation.MainTrack;
			if (Main >= Set.Sequences.size())
			{
				return MakeError("staff roll: a letter set's sequence is past its sprite's");
			}
			const int32 Length = Set.Sequences[Main].Duration;
			for (int32 Character = FirstLetter; Character < 256 && Character - FirstLetter < Length; ++Character)
			{
				if (Sprite.SetAnimation(static_cast<int32>(Font), static_cast<float>(Character - FirstLetter), nullptr))
				{
					Sprite.Pose();
				}
				std::array<float, 4> Extent = {-NoAdvance, -NoAdvance, NoAdvance, NoAdvance};
				Sprite.MeasureBounds(Extent);
				Fonts.Advances[Font][static_cast<std::size_t>(Character)] = Extent[2];
			}
		}
		return Fonts;
	}

	TResult<FStaffRollLine> LayOutStaffRollLine(std::string_view Line, const FStaffRollFonts& Fonts)
	{
		FStaffRollLine Laid;
		Laid.Centre = UnsetCentre;
		float X = 0.0f;
		float Scale = 1.0f;
		uint32 Font = 0;
		std::size_t At = 0;
		while (At < Line.size())
		{
			const char Letter = Line[At];
			if (Letter != '@')
			{
				const int32 Character = static_cast<int8>(Letter);
				Laid.Letters.push_back({X, Scale, Character, Font});
				const float Advance =
					Font < FStaffRollFonts::Count && Character >= 0 ? Fonts.Advances[Font][static_cast<std::size_t>(Character)] : 0.0f;
				X = X + Scale * Advance;
				++At;
				continue;
			}

			const char Code = At + 1 < Line.size() ? Line[At + 1] : '\0';
			At += 2;
			if (Code == 'C')
			{
				Laid.Centre = X;
				continue;
			}
			if (Code == 'f')
			{
				Laid.bEnding = true;
				continue;
			}
			if (Code != 'A' && Code != 'F' && Code != 'I' && Code != 'S')
			{
				continue;
			}
			const TResult<std::optional<uint64>> Number = ReadNumber(Line, At);
			if (!Number)
			{
				return Number.Error();
			}
			const std::optional<uint64> Value = *Number;
			switch (Code)
			{
			case 'A':
				Laid.Picture = Value ? static_cast<int32>(*Value) : -1;
				break;
			case 'I':
				Laid.Decoration = Value ? static_cast<int32>(*Value) : -1;
				break;
			case 'F':
				Font = Value ? static_cast<uint32>(*Value) : 0;
				break;
			default:
			{
				const int32 Hundredths = Value ? static_cast<int32>(*Value) : 0;
				Scale = Hundredths == 0 ? 1.0f : static_cast<float>(Hundredths) * Hundredth;
				break;
			}
			}
		}
		if (Laid.Centre == UnsetCentre)
		{
			Laid.Centre = X * 0.5f;
		}
		return Laid;
	}
}
