#include "Formats/BookScript.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/GameSave.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;

	/** Alice in her attic, with a game's books on the shelf. */
	FRoundWalk InAttic(const FFoundRelease& Found, std::unique_ptr<FGameSave> Game)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		Walk.Scene->Play(std::move(Game));
		Walk.bWatchesScenes = true;
		const auto Failed = Walk.Scene->OpenAttic(*Walk.Files, Walk.Platform, false);
		INFO((Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
		Walk.ToAttic();
		return Walk;
	}

	FStageScreens& Screens(FRoundWalk& Walk) { return Walk.Scene->Objects()->Objects().Screens; }
	const Presentation::FBooksView& Shown(FRoundWalk& Walk) { return Walk.Scene->Objects()->Books(); }

	/** The letters drawn end at their frames' edges. */
	void CheckLetters(FRoundWalk& Walk, const FBookReading& Reading, const std::vector<int32>& Frames)
	{
		Presentation::FDisplayList List;
		Walk.Scene->Objects()->Books().Draw(List);
		const Presentation::FDisplayFrame Drawn = List.FinishFrame();
		constexpr std::size_t BookLayer = 0x42;
		// All of the book is in its own view, so that words come over the paper they are on.
		for (std::size_t View = BookLayer + 1; View < Drawn.Views().size(); ++View)
		{
			INFO("view " << View);
			CHECK(Drawn.Views()[View].Items.empty());
		}
		constexpr float Near = 0.001f;
		std::size_t Text = 0;
		for (const Presentation::FDisplayItem& Item : Drawn.Views()[BookLayer].Items)
		{
			const auto* Words = std::get_if<Presentation::FTextDrawItem>(&Item);
			// The last tells which page it is.
			if (Words == nullptr || Frames.size() <= Text)
			{
				continue;
			}
			const auto [First, Across, Under] = *Reading.FrameCorners(Frames[Text++]);
			const std::array<float, 2> X{Across[0] - First[0], Across[1] - First[1]}, Y{Under[0] - First[0], Under[1] - First[1]};
			const float Whole = X[0] * Y[1] - X[1] * Y[0];
			std::array<float, 4> Reach{1.0f, 1.0f, 0.0f, 0.0f};
			for (const Presentation::FTextGlyph& Glyph : Words->Glyphs)
			{
				for (const std::array<float, 2>& Corner : Glyph.Corners)
				{
					const auto& World = Words->World.Rows;
					const float AtX = Corner[0] * World[0][0] + Corner[1] * World[1][0] + World[3][0] - First[0];
					const float AtY = Corner[0] * World[0][1] + Corner[1] * World[1][1] + World[3][1] - First[1];
					const std::array<float, 2> In{(AtX * Y[1] - AtY * Y[0]) / Whole, (X[0] * AtY - X[1] * AtX) / Whole};
					Reach = {std::min(Reach[0], In[0]), std::min(Reach[1], In[1]), std::max(Reach[2], In[0]), std::max(Reach[3], In[1])};
				}
			}
			INFO("text " << Text << ": " << Reach[0] << " " << Reach[1] << " to " << Reach[2] << " " << Reach[3]);
			CHECK(-Near <= std::min(Reach[0], Reach[1]));
			CHECK(std::max(Reach[2], Reach[3]) <= 1.0f + Near);
		}
		CHECK(Text == Frames.size());
	}

	/** The page of a book that lies, with all that is on it. */
	void CheckPage(FRoundWalk& Walk, const std::string& Name)
	{
		const FBookReading& Reading = *Screens(Walk).Reading();
		const Presentation::FBookView& View = *Shown(Walk).Book();
		const FBookPages& Book = Reading.Book();
		const FBookPage& Page = Book.Pages[static_cast<std::size_t>(Reading.Page())];
		INFO(Name << ", page " << Reading.Page() + 1 << " of " << Reading.PageCount());
		CHECK(View.PartsMade() == Page.Parts.size());
		CHECK(0 <= Reading.PaperPlays());
		for (const FBookPart& Part : Page.Parts)
		{
			if (Part.Kind == FBookPart::EKind::Text)
			{
				const auto Frame = static_cast<std::size_t>(Part.Frame);
				INFO("frame " << Frame);
				REQUIRE(View.Words(Frame) != nullptr);
				CHECK(Reading.FrameCorners(Part.Frame));
				const Presentation::FTextWidget& Words = *View.Words(Frame);
				const std::array<float, 2> Area = View.FrameArea(Frame);
				CHECK(Words.Width() * Words.Scale[0] <= Area[0]);
			}
			else if (Part.Kind != FBookPart::EKind::Shadow)
			{
				INFO(Part.Art.Sprites << " " << Part.Art.Animation);
				const Presentation::FSpriteSheet* Sheet = Shown(Walk).Art.Of(Part.Art);
				REQUIRE(Sheet != nullptr);
				CHECK(std::ranges::any_of(Sheet->Sprites->Animations, [&Part](const FSpriteAnimation& Each) { return Each.Name == Part.Art.Animation; }));
			}
		}
		// Those of the page before that stay are among them; an empty one draws nothing.
		std::vector<int32> Lettered;
		for (std::size_t Frame = 0; Frame < Page.Frames.size(); ++Frame)
		{
			const Presentation::FTextWidget* Words = View.Words(Frame);
			if (Words != nullptr && 0.0f < Words->Width() && Words->Text().find_first_not_of("\r\n ") != std::string::npos)
			{
				Lettered.push_back(static_cast<int32>(Frame));
			}
		}
		std::ranges::stable_sort(Lettered, {}, [&Page](int32 Frame) { return Page.Frames[static_cast<std::size_t>(Frame)].Order; });
		CheckLetters(Walk, Reading, Lettered);
	}

	/** Every page of the open book, to its end and one back, each checked as its paper lies. */
	void LeafThrough(FRoundWalk& Walk, const std::string& Name)
	{
		const auto Reading = [&]() -> const FBookReading* { return Screens(Walk).Reading(); };
		const int32 Pages = Reading()->PageCount();
		REQUIRE(0 < Pages);
		const auto Lies = [&] { return Reading()->Lies(); };
		for (int32 Page = 0; Page < Pages; ++Page)
		{
			REQUIRE(Reading()->Page() == Page);
			REQUIRE(Walk.Until(Lies, 300));
			Walk.Run(1);
			CheckPage(Walk, Name);
			Walk.Run(1, {MenuRight});
			Walk.Run(3);
		}
		if (1 < Pages)
		{
			Walk.Run(1, {MenuLeft});
			REQUIRE(Walk.Until([&] { return Reading()->Page() == Pages - 2; }, 10));
			REQUIRE(Walk.Until(Lies, 300));
			Walk.Run(1);
			CheckPage(Walk, Name);
		}
	}
}

