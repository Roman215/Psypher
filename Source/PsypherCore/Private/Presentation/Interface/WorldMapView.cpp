#include "Presentation/Interface/WorldMapView.h"

#include "Presentation/Interface/InterfaceLines.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MapView = 0x39, OverView = 0x3A;
		/** Frames its words take to come and to go. */
		constexpr int32 WordsFade = 16;
		constexpr float WordsScale = 0.6f, AsideScale = 0.5f;

		/** The chapter played, alone, with the two buttons that change it, and the last one; the books' names. */
		constexpr std::size_t OnlyChapter = 0x92, AnyChapter = 0x93, LastChapter = 0x94, BookNames = 0x349;
		/** The buttons, and with the one to the village. */
		constexpr std::size_t Buttons = 0x32B, VillageButtons = 0x32C;
		/** Before the place the story is in, and after the name of one that may be gone to. */
		constexpr std::size_t StoryIsHere = 0x97, FoesLevel = 0x98;

		namespace Parameter
		{
			constexpr std::size_t Chapter = 0x1638, Help = 0x163A, Destination = 0x163C;
		}

		std::array<float, 2> PlaceAt(const FRefinedParameters& Parameters, std::size_t Across)
		{
			return {Parameters.Float(Across), Parameters.Float(Across + 1)};
		}
	}

	FWorldMapView::FWorldMapView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet)
		: Artwork(InArtwork), Map(World.Carry<FSpriteWidget>(Sheet, -1)),
		Marks([&]
		{
			std::array<FSpriteWidget*, FWorldMapScreen::Places> Made{};
			for (FSpriteWidget*& Mark : Made)
			{
				Mark = &World.Carry<FSpriteWidget>(Sheet, -1);
			}
			return Made;
		}()),
		Marker(World.Carry<FSpriteWidget>(Sheet, -1)), Frame(Over.Carry<FSpriteWidget>(Sheet, -1)),
		Chapter(Words(ETextAlignment::Start, WordsScale)), Help(Words(ETextAlignment::End, WordsScale)),
		Destination(Words(ETextAlignment::End, AsideScale)), Name(Words(ETextAlignment::Centre, WordsScale)),
		Level(Words(ETextAlignment::Start, AsideScale))
	{
		World.View = MapView;
		Over.View = OverView;
		// How wide the chapter may stand, by the language.
		Chapter.MostWidth = Artwork.Language == ELanguage::French ? 200.0f : Artwork.Language == ELanguage::German ? 250.0f
			: 300.0f;
	}

	FTextWidget& FWorldMapView::Words(ETextAlignment Across, float Scale)
	{
		FTextWidget& Made = Over.Carry<FTextWidget>(Artwork, EGameFont::A);
		Made.Across = Across;
		Made.Down = ETextAlignment::Centre;
		Made.bShadow = true;
		Made.SetScale(Scale);
		Made.Colour.FadeAlphaTo(0, 0);
		Made.Colour.FadeAlphaTo(0xFF, WordsFade);
		return Made;
	}

	void FWorldMapView::Tell(const FWorldMapScreen::FTold& Told, const FRefinedParameters& Parameters, int32 Character)
	{
		const std::array<FLineFilling, 2> Book{Artwork.Line(BookNames + static_cast<std::size_t>(Character)), Told.Chapter};
		Chapter.SetText(FillLine(Artwork.Line(Told.Reached < 2 ? OnlyChapter
			: Told.Chapter == FStory::LastChapter ? LastChapter : AnyChapter), Book));
		Chapter.Position = PlaceAt(Parameters, Parameter::Chapter);
		Help.SetText(Artwork.Line(Told.bVillageOpen ? VillageButtons : Buttons));
		Help.Position = PlaceAt(Parameters, Parameter::Help);

		// What is told beside the name stands at its ends.
		Name.SetText(Artwork.Line(static_cast<std::size_t>(Told.Name)));
		Name.Position = PlaceAt(Parameters, Parameter::Destination);
		const float Half = Name.Width() * Name.Scale[0] * 0.5f;
		Destination.SetText(Told.bStoryHere ? Artwork.Line(StoryIsHere) : std::string_view());
		Destination.Position = {Name.Position[0] - Half, Name.Position[1]};
		const FLineFilling Foes = Told.Level.value_or(0);
		Level.SetText(Told.Level ? FillLine(Artwork.Line(FoesLevel), {&Foes, 1}) : std::string());
		Level.Position = {Name.Position[0] + Half, Name.Position[1]};
	}

	void FWorldMapView::Follow(const FWorldMapScreen& Screen, const FRefinedParameters& Parameters, int32 Character)
	{
		if (!Screen.Running())
		{
			return;
		}
		Map.Change(Screen.MapPicture());
		Map.Position = Screen.Pan();
		Map.SetScale(Screen.Zoom());
		for (std::size_t Index = 0; Index < Marks.size(); ++Index)
		{
			const FWorldMapScreen::FMark& Mark = Screen.Marks()[Index];
			Marks[Index]->bHidden = Mark.Animation < 0;
			if (0 <= Mark.Animation)
			{
				Marks[Index]->Change(Mark.Animation);
			}
			Marks[Index]->Position = Mark.Place;
		}
		Marker.Change(Screen.Marker());
		Marker.Position = Screen.MarkerPlace();
		Frame.Change(Screen.FrameAnimation());
		Tell(Screen.Told(), Parameters, Character);
		if (Screen.Closing() && !bLeaving)
		{
			bLeaving = true;
			for (FTextWidget* Each : {&Chapter, &Help, &Destination, &Name, &Level})
			{
				Each->Colour.FadeAlphaTo(0, WordsFade);
			}
		}
	}

	void FWorldMapView::Draw(FDisplayList& List)
	{
		World.Draw(List);
		Over.Draw(List);
	}

	void FWorldMapView::Step()
	{
		World.Step();
		Over.Step();
	}
}
