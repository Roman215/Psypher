#include "Presentation/Interface/TrophyNotice.h"

#include "Formats/Png.h"
#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteDraw.h"
#include "Text/PortLines.h"
#include "Text/TextDecoding.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		/** As the PS3 lays its notices out on a picture of 1920 x 1080: where the box's corner stands from the middle, its size
		 * and how much each line past two adds to it; the cup in it, and its shadow; the words. */
		constexpr std::array<float, 2> BoxCorner{320.0f, -459.0f}, BoxOfTwoLines{540.0f, 110.0f};
		constexpr float CupAt = 55.0f, CupSize = 80.0f, ShadowOff = 3.0f, WordsAt = 110.0f, WordsWidth = 410.0f;
		constexpr float LetterSize = 21.0f, LineHeight = 28.0f;
		constexpr uint8 ShadowDark = 0x60;
		/** The words are drawn finer than they stand, so that a larger picture than the PS3's keeps them sharp, with room about
		 * them for what reaches over. */
		constexpr float Finer = 2.0f, Room = 4.0f;

		/** Plain dress: the box's colour, as dark and as clear as the PS3's. */
		constexpr std::array<uint8, 4> PlainBox{0x3C, 0x3F, 0x42, 0xDC};

		constexpr std::size_t UsualLines = 2;
		/** How large the game's own pictures of its trophies are. */
		constexpr float TrophyTexels = 240.0f;

		enum EPicture : int32 { Box, Cup, Words };

		/** How clear one is that stands for so many frames, of them those it comes and goes in. */
		uint8 ClearnessAt(int32 Clock, int32 Stands, int32 Fades)
		{
			return static_cast<uint8>(std::max(std::min({Clock + 1, Stands - Clock, Fades}), 0) * 0xFF / Fades);
		}

		/** A box drawn from a picture whose middle is stretched, its edges as they are; or from none. */
		class FNoticeBox final : public FWidget
		{
		public:
			FNoticeBox(const std::array<float, 2>& InSize, std::optional<FTextureReference> InPicture, float InTexels)
				: Size(InSize), Picture(InPicture), Texels(InTexels) {}

		protected:
			void DrawOwn(FDisplayList& List, const FPlaced& At) override
			{
				const float Edge = Picture ? Texels * 0.5f : 0.0f;
				const std::array<float, 4> Across{0.0f, Edge, Size[0] - Edge, Size[0]}, Down{0.0f, Edge, Size[1] - Edge, Size[1]};
				const std::array<float, 4> Texel{0.0f, Edge, Edge, Texels};
				std::vector<FShapeVertex> Corners;
				for (std::size_t Row = 0; Row < 3; ++Row)
				{
					for (std::size_t Column = 0; Column < 3; ++Column)
					{
						if (Across[Column] < Across[Column + 1] && Down[Row] < Down[Row + 1])
						{
							Corners.push_back({{Across[Column], Down[Row], 0.0f}, At.Colour, {Texel[Column], Texel[Row]}});
							Corners.push_back({{Across[Column + 1], Down[Row + 1], 0.0f}, At.Colour, {Texel[Column + 1], Texel[Row + 1]}});
						}
					}
				}
				FShapeDrawItem Item;
				Item.World = At.World;
				Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
				Item.Flags = ShapeDrawFlags::Bilinear;
				Item.Vertices = Corners;
				Item.Texture = Picture;
				List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Item);
			}

		private:
			std::array<float, 2> Size;
			std::optional<FTextureReference> Picture;
			float Texels;
		};

		const FTrueTypeFont& FaceOf(std::span<const FTrueTypeFont> Faces, char32_t Letter)
		{
			const auto Found = std::ranges::find_if(Faces, [Letter](const FTrueTypeFont& Face) { return Face.Has(Letter); });
			return Found != Faces.end() ? *Found : Faces.front();
		}

		float WidthOf(std::span<const FTrueTypeFont> Faces, std::u32string_view Text, float Size)
		{
			float Width = 0.0f;
			for (const char32_t Letter : Text)
			{
				Width += FaceOf(Faces, Letter).Advance(Letter, Size);
			}
			return Width;
		}

		std::vector<std::u32string> WordsOf(const FTrophy& Trophy, const FNoticeDress& Dress)
		{
			std::vector<std::u32string> Lines = BreakLines(Dress.Faces, Dress.Earned, LetterSize, WordsWidth);
			const std::vector<std::u32string> Name = BreakLines(Dress.Faces, Trophy.Name, LetterSize, WordsWidth);
			Lines.insert(Lines.end(), Name.begin(), Name.end());
			return Lines;
		}

		std::array<float, 2> WordsSize(std::size_t Lines) { return {WordsWidth + Room * 2.0f, LineHeight * static_cast<float>(Lines)}; }

		/** White letters as clear as their pixels are covered. */
		FTexture DrawWords(const std::vector<std::u32string>& Lines, std::span<const FTrueTypeFont> Faces)
		{
			const std::array<float, 2> Size = WordsSize(Lines.size());
			FCoverage Covered(static_cast<int32>(Size[0] * Finer), static_cast<int32>(Size[1] * Finer));
			const float Letters = LetterSize * Finer, Height = LineHeight * Finer;
			for (std::size_t Line = 0; Line < Lines.size(); ++Line)
			{
				const FTrueTypeFont& First = Faces.front();
				const float Base = Height * static_cast<float>(Line) + (Height + First.Ascent(Letters) - First.Descent(Letters)) * 0.5f;
				float At = Room * Finer;
				for (const char32_t Letter : Lines[Line])
				{
					const FTrueTypeFont& Face = FaceOf(Faces, Letter);
					Face.Draw(Letter, Letters, At, Base, Covered);
					At += Face.Advance(Letter, Letters);
				}
			}
			FTexture Drawn;
			Drawn.Format = ETextureFormat::Rgba8;
			Drawn.Width = static_cast<uint32>(Covered.Width);
			Drawn.Height = static_cast<uint32>(Covered.Height);
			std::vector<uint8>& Bytes = Drawn.Levels.emplace_back(Covered.Pixels.size() * 4, uint8{0xFF});
			for (std::size_t Pixel = 0; Pixel < Covered.Pixels.size(); ++Pixel)
			{
				Bytes[Pixel * 4 + 3] = static_cast<uint8>(std::lround(std::clamp(Covered.Pixels[Pixel], 0.0f, 1.0f) * 255.0f));
			}
			return Drawn;
		}

		/** The numbers the PS3's system has for its languages. */
		uint32 SystemLanguage(ELanguage Language)
		{
			switch (Language)
			{
			case ELanguage::French: return 2;
			case ELanguage::Spanish: return 3;
			case ELanguage::German: return 4;
			case ELanguage::Italian: return 5;
			case ELanguage::Japanese: return 0;
			case ELanguage::Chinese: return 10;
			default: return 1;
			}
		}
	}

	std::vector<std::u32string> BreakLines(std::span<const FTrueTypeFont> Faces, std::string_view Text, float Size, float Width)
	{
		const std::string Bytes(Text);
		std::vector<std::u32string> Lines(1);
		std::u32string Word;
		const auto PutWord = [&]
		{
			std::u32string& Line = Lines.back();
			if (Line.empty() || WidthOf(Faces, Line + U' ' + Word, Size) <= Width)
			{
				Line += Line.empty() ? Word : U' ' + Word;
			}
			else
			{
				Lines.push_back(Word);
			}
			Word.clear();
		};
		for (int32 At = 0; At < static_cast<int32>(Bytes.size()); ++At)
		{
			const char32_t Letter = TextDecoding::DecodeCharacter(Bytes, At, ETextDecoding::Utf8, nullptr);
			if (Letter == U' ')
			{
				PutWord();
			}
			else if (Letter != 0)
			{
				Word += Letter;
			}
		}
		PutWord();
		return Lines;
	}

	TResult<FNoticeDress> FNoticeDress::Read(PlayStation3::FSystemFiles Files, ELanguage Language)
	{
		const auto Resource = PlayStation3::FSystemResource::Open(std::move(Files.Resource));
		if (!Resource) { return Resource.Error(); }
		FNoticeDress Dress;
		auto Picture = Resource->Picture("tex_notification");
		if (!Picture) { return Picture.Error(); }
		Dress.Box = std::move(*Picture);
		constexpr std::array<std::string_view, 4> Grades{"platinum", "gold", "silver", "bronze"};
		for (std::size_t Grade = 0; Grade < Grades.size(); ++Grade)
		{
			auto Made = Resource->Picture("tex_notification_trophy_" + std::string(Grades[Grade]));
			if (!Made) { return Made.Error(); }
			Dress.Cups[Grade] = std::move(*Made);
		}
		auto Earned = Resource->Message("msg_trophy_obtain", SystemLanguage(Language));
		if (!Earned) { return Earned.Error(); }
		Dress.Earned = std::move(*Earned);
		auto Chime = Resource->Sound("snd_trophy");
		if (!Chime) { return Chime.Error(); }
		Dress.Chime = std::move(*Chime);
		for (std::vector<uint8>* const File : {&Files.Letters, &Files.MoreLetters})
		{
			auto Face = FTrueTypeFont::Open(std::move(*File));
			if (!Face) { return Face.Error(); }
			Dress.Faces.push_back(std::move(*Face));
		}
		return Dress;
	}

	TResult<std::vector<FTexture>> FTrophyNotice::PicturesOf(const FTrophy& Trophy, const FNoticeDress* Dress)
	{
		if (Dress != nullptr)
		{
			return std::vector<FTexture>{Dress->Box, Dress->Cups[static_cast<std::size_t>(Trophy.Grade)],
				DrawWords(WordsOf(Trophy, *Dress), Dress->Faces)};
		}
		auto Own = ReadPng(Trophy.Picture);
		if (!Own) { return Own.Error(); }
		return std::vector<FTexture>{std::move(*Own)};
	}

	void FTrophyNotice::BeginBox(std::size_t Lines)
	{
		BoxSize = {BoxOfTwoLines[0], BoxOfTwoLines[1] + LineHeight * static_cast<float>(std::max(Lines, UsualLines) - UsualLines)};
		Root.View = View;
		Root.Position = BoxCorner;
		Root.Colour.Now[3] = 0;
	}

	void FTrophyNotice::BeginPlain(int32 Line, std::string_view Name, std::optional<uint32> Picture, const std::array<float, 2>& Texels,
		const FInterfaceArtwork& Artwork)
	{
		BeginBox(UsualLines);
		Root.Carry<FNoticeBox>(BoxSize, std::nullopt, 0.0f).Colour.Now = PlainBox;
		if (Picture)
		{
			auto& Own = Root.Carry<FPictureWidget>(std::array<float, 2>{CupSize, CupSize});
			Own.Position = {CupAt, CupAt};
			Own.Picture = *Picture;
			Own.Texels = Texels;
		}
		const std::array<std::string_view, UsualLines> Told{Artwork.Letters.PortLine(Artwork.Language, Line), Name};
		for (std::size_t Row = 0; Row < Told.size(); ++Row)
		{
			auto& Written = Root.Carry<FTextWidget>(Artwork, EGameFont::A);
			Written.SetText(Told[Row]);
			Written.SetSize(LineHeight);
			Written.Down = ETextAlignment::Centre;
			Written.MostWidth = WordsWidth;
			Written.Position = {WordsAt, BoxSize[1] * 0.5f + LineHeight * (static_cast<float>(Row) - 0.5f)};
		}
	}

	FTrophyNotice::FTrophyNotice(int32 Line, std::string_view Name, std::optional<uint32> Picture, const std::array<float, 2>& Texels,
		const FInterfaceArtwork& Artwork, int32 Stood)
		: Clock(Stood)
	{
		BeginPlain(Line, Name, Picture, Texels, Artwork);
	}

	FTrophyNotice::FTrophyNotice(const FTrophy& Trophy, uint32 Pictures, const FNoticeDress* Dress, const FInterfaceArtwork& Artwork,
		int32 Stood)
		: Clock(Stood)
	{
		if (Dress == nullptr)
		{
			BeginPlain(PortLine::TrophyEarned, Trophy.Name, Pictures, {TrophyTexels, TrophyTexels}, Artwork);
			return;
		}
		const std::size_t Lines = WordsOf(Trophy, *Dress).size();
		BeginBox(Lines);
		const float Middle = BoxSize[1] * 0.5f;
		Root.Carry<FNoticeBox>(BoxSize, FTextureReference{Pictures, Box}, static_cast<float>(Dress->Box.Width));
		const FTexture& Grade = Dress->Cups[static_cast<std::size_t>(Trophy.Grade)];
		for (const bool bShadow : {true, false})
		{
			auto& Drawn = Root.Carry<FPictureWidget>(std::array<float, 2>{CupSize, CupSize});
			Drawn.Picture = Pictures;
			Drawn.Index = Cup;
			Drawn.Texels = {static_cast<float>(Grade.Width), static_cast<float>(Grade.Height)};
			const float At = CupAt + (bShadow ? ShadowOff : 0.0f);
			Drawn.Position = {At, At};
			if (bShadow)
			{
				Drawn.Colour.Now = {0, 0, 0, ShadowDark};
			}
		}
		const std::array<float, 2> Size = WordsSize(Lines);
		auto& Written = Root.Carry<FPictureWidget>(Size);
		Written.Picture = Pictures;
		Written.Index = Words;
		Written.Texels = {Size[0] * Finer, Size[1] * Finer};
		Written.Position = {WordsAt - Room + Size[0] * 0.5f, Middle};
	}

	void FTrophyNotice::SetUpView(FDisplayList& List)
	{
		FViewSettings& Settings = List.Settings[View];
		SetViewport(Settings, 0.0f, 0.0f, List.Screen.Width, RefinedScreenHeight);
		Settings.Order = static_cast<uint32>(ELayerOrder::Ascending);
		SetProjection(Settings, RefinedProjection(List.Screen.Width, RefinedScreenHeight, false));
		SetView(Settings, Simulation::FMatrix44::Identity());
	}

	void FTrophyNotice::Draw(FDisplayList& List)
	{
		Root.Colour.Now[3] = ClearnessAt(Clock, Stands, Fades);
		Root.Draw(List);
	}

	void FToldLine::Draw(FDisplayList& List, const FInterfaceArtwork& Artwork, bool bBelowNotice) const
	{
		constexpr float BoxHeight = 64.0f, Edge = 30.0f, Between = 20.0f;
		FTextWidget Says(Artwork, EGameFont::A);
		Says.SetText(Artwork.Letters.PortLine(Artwork.Language, Line));
		Says.SetSize(LineHeight);
		Says.Across = Says.Down = ETextAlignment::Centre;
		Says.Position = {0.0f, BoxHeight * 0.5f};
		const float Width = Says.Width() * Says.Scale[0] + 2.0f * Edge;
		FNoticeBox Under({Width, BoxHeight}, std::nullopt, 0.0f);
		Under.Colour.Now = PlainBox;
		Under.Position = {-Width * 0.5f, 0.0f};
		FWidget Root;
		Root.View = FTrophyNotice::View;
		Root.Position = {0.0f, BoxCorner[1] + (bBelowNotice ? BoxOfTwoLines[1] + Between : 0.0f)};
		Root.Colour.Now[3] = ClearnessAt(Clock, Stands, Fades);
		Root.Draw(List);
		Under.Draw(List, &Root);
		Says.Draw(List, &Root);
	}
}