TEST_CASE("Every book of the shelf is leafed through to its end and back, each page whole as its paper lies", "[Games][GameData][Shelf]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = InAttic(Found, std::make_unique<FGameSave>());
	const TResult<std::vector<uint8>> Listed = Walk.Files->Read("ArchiveViewer/ArchiveListBookShelf.txt");
	REQUIRE(Listed);
	const std::vector<std::string> Names = ReadBookshelfList(*Listed);
	std::set<std::string> Seen;
	for (std::size_t Entry = 0; Entry < Names.size(); ++Entry)
	{
		if (!Seen.insert(Names[Entry]).second)
		{
			continue;
		}
		Screens(Walk).OpenTextPage(static_cast<int32>(Entry));
		const auto Reading = [&]() -> const FBookReading* { return Screens(Walk).Reading(); };
		REQUIRE(Walk.Until([&] { return Reading() != nullptr && Reading()->IsRead(); }, 10));
		INFO(Names[Entry]);
		LeafThrough(Walk, Names[Entry]);
		Walk.Run(90);
		Walk.Run(1, {MenuCancel});
		REQUIRE(Walk.Until([&] { return Screens(Walk).TextPage == nullptr; }, 60));
	}
	CHECK(Seen.size() == 121);
}

TEST_CASE("The book her first story leaves her is read over the stage to its last page, where a note with words comes over it", "[Games][GameData][Shelf]")
{
	const EReleaseId Id = GENERATE(EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America);
	const std::optional<FFoundRelease> Found = FindTestRelease(Id);
	if (!Found)
	{
		SkipTest("release not found in Games/");
	}
	FRoundWalk Walk = FRoundWalk::Begun(*Found, PlayerCharacter::Gwendolyn, 1);
	Walk.bWatchesScenes = true;
	REQUIRE_FALSE(Walk.Scene->PlayStory(*Walk.Files, Walk.Platform, 1));
	for (int32 Frames = 0; Frames < 900 && !Walk.Screens().Message.Waits(); ++Frames)
	{
		Walk.Scene->PassOverScenes();
		Walk.Run(1);
	}
	REQUIRE(Walk.Screens().Message.Waits());
	Walk.Run(60);
	Walk.Run(1, {MenuConfirm});
	const auto Reading = [&]() -> const FBookReading* { return Screens(Walk).Reading(); };
	REQUIRE(Walk.Until([&] { return Reading() != nullptr && Reading()->IsRead(); }, 60));
	CHECK(Reading()->PageCount() == 3);
	LeafThrough(Walk, "her first story's book");
	// On the last page the words of the two before stay, and the note's own come in whole.
	Walk.Run(1, {MenuRight});
	REQUIRE(Walk.Until([&] { return Reading()->Page() == 2 && Reading()->Lies(); }, 300));
	Walk.Run(30);
	for (std::size_t Frame = 0; Frame < 3; ++Frame)
	{
		INFO("frame " << Frame);
		const Presentation::FTextWidget* Words = Shown(Walk).Book()->Words(Frame);
		REQUIRE(Words != nullptr);
		CHECK(Words->Colour.Now[3] == 0xFF);
	}
}

