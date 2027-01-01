#include "Presentation/Interface/BookView.h"

#include <algorithm>
#include <utility>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 BookLayer = 0x42;
		/** What lies under the paper, and what tells of the pages over it all. */
		constexpr int32 UnderPaper = -1, OverAll = 10;
		constexpr int32 ComesIn = 10;
		constexpr std::array<uint8, 4> Ink{0x50, 0x32, 0x14, 0x00};
		/** Where a frame's words begin in it; the Chinese ones at its edge. */
		constexpr std::array<float, 2> WordsFrom{3.0f, 7.0f};
		/** A letter is so much wider than the book tells. */
		constexpr float LetterWide = 1.25f;

		constexpr int32 Arrow = 0x1D8;
		constexpr float ArrowScale = 0.7f, ArrowsDown = 242.0f, ArrowOn = 447.0f, ArrowBack = 348.0f, ArrowBackNear = 378.0f;
		constexpr std::array<float, 2> NumberPlace{440.0f, 230.0f};
		/** The Chinese one stands about a middle: so far left of that place, by the count's digits. */
		constexpr float NumberMiddle = 248.0f, NumberLeft = 25.0f, LongNumberLeft = 39.0f;
		/** So many pages are told of in more digits. */
		constexpr int32 LongCount = 10;

		Simulation::FMatrix44 OnPaper(const std::array<std::array<float, 2>, 3>& Corners, const std::array<float, 2>& Area)
		{
			const auto& [First, Across, Under] = Corners;
			Simulation::FMatrix44 Out = Simulation::FMatrix44::Identity();
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Out.Rows[0][Axis] = (Across[Axis] - First[Axis]) / Area[0];
				Out.Rows[1][Axis] = (Under[Axis] - First[Axis]) / Area[1];
				Out.Rows[3][Axis] = First[Axis];
			}
			return Out;
		}
	}

	const FSpriteSheet* FShelfArtwork::Of(const FBookArt& Art) const
	{
		const auto Found = std::ranges::find_if(Books, [&Art](const FBookSheet& Book)
		{
			return Book.Sprites == Art.Sprites && Book.Picture == Art.Picture;
		});
		return Found != Books.end() ? &Found->Sheet : nullptr;
	}

	FBookView::FBookView(const FInterfaceArtwork& InArtwork, const FShelfArtwork& InArt, const FBookReading& Reading)
		: Artwork(InArtwork), Art(InArt), Number(InArtwork, EGameFont::A), On(InArtwork, Arrow), Back(InArtwork, Arrow)
	{
		if (const FSpriteSheet* Sheet = Art.Of(Reading.Book().Paper))
		{
			Paper = std::make_unique<FSpriteWidget>(*Sheet, Reading.PaperPlays());
			Paper->View = BookLayer;
			// A note laid on the page is a layer up in its keyframes, and its words come over it; so with all of a book's sprites.
			Paper->KeepInView();
		}
		Number.Across = ETextAlignment::End;
		Number.Position = NumberPlace;
		if (Artwork.Language == ELanguage::Chinese)
		{
			const bool bLong = LongCount <= Reading.PageCount();
			Number.SetText(bLong ? "10/10" : "8/8");
			Number.Position = {NumberPlace[0] - (bLong ? LongNumberLeft : NumberLeft) + Number.Width() / 2.0f, NumberMiddle};
			Number.Down = ETextAlignment::Centre;
		}
		On.Position = {ArrowOn, ArrowsDown};
		Back.Position = {Reading.PageCount() < LongCount ? ArrowBackNear : ArrowBack, ArrowsDown};
		Back.Mirror(true);
		On.SetScale(ArrowScale);
		Back.SetScale(ArrowScale);
		for (FWidget* Told : {static_cast<FWidget*>(&Number), static_cast<FWidget*>(&On), static_cast<FWidget*>(&Back)})
		{
			Told->View = BookLayer;
			Told->Layer = OverAll;
		}
	}

	std::unique_ptr<FSpriteWidget> FBookView::Picture(const FSpriteSheet* Sheet, const std::string& Animation, bool bFades) const
	{
		auto Shown = std::make_unique<FSpriteWidget>(Sheet != nullptr ? *Sheet : FSpriteSheet{}, -1);
		Shown->Restart(Shown->Named(Animation));
		Shown->View = BookLayer;
		Shown->KeepInView();
		if (bFades)
		{
			Shown->Colour.Now[3] = 0;
			Shown->Colour.FadeAlphaTo(0xFF, ComesIn);
		}
		return Shown;
	}

	FBookView::FFrame& FBookView::FrameOf(const FBookPage& Page, int32 Index)
	{
		const auto At = static_cast<std::size_t>(Index);
		if (Frames.size() <= At)
		{
			Frames.resize(At + 1);
		}
		FFrame& Frame = Frames[At];
		if (Frame.Place == nullptr)
		{
			const FBookFrame& Laid = Page.Frames[At];
			Frame.Area = Laid.Letters.Area();
			Frame.Place = std::make_unique<FWidget>();
			Frame.Place->View = BookLayer;
			Frame.Place->Layer = Laid.Order;
		}
		return Frame;
	}

	bool FBookView::Make(const FBookReading& Reading, std::size_t Index)
	{
		const FBookPage& Page = Reading.Book().Pages[static_cast<std::size_t>(Reading.Page())];
		const FBookPart& Part = Page.Parts[Index];
		const bool bHolds = Reading.Holds();
		switch (Part.Kind)
		{
		case FBookPart::EKind::Text:
		{
			if (!Reading.Lies()) { return false; }
			FFrame& Frame = FrameOf(Page, Part.Frame);
			if (Frame.Words != nullptr) { return true; }
			const FBookLetters& Letters = Part.Letters;
			Frame.Words = std::make_unique<FTextWidget>(Artwork, Letters.bFirstFont ? EGameFont::A : EGameFont::B);
			FTextWidget& Laid = *Frame.Words;
			Laid.LetterSpace = static_cast<float>(Letters.ApartAcross);
			Laid.LineGap = static_cast<float>(Letters.ApartDown);
			Laid.Blend = Letters.Blend;
			Laid.Across = Letters.bCentred ? ETextAlignment::Centre : ETextAlignment::Start;
			Laid.Position = {(Letters.bCentred ? Frame.Area[0] / 2.0f : 0.0f) + (Artwork.Language == ELanguage::Chinese ? 0.0f : WordsFrom[0]), WordsFrom[1]};
			Laid.SetLetters(static_cast<float>(Letters.Across) * LetterWide, static_cast<float>(Letters.Down));
			Laid.SetText(Part.Words);
			// A frame shows nothing beyond its edges; some books count on it.
			std::array<float, 4> Edges{};
			for (const std::size_t Axis : {0u, 1u})
			{
				Edges[Axis] = -Laid.Position[Axis] / Laid.Scale[Axis];
				Edges[Axis + 2] = (Frame.Area[Axis] - Laid.Position[Axis]) / Laid.Scale[Axis];
			}
			Laid.Cut = Edges;
			Laid.Colour.Now = Ink;
			Laid.Colour.FadeAlphaTo(0xFF, ComesIn);
			return true;
		}
		case FBookPart::EKind::Picture:
		{
			if (!Reading.Lies()) { return false; }
			FFrame& Frame = FrameOf(Page, Part.Frame);
			Frame.Pictures.push_back(Picture(Art.Of(Part.Art), Part.Art.Animation, !bHolds));
			Frame.Pictures.back()->Position = Part.Place;
			return true;
		}
		case FBookPart::EKind::Overlap:
		{
			FOver& Laid = Over[Index];
			if (Laid.Picture != nullptr) { return true; }
			const bool bWaits = Part.Art.IsOfSprites(Reading.Book().Paper) && !Part.bCutOut && !bHolds;
			if (bWaits && !Reading.Lies()) { return false; }
			Laid = {Part.Art.Animation, Picture(Art.Of(Part.Art), Part.Art.Animation, bWaits)};
			Laid.Picture->Position = Part.Place;
			return true;
		}
		case FBookPart::EKind::Shadow:
			if (Paper != nullptr)
			{
				FOver& Laid = Over[Index];
				Laid.Picture = Picture(Art.Of(Reading.Book().Paper), {}, !bHolds);
				Laid.Picture->Restart(Reading.PaperPlays());
				Laid.Picture->Layer = UnderPaper;
				Laid.Picture->HideTracks();
				Laid.Picture->ShowTrack(Part.Track);
				Paper->ShowTrack(Part.Track, false);
			}
			return true;
		}
		return true;
	}

	void FBookView::Turn(const FBookReading& Reading)
	{
		const std::vector<FBookPage>& Pages = Reading.Book().Pages;
		const FBookPage& From = Pages[static_cast<std::size_t>(Reading.PageBefore())];
		const FBookPage& To = Pages[static_cast<std::size_t>(Reading.Page())];
		const std::vector<int32>& Kept = Reading.PageBefore() < Reading.Page() ? To.Kept : From.Kept;
		for (std::size_t Index = 0; Index < Frames.size(); ++Index)
		{
			Frames[Index].Pictures.clear();
			if (std::ranges::find(Kept, static_cast<int32>(Index)) == Kept.end())
			{
				Frames[Index] = {};
			}
		}

		// A picture both pages have goes on from where it stands, but for the paper's own.
		std::vector<FOver> Had = std::exchange(Over, {});
		Over.resize(To.Parts.size());
		for (std::size_t Index = 0; Index < To.Parts.size(); ++Index)
		{
			const FBookPart& Part = To.Parts[Index];
			if (Part.Kind != FBookPart::EKind::Overlap
				|| (Kept.empty() && !Part.bCutOut && Part.Art.IsOfSprites(Reading.Book().Paper)))
			{
				continue;
			}
			const auto Same = std::ranges::find_if(Had, [&Part](const FOver& One)
			{
				return One.Picture != nullptr && One.Animation == Part.Art.Animation;
			});
			if (Same != Had.end())
			{
				Over[Index] = std::move(*Same);
				Over[Index].Picture->Position = Part.Place;
			}
		}
		if (Paper != nullptr)
		{
			Paper->Restart(Reading.PaperPlays());
		}
		Made = 0;
	}

	void FBookView::Follow(const FBookReading& Reading)
	{
		if (Reading.PageCount() == 0)
		{
			return;
		}
		if (std::exchange(Turned, Reading.Turns()) != Reading.Turns())
		{
			Turn(Reading);
		}
		const FBookPage& Page = Reading.Book().Pages[static_cast<std::size_t>(Reading.Page())];
		Over.resize(Page.Parts.size());
		while (Made < Page.Parts.size() && Make(Reading, Made))
		{
			++Made;
		}
		for (std::size_t Index = 0; Index < Frames.size(); ++Index)
		{
			if (Frames[Index].Place != nullptr)
			{
				const auto Corners = Reading.FrameCorners(static_cast<int32>(Index));
				Frames[Index].Place->bHidden = !Corners;
				if (Corners)
				{
					Frames[Index].Place->Outright = OnPaper(*Corners, Frames[Index].Area);
				}
			}
		}
		const bool bSeveral = 1 < Reading.PageCount();
		Number.bHidden = !bSeveral;
		if (bSeveral)
		{
			Number.SetText(std::to_string(Reading.Page() + 1) + "/" + std::to_string(Reading.PageCount()));
		}
		On.bHidden = Reading.PageCount() <= Reading.Page() + 1;
		Back.bHidden = Reading.Page() == 0;
	}

	void FBookView::Draw(FDisplayList& List)
	{
		if (Paper != nullptr)
		{
			Paper->Draw(List);
		}
		for (FFrame& Frame : Frames)
		{
			if (Frame.Place == nullptr || Frame.Place->bHidden)
			{
				continue;
			}
			Frame.Place->Draw(List);
			for (const std::unique_ptr<FSpriteWidget>& Laid : Frame.Pictures)
			{
				Laid->Draw(List, Frame.Place.get());
			}
			if (Frame.Words != nullptr)
			{
				Frame.Words->Draw(List, Frame.Place.get());
			}
		}
		for (const FOver& Laid : Over)
		{
			if (Laid.Picture != nullptr)
			{
				Laid.Picture->Draw(List);
			}
		}
		Number.Draw(List);
		On.Draw(List);
		Back.Draw(List);
	}

	void FBookView::Step()
	{
		if (Paper != nullptr)
		{
			Paper->Step();
		}
		for (FFrame& Frame : Frames)
		{
			for (const std::unique_ptr<FSpriteWidget>& Laid : Frame.Pictures)
			{
				Laid->Step();
			}
			if (Frame.Words != nullptr)
			{
				Frame.Words->Step();
			}
		}
		for (const FOver& Laid : Over)
		{
			if (Laid.Picture != nullptr)
			{
				Laid.Picture->Step();
			}
		}
		Number.Step();
		On.Step();
		Back.Step();
	}
}
