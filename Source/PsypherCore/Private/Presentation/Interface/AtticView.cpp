#include "Presentation/Interface/AtticView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 SignView = 46, PlateView = 61;
		constexpr int32 WindowComesIn = 10;

		/** The chair's name and the shelf's, where they stand, and how near she must be. */
		constexpr std::size_t ChairLine = 0x359, ShelfLine = 0x358;
		constexpr std::array<float, 2> OverChair{50.0f, -180.0f};
		constexpr float SignReach = 100.0f;

		/** The plate of a story, that of the last battles, the first book's figure and its mark in their order. */
		constexpr int32 StoryPanel = 0x330, BattlesPanel = 0x336, FirstFigure = 0x331, FirstMark = 0x338;
		constexpr float MarkStep = 25.0f;

		/** How far a story has been read: in its chapter, in the prologue, in the last; and read again. */
		constexpr std::size_t InChapter = 0x35A, InPrologue = 0x35B, InLast = 0x35C, Again = 0x35D, AgainFromLast = 0x35E;
		constexpr int32 LastChapter = 7;

		namespace Parameter
		{
			/** Where each part stands and its scale: the figure's (and as the first mark), the words' most width, the chapter,
			 * the place, the level, the gold, the time (and the last battles' time). */
			constexpr std::size_t ShelfName = 1612, Figure = 6520, MarksAt = 6523, WordsWidth = 6526, Chapter = 6527, Place = 6530,
				Level = 6533, Gold = 6536, Time = 6539, BattlesTime = 6542;
		}

		void PlaceBy(FWidget& Part, const FRefinedParameters& Parameters, std::size_t First)
		{
			Part.Position = {Parameters.Float(First), Parameters.Float(First + 1)};
			Part.SetScale(Parameters.Float(First + 2));
		}

		/** A number with noughts before it, to take so many places. */
		std::string Noughts(int32 Number, std::size_t Places)
		{
			const std::string Digits = std::to_string(Number);
			return std::string(Digits.size() < Places ? Places - Digits.size() : 0, '0') + Digits;
		}
	}

	std::string ChapterLine(const FInterfaceArtwork& Artwork, const FBookStanding& Book)
	{
		const auto Fill = [&Artwork](std::size_t Line, std::initializer_list<FLineFilling> Fillings)
		{
			return FillLine(Artwork.Line(Line), std::span(Fillings.begin(), Fillings.size()));
		};
		if (Book.Played != Book.Furthest)
		{
			return Book.Furthest == LastChapter ? Fill(AgainFromLast, {Book.Played}) : Fill(Again, {Book.Furthest, Book.Played});
		}
		if (Book.Played == 0)
		{
			return Fill(InPrologue, {});
		}
		return Book.Played == LastChapter ? Fill(InLast, {Book.Act}) : Fill(InChapter, {Book.Played, Book.Act});
	}

	std::string TimeLine(uint32 Frames)
	{
		constexpr float FramesPerSecond = 59.94f;
		const int32 Seconds = static_cast<int32>(static_cast<float>(Frames) / FramesPerSecond);
		return Noughts(Seconds / 3600 % 100, 3) + ":" + Noughts(Seconds / 60 % 60, 2) + ":" + Noughts(Seconds % 60, 2);
	}

	std::string PanelTimeLine(uint32 Frames)
	{
		const int32 Seconds = static_cast<int32>(Frames / 60);
		return Noughts(Seconds / 3600, 3) + ":" + Noughts(Seconds / 60 % 60, 2) + ":" + Noughts(Seconds % 60, 2);
	}

	FAtticView::FShade::FShade() : FTimedWidget(900) {}

	void FAtticView::FShade::Follow(const FInterfaceFrame& Frame)
	{
		FTimedWidget::Follow(ShownByPlay({Frame.Player, Frame.Objects, Frame.Screens}), WindowComesIn);
	}

	void FAtticView::FSign::Show(const void* InThing, std::string_view Line, std::array<float, 2> At)
	{
		Plate->Position = {std::trunc(At[0]), At[1]};
		Plate->bHidden = false;
		if (Of != InThing)
		{
			Of = InThing;
			Plate->SetName(Line, false);
			Plate->Unfold();
		}
	}

	void FAtticView::FSign::Hide()
	{
		Plate->bHidden = true;
		Of = nullptr;
	}

	FAtticView::FAtticView(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork)
	{
		for (FSign* Sign : {&Thing, &Chair, &Shelf})
		{
			Sign->Plate = &Shade.Carry<FNamePlate>(Artwork);
			Sign->Plate->View = SignView;
			Sign->Hide();
		}
		Plate = &Shade.Carry<FWidget>();
		Plate->View = PlateView;
		Plate->bHidden = true;
		Panel = &Plate->Carry<FSpriteWidget>(Artwork, StoryPanel);
		for (std::size_t Index = 0; Index < Marks.size(); ++Index)
		{
			Marks[Index] = &Plate->Carry<FSpriteWidget>(Artwork, FirstMark);
			Marks[Index]->Position = {0.0f, static_cast<float>(Index) * MarkStep};
		}
		for (FTextWidget** Words : {&Chapter, &Place})
		{
			*Words = &Plate->Carry<FTextWidget>(Artwork, EGameFont::A);
		}
		for (FTextWidget** Figure : {&Level, &Gold, &Time})
		{
			*Figure = &Plate->Carry<FTextWidget>(Artwork, EGameFont::C);
			(*Figure)->Across = (*Figure)->Down = ETextAlignment::Centre;
		}
	}

	void FAtticView::FollowPlace(FSign& Sign, bool bNamed, std::size_t Line, std::array<float, 2> At, float PlayerX)
	{
		const float Away = std::fabs(PlayerX - At[0]);
		const bool bOpen = Sign.Of != nullptr ? Away <= SignReach : Away < SignReach;
		if (bNamed && bOpen)
		{
			Sign.Show(&Sign, Artwork.Line(Line), At);
		}
		else
		{
			Sign.Hide();
		}
	}

	void FAtticView::FollowStory(const FBookStanding& Book, const FRefinedParameters& Parameters)
	{
		const bool bStory = 1 <= Book.Played && 1 <= Book.Act;
		Chapter->bHidden = Place->bHidden = !bStory;
		if (bStory)
		{
			Chapter->SetText(ChapterLine(Artwork, Book));
			Place->SetText(0 <= Book.Place ? Artwork.Line(static_cast<std::size_t>(Book.Place)) : std::string_view());
		}
		Chapter->MostWidth = Place->MostWidth = Parameters.Float(Parameter::WordsWidth);
		Level->SetText(PaddedNumber(Book.Level + 1, 2));
		Gold->SetText(Noughts(Book.Gold, 6) + "G");
		PlaceBy(*Chapter, Parameters, Parameter::Chapter);
		PlaceBy(*Place, Parameters, Parameter::Place);
		PlaceBy(*Level, Parameters, Parameter::Level);
		PlaceBy(*Gold, Parameters, Parameter::Gold);
	}

	void FAtticView::FollowBook(const FAttic& Attic, const FRefinedParameters& Parameters)
	{
		Plate->bHidden = !Attic.Plate || *Attic.Plate == AtticBooks::Endings;
		if (Plate->bHidden)
		{
			return;
		}
		const int32 Number = *Attic.Plate;
		const FBookStanding& Book = Attic.Standing[static_cast<std::size_t>(Number)];
		const bool bBattles = Number == AtticBooks::LastBattles;
		Panel->Change(bBattles ? BattlesPanel : StoryPanel);
		for (std::size_t Index = 0; Index < Marks.size(); ++Index)
		{
			const int32 Ordered = Attic.Order[Index];
			Marks[Index]->bHidden = bBattles ? Ordered < 0 : Index != 0;
			if (!Marks[Index]->bHidden)
			{
				Marks[Index]->Change(bBattles ? FirstMark + Ordered : FirstFigure + Number);
			}
		}
		PlaceBy(*Marks[0], Parameters, bBattles ? Parameter::MarksAt : Parameter::Figure);
		for (FTextWidget* Words : {Chapter, Place, Level, Gold})
		{
			Words->bHidden = bBattles;
		}
		if (!bBattles)
		{
			FollowStory(Book, Parameters);
		}
		Time->SetText(TimeLine(Book.Frames));
		PlaceBy(*Time, Parameters, bBattles ? Parameter::BattlesTime : Parameter::Time);
	}

	void FAtticView::Follow(const FAttic& Attic, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Shade.Follow(Frame);
		if (0 <= Attic.Name.Line)
		{
			Thing.Show(Attic.Name.Thing, Artwork.Line(static_cast<std::size_t>(Attic.Name.Line)), Attic.Name.Place);
		}
		else
		{
			Thing.Hide();
		}
		const float PlayerX = Frame.Player.Body.Motion.Position[0];
		FollowPlace(Chair, Attic.bNamesPlaces, ChairLine, {Attic.Chair[0] + OverChair[0], Attic.Chair[1] + OverChair[1]}, PlayerX);
		FollowPlace(Shelf, Attic.bNamesPlaces && 0 < Attic.Shelved, ShelfLine,
			{Parameters.Float(Parameter::ShelfName), Parameters.Float(Parameter::ShelfName + 1)}, PlayerX);
		FollowBook(Attic, Parameters);
	}

	void FAtticView::Draw(FDisplayList& List) { Shade.Draw(List); }
	void FAtticView::Step() { Shade.Step(); }
}