TEST_CASE("Alice looks through the books on her shelf: the kinds, the books that are there, one read and the artworks", "[Games][GameData][Shelf]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Game = std::make_unique<FGameSave>();
	constexpr std::size_t Pictures = FInventoryProgress::Artworks;
	for (const std::size_t Place : {1u, 3u, 8u, 20u, 33u, 110u})
	{
		Game->Progress.TextFound[Place] = Place == 3 ? 2 : 1;
		Game->Progress.TextCopies[Place] = 1;
	}
	Game->Progress.TextFound[Pictures] = 1;
	FRoundWalk Walk = InAttic(Found, std::move(Game));
	const auto Shelf = [&] { return Screens(Walk).Shelf.get(); };
	const auto Name = [&] { return Shown(Walk).Shelf()->NameShown().Text(); };

	// At the shelf she is asked, and the shelf comes out of the dark with the first book there is.
	CHECK(Walk.Objects().Attic->Shelved == 7);
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 300));
	Walk.Player().Body.Motion.Position[0] = Walk.Objects().Parameters().Float(0x64E);
	Walk.Run(2);
	Walk.Run(1, {Up});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 900));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Shelf() != nullptr && Shelf()->Running(); }, 400));
	CHECK(Shelf()->Kind() == 0);
	CHECK(Shelf()->Chosen() == 1);
	CHECK(Shelf()->StandsOut() == 1);
	CHECK_FALSE(Name().empty());

	// Past those that are not there, round within the kind; then to the next kinds and to the last backwards.
	const auto Press = [&](ELogicalInput Input) { Walk.Run(1, {Input}); Walk.Run(40); };
	Press(MenuRight);
	CHECK(Shelf()->Chosen() == 3);
	Press(MenuRight);
	CHECK(Shelf()->Chosen() == 1);
	Press(MenuDown);
	CHECK(Shelf()->Chosen() == 1);
	Press(MenuNext);
	CHECK(Shelf()->Kind() == 1);
	CHECK(Shelf()->Chosen() == 8);
	CHECK(Shelf()->StandsOut() == 8);
	Press(MenuDown);
	CHECK(Shelf()->Chosen() == 20);
	Press(MenuUp);
	CHECK(Shelf()->Chosen() == 8);
	Press(MenuBack);
	Press(MenuBack);
	CHECK(Shelf()->Kind() == 4);
	CHECK(Shelf()->Chosen() == static_cast<int32>(Pictures));

	// The artworks go round, each behind the dark.
	Press(MenuConfirm);
	REQUIRE(Walk.Until([&] { return Shelf()->Artworks() != nullptr && Shelf()->Artworks()->Running(); }, 200));
	CHECK(Shelf()->Artworks()->Picture() == 0);
	CHECK(Shown(Walk).Art.Artwork.has_value());
	Walk.Run(1, {MenuLeft});
	REQUIRE(Walk.Until([&] { return Shelf()->Artworks()->Running(); }, 200));
	CHECK(Shelf()->Artworks()->Picture() == FArtworksScreen::Count - 1);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Shelf()->Artworks() == nullptr; }, 200));
	CHECK_FALSE(Shown(Walk).Art.Artwork.has_value());

	// A book read is no longer new, and from it she turns to the next of its kind.
	Press(MenuNext);
	REQUIRE(Shelf()->Chosen() == 1);
	Press(MenuConfirm);
	REQUIRE(Shelf()->Reading() != nullptr);
	CHECK(Shelf()->Reading()->Entry() == 1 * FBookReading::Levels);
	CHECK(Walk.Player().Progress.TextFound[1] == 2);
	REQUIRE(Walk.Until([&] { return Shelf()->Reading()->Lies(); }, 300));
	Walk.Run(1, {MenuNext});
	REQUIRE(Walk.Until([&] { return Shelf()->Reading() != nullptr && Shelf()->Reading()->Entry() == 3 * FBookReading::Levels; }, 60));
	REQUIRE(Walk.Until([&] { return Shelf()->Reading()->IsRead() && Shelf()->Reading()->Lies(); }, 300));
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Shelf()->Reading() == nullptr; }, 60));
	CHECK(Shelf()->Chosen() == 3);

	// She is asked before it closes, and stands at the shelf again; what she has read the game keeps.
	Walk.CloseShelf();
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic->Asked == EAtticScreen::None; }, 10));
	CHECK(Walk.Scene->PlayedGame()->Progress.TextFound[1] == 2);
	CHECK(Walk.Scene->PlayedGame()->Progress.TextFound[8] == 1);
	CHECK(Walk.Scene->PlayedGame()->Progress.TextFound[Pictures] == 2);
}

