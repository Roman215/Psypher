#include "Presentation/Classic/ClassicTitleArt.h"

#include "Presentation/Interface/TitleWords.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		/** An item's parts: the strip behind it, a glow, then its ornaments and its word. */
		constexpr std::size_t BeforeWords = 2;
		/** An ornament is there twice on either side, once for its shadow. */
		constexpr std::ptrdiff_t OrnamentParts = 4;
		constexpr float StripMiddle = 119.5f, StripHeight = 27.0f, NarrowHeight = 19.0f;
		/** Where the ornaments stand beside the game's own words, and how near to a longer one's. */
		constexpr float OrnamentsAt = 98.2f, OrnamentsBeside = 14.0f;

		/** The words' letters by those of the font. */
		constexpr float LetterAcross = 0.33f, LetterDown = 0.355f, CapitalMiddle = 10.5f, WordMiddle = 119.5f, ShadowOff = 2.0f;

		constexpr FSpriteColour White{255, 255, 255, 255}, Black{0, 0, 0, 255};

		FSpriteColour Between(const FSpriteColour& From, const FSpriteColour& To, float Share)
		{
			const auto Mix = [Share](uint8 A, uint8 B)
			{ return static_cast<uint8>(std::lround(static_cast<float>(A) + (static_cast<float>(B) - static_cast<float>(A)) * Share)); };
			return {Mix(From.R, To.R), Mix(From.G, To.G), Mix(From.B, To.B), Mix(From.A, To.A)};
		}

		/** The frames an item is drawn by. */
		std::vector<std::size_t> FramesOf(const FSpriteAnimationSet& Set, const FClassicTitleItem& Item)
		{
			using enum FClassicTitleItem::EStage;
			std::vector<std::size_t> Found;
			for (const auto Stage : {Comes, Stands, Taken})
			{
				for (const bool bChosen : {true, false})
				{
					const auto Animation = std::ranges::find(Set.Animations, Item.Plays(Stage, bChosen), &FSpriteAnimation::Name);
					const int32 Track = bChosen ? Item.ChosenTrack : Item.RestTrack;
					if (Animation == Set.Animations.end() || Animation->Tracks <= Track) { continue; }
					const FSpriteSequence& Sequence = Set.Sequences[static_cast<std::size_t>(Animation->FirstSequence + Track)];
					for (std::size_t Key = Sequence.FirstKey; Key < static_cast<std::size_t>(Sequence.FirstKey + Sequence.Keys); ++Key)
					{
						const std::size_t Frame = Set.Keys[Key].Frame;
						if (BeforeWords < Set.Frames[Frame].Parts && std::ranges::find(Found, Frame) == Found.end()) { Found.push_back(Frame); }
					}
				}
			}
			return Found;
		}

		/** The strip of a frame made as narrow as the rows stand. */
		void Narrow(FSpriteAnimationSet& Set, std::size_t Frame)
		{
			FSpritePart& Strip = Set.Parts[Set.Frames[Frame].FirstPart];
			FSpritePointFan Fan = Set.PositionFans[Strip.Positions];
			for (FSpritePoint& Corner : Fan) { Corner.Y = StripMiddle + (Corner.Y - StripMiddle) * NarrowHeight / StripHeight; }
			Strip.Positions = static_cast<uint16>(Set.PositionFans.size());
			Set.PositionFans.push_back(Fan);
		}
	}

	FClassicTitleArt::FClassicTitleArt(const FSpriteAnimationSet& Title, const FGlyphTable& Font, ELanguage Language) : Own(Title), Words(Title)
	{
		using namespace ClassicTitleItems;
		for (const FClassicTitleItem& Item : {New, Load, Install, Mode})
		{
			for (const std::size_t Frame : FramesOf(Own, Item)) { Narrow(Own, Frame); }
		}
		Bars = Own;
		Dress(Font, New, PortLineIn(Language, PortLine::TitleContinue), {{{160, 232, 232, 255}, {48, 112, 136, 255}}});
		Dress(Font, Install, PortLineIn(Language, PortLine::TitleOptions), {{{128, 192, 96, 255}, {56, 104, 56, 255}}});
		Dress(Font, Mode, PortLineIn(Language, PortLine::TitleExit), {{{240, 160, 200, 255}, {136, 48, 96, 255}}});
	}

	void FClassicTitleArt::Dress(const FGlyphTable& Font, const FClassicTitleItem& Item, std::string_view Word, const FInk& Ink)
	{
		const FTitleLetters Letters{Font, LetterAcross, LetterDown, CapitalMiddle};
		const float OrnamentsFrom = std::max(Letters.WidthOf(Word) * 0.5f + OrnamentsBeside, OrnamentsAt);
		for (const std::size_t Frame : FramesOf(Bars, Item))
		{
			const auto First = Bars.Parts.begin() + static_cast<std::ptrdiff_t>(Bars.Frames[Frame].FirstPart);
			const auto End = First + Bars.Frames[Frame].Parts;
			const auto Extent = [this](const FSpritePart& Part)
			{
				const FSpritePointFan& Fan = Bars.TextureFans[Part.TextureCoordinates];
				const auto [Left, Right] = std::ranges::minmax(Fan, {}, &FSpritePoint::X);
				const auto [Top, Foot] = std::ranges::minmax(Fan, {}, &FSpritePoint::Y);
				return std::array{Left.X, Right.X, Top.Y, Foot.Y};
			};
			bool bRests = false;
			std::optional<std::size_t> Model;
			std::vector<FSpritePart*> Ornaments;
			// Where they begin beside the word, on its left and on its right: a shadow lies farther to the right than what throws it.
			std::array<float, 2> Beside{0.0f, 1000.0f};
			const auto InnerOf = [this](const FSpritePart& Part)
			{
				const auto [Left, Right] = std::ranges::minmax(Bars.PositionFans[Part.Positions], {}, &FSpritePoint::X);
				return 0.0f < Left.X ? Left.X : Right.X;
			};
			for (auto Part = First + BeforeWords; Part != End; ++Part)
			{
				if (std::count_if(First + BeforeWords, End, [&](const FSpritePart& Of) { return Extent(Of) == Extent(*Part); }) != OrnamentParts)
				{
					Model = static_cast<std::size_t>(Part - Bars.Parts.begin());
					Part->Flags |= SpritePartFlags::Hidden;
					continue;
				}
				// They are not to be seen beside a word that is not the one chosen.
				bRests = Bars.ColourFans[Part->Colours].front().A == 0;
				Ornaments.push_back(&*Part);
				const float Inner = InnerOf(*Part);
				float& Side = Beside[0.0f < Inner ? 1 : 0];
				Side = std::min(Side, Inner);
			}
			for (FSpritePart* const Part : Ornaments)
			{
				const float Off = 0.0f < InnerOf(*Part) ? OrnamentsFrom - Beside[1] : -OrnamentsFrom - Beside[0];
				FSpritePointFan Fan = Bars.PositionFans[Part->Positions];
				for (FSpritePoint& Corner : Fan) { Corner.X += Off; }
				Part->Positions = static_cast<uint16>(Bars.PositionFans.size());
				Bars.PositionFans.push_back(Fan);
			}
			Words.Frames[Frame].FirstPart = static_cast<uint32>(Words.Parts.size());
			Words.Frames[Frame].Parts = 0;
			if (!Model) { continue; }

			FSpritePart Like = Words.Parts[*Model];
			const FSpritePointFan Corners = Words.PositionFans[Like.Positions];
			const auto [Top, Foot] = std::ranges::minmax(Corners, {}, &FSpritePoint::Y);
			const float High = Top.Y, Tall = Foot.Y - Top.Y;
			const auto Paint = [&](const FSpriteColour& Head, const FSpriteColour& Under)
			{
				FSpriteColourFan Fan{};
				std::ranges::transform(Corners, Fan.begin(), [&](const FSpritePoint& Corner) { return Between(Head, Under, (Corner.Y - High) / Tall); });
				Like.Colours = static_cast<uint16>(Words.ColourFans.size());
				Words.ColourFans.push_back(Fan);
			};
			Paint(Black, Black);
			Letters.Write(Words, Like, Word, {ShadowOff, WordMiddle + ShadowOff});
			Paint(bRests ? Ink[0] : White, bRests ? Ink[1] : White);
			Letters.Write(Words, Like, Word, {0.0f, WordMiddle});
			Words.Frames[Frame].Parts = static_cast<uint16>(Words.Parts.size() - Words.Frames[Frame].FirstPart);
		}
	}
}
