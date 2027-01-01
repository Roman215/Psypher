#include "Games/RefinedStageScene.h"

#include "Formats/BookPages.h"
#include "Formats/BookScript.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		const std::string Scripts = "ArchiveViewer/";

		std::string ArtworkFile(int32 Number)
		{
			const std::string Written = std::to_string(Number);
			return "GUI/HD_" + std::string(2 - std::min<std::size_t>(Written.size(), 2), '0') + Written + "p.ftx";
		}

		/** The Ancient Manuscript's pile of pages asks for the picture of plain vellum, which its file has only an empty place for: it is
		 * seen through as a page turns. The manuscript's own paper has every part where the plain one has it. */
		void MakePileWhole(std::string_view File, std::vector<FTexture>& Pictures)
		{
			constexpr std::string_view Manuscript = "GUI/HD_ArchiveFrame00b.ftx";
			constexpr std::size_t Plain = 3, Own = 4;
			constexpr uint32 Empty = 4;
			if (File == Manuscript && Own < Pictures.size() && Pictures[Plain].Width <= Empty) { Pictures[Plain] = Pictures[Own]; }
		}
	}

	std::optional<FError> FRefinedStageScene::ReadShelf(const FGameFiles& Files)
	{
		if (!StageObjects)
		{
			return std::nullopt;
		}
		FStageScreens& Screens = StageObjects->Objects().Screens;
		Presentation::FShelfArtwork& Art = StageObjects->Books().Art;
		FBookshelfScreen* Shelf = Screens.Shelf.get();
		FBookReading* Reading = Screens.Reading();
		FArtworksScreen* Artworks = Shelf != nullptr ? Shelf->Artworks() : nullptr;
		LetGoOfBooks(Art, Screens);
		if (Shelf != nullptr && Game && (Attic != nullptr || IsAway()))
		{
			// What she reads out of the books' stories is read in all of them.
			const FInventoryProgress& Read = StageObjects->Player()->Progress;
			for (int32 Place = 0; Place < FBookshelfScreen::Places; ++Place)
			{
				uint8& Standing = Game->Progress.TextFound[static_cast<std::size_t>(Place)];
				Standing = FBookshelfScreen::IsNew(Game->Progress, Place) ? Read.TextFound[static_cast<std::size_t>(Place)] : Standing;
			}
		}

		if (Shelf != nullptr && Shelf->WantsSheet())
		{
			const auto Sprites = Animations.Load(Files, "GUI/REHD_Archive_00.mbs");
			if (!Sprites) { return Sprites.Error(); }
			const auto Picture = ScenePictures.Load(Files, "GUI/HD_Archive_00.ftx");
			if (!Picture) { return Picture.Error(); }
			Art.Shelf = {*Sprites, *Picture, Heard()};
			Shelf->SetSheet(*Sprites);
		}
		if (Screens.TextPage != nullptr && !Art.UnderPage)
		{
			const auto Picture = ScenePictures.Load(Files, "GUI/HD_Bookshelf.ftx");
			if (!Picture) { return Picture.Error(); }
			Art.UnderPage = *Picture;
		}
		if (Artworks != nullptr && Artworks->Wants())
		{
			const auto Picture = ScenePictures.Load(Files, ArtworkFile(Artworks->Picture()));
			if (!Picture) { return Picture.Error(); }
			if (Art.Artwork && *Art.Artwork != *Picture)
			{
				ScenePictures.Drop(*Art.Artwork);
			}
			Art.Artwork = *Picture;
			Artworks->BeginShowing();
		}
		return Reading != nullptr && !Reading->IsRead() ? ReadBook(Files, *Reading, Art) : std::nullopt;
	}

	void FRefinedStageScene::LetGoOfBooks(Presentation::FShelfArtwork& Art, const FStageScreens& Screens)
	{
		const auto Drop = [this](std::optional<uint32>& Set, bool bShown)
		{
			if (Set && !bShown)
			{
				ScenePictures.Drop(*Set);
				Set.reset();
			}
		};
		Drop(Art.UnderPage, Screens.TextPage != nullptr);
		Drop(Art.Artwork, Screens.Shelf != nullptr && Screens.Shelf->Artworks() != nullptr);
		if (Screens.Shelf == nullptr && Art.Shelf)
		{
			ScenePictures.Drop(Art.Shelf->Picture);
			Art.Shelf.reset();
		}
		if (Screens.Reading() == nullptr)
		{
			for (const auto& Sheet : Art.Books)
			{
				ScenePictures.Drop(Sheet.Sheet.Picture);
			}
			Art.Books.clear();
		}
	}

	std::optional<FError> FRefinedStageScene::ReadBook(const FGameFiles& Files, FBookReading& Reading, Presentation::FShelfArtwork& Art)
	{
		if (ShelfScripts.empty())
		{
			const auto Listed = Files.Read(Scripts + "ArchiveListBookShelf.txt");
			if (!Listed) { return Listed.Error(); }
			ShelfScripts = ReadBookshelfList(*Listed);
		}
		const auto Entry = static_cast<std::size_t>(Reading.Entry());
		if (ShelfScripts.size() <= Entry)
		{
			return MakeError("The bookshelf's list does not have the book asked for");
		}
		const auto Bytes = Files.Read(Scripts + ShelfScripts[Entry]);
		if (!Bytes) { return Bytes.Error(); }
		const auto Script = ReadBookScript(*Bytes);
		if (!Script) { return Script.Error(); }
		auto Pages = ReadBookPages(*Script);
		if (!Pages) { return Pages.Error(); }

		const auto Load = [&](const FBookArt& Of) -> std::optional<FError>
		{
			if (Of.Sprites.empty() || Art.Of(Of) != nullptr)
			{
				return std::nullopt;
			}
			const auto Sprites = Animations.Load(Files, Of.Sprites);
			if (!Sprites) { return Sprites.Error(); }
			const auto Picture = ScenePictures.Load(Files, Of.Picture);
			if (!Picture) { return Picture.Error(); }
			if (Round.Options.Port.Mends(EPortFix::WholePages)) { MakePileWhole(Of.Picture, ScenePictures.Sets[*Picture]); }
			Art.Books.push_back({Of.Sprites, Of.Picture, {*Sprites, *Picture, Heard()}});
			return std::nullopt;
		};
		if (auto Failed = Load(Pages->Paper)) { return Failed; }
		for (const FBookPage& Page : Pages->Pages)
		{
			for (const FBookPart& Part : Page.Parts)
			{
				if (auto Failed = Load(Part.Art)) { return Failed; }
			}
		}
		const Presentation::FSpriteSheet* Paper = Art.Of(Pages->Paper);
		Reading.Begin(std::move(*Pages), Paper != nullptr ? Paper->Sprites : nullptr);
		return std::nullopt;
	}
}