TEST_CASE("The pile of the Ancient Manuscript's pages is whole beneath the one that turns, unless its hole is to stay", "[Games][GameData][Shelf]")
{
	const EReleaseId Id = GENERATE(EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America);
	const bool bMends = GENERATE(true, false);
	const std::optional<FFoundRelease> Found = FindTestRelease(Id);
	if (!Found) { SkipTest("release not found in Games/"); }
	FRoundWalk Walk = InAttic(*Found, std::make_unique<FGameSave>());
	if (!bMends)
	{
		Walk.Scene->Objects()->Settings().Options.Port.Fixes = EFixesPreset::Original;
		Walk.Run(1);
	}
	constexpr int32 Manuscript = 4;
	Screens(Walk).OpenTextPage(Manuscript);
	const auto Reading = [&]() -> const FBookReading* { return Screens(Walk).Reading(); };
	REQUIRE(Walk.Until([&] { return Reading() != nullptr && Reading()->IsRead() && Reading()->Lies(); }, 300));
	REQUIRE(Reading()->PageCount() == 3);
	const Presentation::FSpriteSheet* const Paper = Shown(Walk).Art.Of(Reading()->Book().Paper);
	REQUIRE(Paper != nullptr);
	// What its paper is drawn from while a page turns.
	Walk.Run(1, {MenuRight});
	Walk.Run(4);
	std::set<uint32> Empty;
	constexpr std::size_t BookLayer = 0x42;
	constexpr uint32 PlaceHolder = 4;
	for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[BookLayer].Items)
	{
		const auto* const Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
		if (Sprite == nullptr || Sprite->Animation != Paper->Sprites || Sprite->Frames[1] == nullptr) { continue; }
		for (uint32 Index = 0; Index < Sprite->Frames[1]->Parts; ++Index)
		{
			const uint32 Texture = Paper->Sprites->Parts[Sprite->Frames[1]->FirstPart + Index].Texture;
			if (Walk.Scene->Pictures().Sets[Paper->Picture][Texture].Width <= PlaceHolder) { Empty.insert(Texture); }
		}
	}
	CHECK(Empty.empty() == bMends);
}

TEST_CASE("Her shelf pans across a wider window whole: no piece of it is drawn out past the original's screen", "[Games][GameData][Shelf][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Game = std::make_unique<FGameSave>();
	Game->Progress.TextFound.fill(1);
	Game->Progress.TextCopies.fill(1);
	FRoundWalk Walk = InAttic(Found, std::move(Game));
	Walk.Scene->SetWindow(21.0f / 9.0f);
	const auto Shelf = [&] { return Screens(Walk).Shelf.get(); };
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 300));
	Walk.Player().Body.Motion.Position[0] = Walk.Objects().Parameters().Float(0x64E);
	Walk.Run(2);
	Walk.Run(1, {Up});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Question.Running(); }, 900));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Shelf() != nullptr && Shelf()->Running(); }, 400));

	// Each kind in turn, and back past the first to the last: on no step of the pans is a piece of it cut at the original's edges, nor drawn
	// out past them. The light over it stands still.
	constexpr std::size_t ShelfView = 0x3F;
	constexpr uint16 ShelfItself = 0;
	const float Middle = Walk.Frame.Screen().Width * 0.5f, Half = Presentation::FScreenSpan::Usual * 0.5f;
	REQUIRE(Half < Middle);
	int32 AtEdges = 0, DrawnOut = 0, Pieces = 0, CutAtEdges = 0;
	for (const ELogicalInput Input : {MenuNext, MenuNext, MenuNext, MenuNext, MenuBack, MenuBack})
	{
		Walk.Run(1, {Input});
		for (int32 Step = 0; Step < 60; ++Step)
		{
			for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[ShelfView].Items)
			{
				if (const auto* Cut = std::get_if<Presentation::FScissorItem>(&Item))
				{
					const float Ends[]{Cut->X, Cut->X + Cut->Width};
					CutAtEdges = static_cast<int32>(std::ranges::count_if(Ends, [&](float End) { return std::fabs(std::fabs(End - Middle) - Half) < 1.0f; }));
				}
				else if (const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item))
				{
					DrawnOut += Sprite->World.Rows[0][0] < -4.0f ? 1 : 0;
					if (Sprite->Source.Sequence == ShelfItself)
					{
						++Pieces;
						AtEdges += CutAtEdges;
					}
				}
			}
			Walk.Run(1);
		}
	}
	CHECK(Shelf()->Kind() == 2);
	CHECK(Pieces > 0);
	CHECK(AtEdges == 0);
	CHECK(DrawnOut == 0);
}

TEST_CASE("Out of the pause menu the shelf comes behind leaves of her book, and gives the menu back as it goes", "[Games][GameData][Shelf]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Oswald, 1);
		Walk.Player().Progress.TextFound[7] = Walk.Player().Progress.TextCopies[7] = 1;
		const FPauseMenu& Pause = Walk.Screens().Pause;
		const auto Choosing = [&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; };
		Walk.Run(1, {ELogicalInput::Pause});
		REQUIRE(Walk.Until(Choosing, 300));
		for (int32 Presses = 0; Presses < FPauseMenu::ItemCount && Pause.Choice() != FPauseMenu::Texts; ++Presses)
		{
			Walk.Run(1, {MenuDown});
			Walk.Run(20);
		}
		Walk.Run(1, {MenuConfirm});
		const auto Shelf = [&] { return Screens(Walk).Shelf.get(); };
		REQUIRE(Walk.Until([&] { return Shelf() != nullptr; }, 60));
		REQUIRE(Walk.Until([&] { return Screens(Walk).Leaves.Goes(); }, 10));
		CHECK_FALSE(Pause.Hidden());
		REQUIRE(Walk.Until([&] { return Shelf()->Running(); }, 300));
		Walk.Run(1);
		CHECK(Pause.Hidden());
		CHECK_FALSE(Screens(Walk).Leaves.Goes());
		// None of the first kind is there: it stands at that kind's first place, and nothing can be taken.
		CHECK(Shelf()->Chosen() == 0);
		CHECK_FALSE(Shelf()->StandsOut());
		Walk.Run(1, {MenuConfirm});
		Walk.Run(20);
		CHECK(Shelf()->Reading() == nullptr);
		Walk.Run(1, {MenuNext});
		CHECK(Shelf()->Chosen() == 7);

		Walk.CloseShelf();
		REQUIRE(Walk.Until(Choosing, 10));
		CHECK_FALSE(Pause.Hidden());
		CHECK(Pause.Choice() == FPauseMenu::Texts);
	}
}

TEST_CASE("A text found is told of and then lies open over the stage, put away once it has been up a while", "[Games][GameData][Shelf]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	struct FText
	{
		int32 Item, Place;
	};
	// A recipe, which she holds up, and a story.
	const FText Text = GENERATE(FText{643, 102}, FText{704, 6});
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	REQUIRE(FInventoryProgress::TextPlace(Text.Item) == Text.Place);
	REQUIRE(Walk.Player().ReceiveItem(Text.Item, 0, Walk.Player().Body.Motion.Position));
	REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 600));
	const auto Page = [&] { return Screens(Walk).TextPage.get(); };
	Walk.Run(60);
	CHECK(Page() == nullptr);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Page() != nullptr && Page()->Running(); }, 60));
	CHECK(Page()->Shown());
	CHECK(Page()->Reading()->Entry() == Text.Place * FBookReading::Levels);
	// What was on the screen goes over 15 frames; she stands meanwhile, and no button puts the page away at once.
	CHECK(200 < Screens(Walk).CrossFade.Shown());
	Walk.Run(20);
	CHECK(Screens(Walk).CrossFade.Shown() == 0);
	CHECK(Shown(Walk).Art.UnderPage.has_value());
	Walk.Run(1, {MenuCancel});
	Walk.Run(60);
	REQUIRE(Page()->Running());
	Walk.Run(10);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Page() == nullptr; }, 30));
	Walk.Run(2);
	CHECK_FALSE(Walk.Objects().MenuAsked());
	CHECK_FALSE(Shown(Walk).Art.UnderPage.has_value());
}

TEST_CASE("What an event of a story leaves her is told of and read before the story goes on", "[Games][GameData][Shelf]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	struct FEvent
	{
		int32 Character, Number;
		std::vector<int32> Places;
	};
	const FEvent Event = GENERATE(FEvent{PlayerCharacter::Gwendolyn, 1, {42}}, FEvent{PlayerCharacter::Velvet, 22, {4, 5}});
	FRoundWalk Walk = FRoundWalk::Begun(Found, Event.Character, 1);
	Walk.bWatchesScenes = true;
	const bool bHadPages = GENERATE(false, true);
	constexpr int32 TextGot = 118, PageGot = 119;
	for (const int32 Place : Event.Places)
	{
		Walk.Player().Progress.TextCopies[static_cast<std::size_t>(Place)] = bHadPages ? 1 : 0;
	}
	REQUIRE_FALSE(Walk.Scene->PlayStory(*Walk.Files, Walk.Platform, Event.Number));
	const auto Page = [&] { return Screens(Walk).TextPage.get(); };
	for (const int32 Place : Event.Places)
	{
		INFO("place " << Place);
		const auto At = static_cast<std::size_t>(Place);
		for (int32 Frames = 0; Frames < 900 && !Walk.Screens().Message.Waits(); ++Frames)
		{
			Walk.Scene->PassOverScenes();
			Walk.Run(1);
		}
		REQUIRE(Walk.Screens().Message.Waits());
		CHECK(Walk.Screens().Message.Message() == (bHadPages ? PageGot : TextGot));
		CHECK(Walk.Scene->IsAway());
		CHECK(Page() == nullptr);
		Walk.Run(60);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Page() != nullptr && Page()->Running(); }, 60));
		CHECK(Page()->Reading()->Entry() / FBookReading::Levels == Place);
		CHECK(Walk.Player().Progress.TextCopies[At] == (bHadPages ? 2 : 1));
		REQUIRE(Walk.PutAwayPage());
	}
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 300));
	CHECK(Page() == nullptr);
	for (const int32 Place : Event.Places)
	{
		CHECK(Walk.Player().Progress.TextFound[static_cast<std::size_t>(Place)] != 0);
	}
}
