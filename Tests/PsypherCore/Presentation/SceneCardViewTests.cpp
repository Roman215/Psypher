#include "Presentation/Interface/SceneCardView.h"

#include "Formats/RefinedParameters.h"
#include "Formats/SpriteAnimation.h"
#include "Games/GameFiles.h"
#include "Games/SceneResources.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/RoundStages.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	struct FCardArt
	{
		FSceneAnimations Animations;
		FRefinedParameters Parameters;
		FSpriteSheet Card, Interface;

		explicit FCardArt(EReleaseId Id)
		{
			const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
			if (!Release) { Tests::SkipTest("release not found in Games/"); }
			TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const auto Sheet = [&](std::string_view Path)
			{
				const auto Read = Animations.Load(*Files, Path);
				REQUIRE(Read);
				FSpriteSheet Made;
				Made.Sprites = *Read;
				Made.Picture = 1;
				return Made;
			};
			Card = Sheet(FSceneCardView::AnimationFile);
			Interface = Sheet("GUI/REHD_Interface.mbs");
			const auto Bytes = Files->Read("DbReg/DbReg.drg");
			REQUIRE(Bytes);
			TResult<FRefinedParameters> Read = ReadRefinedParameters(*Bytes, Files->Platform());
			REQUIRE(Read);
			Parameters = std::move(*Read);
		}
	};

	/** The frames a card takes until something holds. */
	template <typename FDone>
	int32 FramesUntil(FSceneCardView& View, FDisplayList& List, FDone&& Done)
	{
		int32 Frames = 0;
		while (!Done() && Frames < 1000)
		{
			View.Step();
			View.Draw(List);
			(void)List.FinishFrame();
			++Frames;
		}
		return Frames;
	}
}

TEST_CASE("A stage's card is its boss's, its home's by the chapter, or the story's place", "[SceneCardView]")
{
	const auto Is = [](const FCardStage& Stage, const FSceneCard& Card) { return StageCard(Stage) == std::optional(Card); };
	using enum ECardBefore;
	CHECK(Is({.Book = 0, .Chapter = 1, .bHome = true}, {"12", 0, 1, 1, Home}));
	CHECK(Is({.Book = 4, .Chapter = 7, .bHome = true}, {"04", 4, 7, 1, Home}));
	CHECK(Is({.Book = 0, .Chapter = 1}, {"13_3", 0, 1, 3, Stage}));
	CHECK(Is({.Book = 0, .Chapter = 0, .bLesson = true}, {"04_3", 0, 0, 2, Stage}));
	CHECK(Is({.Book = 2, .Chapter = 3, .bHome = true, .StageType = MapStageType::FirstCafe}, {"37", 2, 3, 1, Home}));
	CHECK(Is({.Book = 2, .Chapter = 3, .bHome = true, .StageType = MapStageType::LastCafe}, {"36", 2, 3, 1, Home}));
	// One boss has a place of its own in one book, and another in the others'.
	CHECK(Is({.Book = 4, .Chapter = 5, .Boss = 0x1E}, {"67", 4, 5, 5, Stage}));
	CHECK(Is({.Book = 1, .Chapter = 5, .Boss = 0x1E}, {"52", 1, 5, 5, Stage}));
	// A book's prologue has no home, nor any book an eighth chapter.
	CHECK_FALSE(StageCard({.Book = 0, .Chapter = 0, .bHome = true}));
	CHECK_FALSE(StageCard({.Book = 0, .Chapter = 8}));
	// A last battle's is its foe's place alone.
	CHECK_FALSE(StageCard({.Book = 5, .Chapter = 1}));
	CHECK(StageCard({.Book = 5, .Chapter = 3, .Boss = 0x1B})->Figure == 2);
	CHECK(StageCard({.Book = 5, .Chapter = 3, .Boss = 0x1B})->Chapter == 3);
}

TEST_CASE("Over a stage seen wide a home card stays one picture, whose edges and the black beside them go out as it grows and fades",
	"[Games][SceneCardView][WideView]")
{
	const FCardArt Art(EReleaseId::PlayStation4Europe);
	constexpr float WideScreen = 2520.0f, Whole = 1050.0f, OriginalScreen = 800.0f;
	FDisplayList List;
	FSceneCardView Home(*StageCard({.Book = 0, .Chapter = 3, .bHome = true}), Art.Card, Art.Interface, Art.Parameters);
	REQUIRE(FramesUntil(Home, List, [&] { return Home.LetsBegin(); }) > 60);
	SetupRefinedViews(List, WideScreen);
	FSceneCardView::SetUpView(List);
	float Seen = 0.0f;
	int32 Black = 256, Frames = 0;
	for (; !Home.IsOver() && Frames < 100; ++Frames)
	{
		Home.Draw(List);
		FDisplayFrame Frame = List.FinishFrame();
		const auto& Items = Frame.Views()[FSceneCardView::View].Items;
		const std::size_t Drawn = Items.size();
		std::vector<FScissorItem> Cuts;
		int32 Beside = -1;
		for (const FDisplayItem& Item : Items)
		{
			if (const auto* Cut = std::get_if<FScissorItem>(&Item); Cut != nullptr && Cut->Kind == static_cast<uint32>(EScissorKind::Units))
			{
				Cuts.push_back(*Cut);
			}
			if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item)) { Beside = Shape->Vertices[0].Colour[3]; }
			// Nothing of the card but under its own cut.
			if (std::holds_alternative<FSpriteDrawItem>(Item)) { REQUIRE((Cuts.size() == 1 || Cuts.size() == 3)); }
		}
		REQUIRE_FALSE(Cuts.empty());
		const FScissorItem& Card = Cuts.back();
		CHECK(Card.X == Card.Width * -0.5f);
		CHECK(Seen <= Card.Width);
		CHECK(std::min(OriginalScreen, Whole) <= Card.Width);
		CHECK(Card.Width <= Whole);
		CHECK((Cuts.size() == 1) == (Card.Width == Whole));
		if (Cuts.size() == 3)
		{
			CHECK(Cuts[0].X + Cuts[0].Width == Card.X);
			CHECK(Cuts[1].X == Card.X + Card.Width);
			CHECK(Beside <= Black);
			Black = Beside;
		}
		if (Frames == 0) { CHECK(Card.Width < OriginalScreen * 1.1f); }
		Seen = Card.Width;
		// Nor is any of it drawn on past the edges as what fills the original's screen is.
		Frame.RunOn(FSceneCardView::View);
		CHECK(Frame.Views()[FSceneCardView::View].Items.size() == Drawn);
		Home.Step();
	}
	CHECK(50 < Frames);
	CHECK(Seen == Whole);
	CHECK(Black < 256);
}

TEST_CASE("A home stage's card fades over the stage, any other's gives way to it", "[Games][SceneCardView]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const FCardArt Art(Id);
		FDisplayList List;
		FSceneCardView Home(*StageCard({.Book = 0, .Chapter = 1, .bHome = true}), Art.Card, Art.Interface, Art.Parameters);
		// Its words are the book's and the chapter's on either release.
		CHECK(Home.Plays(0) == "home");
		CHECK(Home.Plays(2) == "L_VALKYRIE_1");
		CHECK(FramesUntil(Home, List, [&] { return Home.LetsBegin(); }) > 60);
		CHECK_FALSE(Home.IsOver());
		CHECK(Home.Plays(0) == "home_1");
		CHECK(FramesUntil(Home, List, [&] { return Home.IsOver(); }) >= 60);

		FSceneCardView Stage(*StageCard({.Book = 3, .Chapter = 1}), Art.Card, Art.Interface, Art.Parameters);
		CHECK(Stage.Plays(0) == "battle");
		CHECK(Stage.Plays(2) != Home.Plays(2));
		CHECK(FramesUntil(Stage, List, [&] { return Stage.LetsBegin(); }) > 60);
		CHECK(Stage.IsOver());

		FSceneCardView Japanese(*StageCard({.Book = 0, .Chapter = 1, .bHome = true}), Art.Card, Art.Interface, Art.Parameters,
			ELanguage::Japanese);
		CHECK(Japanese.Plays(2) == "L_VALKYRIE");
	}
}

TEST_CASE("A place's name stands under its card where the picture's letters are another language's", "[Presentation][GameData]")
{
	CHECK(CardPlaceNumber("01") == 0);
	CHECK(CardPlaceNumber("04_3") == 6);
	CHECK(CardPlaceNumber("74") == 0x3C);
	CHECK(CardPlaceNumber("none") == 0);
	for (int32 Each = 0; Each < LanguageCount; ++Each) { CHECK(NamesCards(static_cast<ELanguage>(Each)) == (static_cast<ELanguage>(Each) == ELanguage::Chinese)); }

	const FCardArt Art(EReleaseId::PlayStation4Europe);
	const FCardCaption Name{"Ringford", FLettering(EReleaseId::PlayStation4Europe), 7};
	/** How bright the name is in each frame until the card is over. */
	const auto Lit = [&](const FSceneCard& Card, bool bCloses)
	{
		FDisplayList List;
		FSceneCardView View(Card, Art.Card, Art.Interface, Art.Parameters, ELanguage::Chinese, Name);
		if (bCloses) { View.Close(); }
		std::vector<int32> Alphas;
		while (!View.IsOver() && Alphas.size() < 1000)
		{
			View.Step();
			View.Draw(List);
			Alphas.push_back(0);
			const FDisplayFrame Frame = List.FinishFrame();
			for (const FDisplayItem& Item : Frame.Views()[FSceneCardView::View].Items)
			{
				if (const auto* const Text = std::get_if<FTextDrawItem>(&Item))
				{
					Alphas.back() = Text->Colour[3];
					CHECK(Text->Picture == 7u);
				}
			}
		}
		return Alphas;
	};
	// It comes 7 a frame, stands, and goes as the card may be left; before a stage it comes once the chapter's sign does.
	const std::vector<int32> Scene = Lit({"04_3", 0, 0, 0, ECardBefore::Scene}, true), Home = Lit(*StageCard({.Book = 0, .Chapter = 1, .bHome = true}), false);
	REQUIRE(60 < Scene.size());
	CHECK(Scene[0] == 7);
	CHECK(Scene[1] == 14);
	CHECK(std::ranges::find(Scene, 255) != Scene.end());
	CHECK(Scene.back() == 0);
	CHECK(Home[0] == 7);
	CHECK(Home.back() == 0);
	const std::vector<int32> Stage = Lit(*StageCard({.Book = 3, .Chapter = 1}), false);
	CHECK(Stage[0] == 0);
	CHECK(0 < std::ranges::max(Stage));
}

TEST_CASE("A scene's card stands a second at least, and goes once the scene is ready", "[Games][SceneCardView]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const FCardArt Art(Id);
		const FSceneCard Card{"04_3", 1, 3, 1};
		CHECK(SceneCardPicture(Card) == "GUI/HD_StageName04_3.ftx");
		FDisplayList List;
		{
			FSceneCardView View(Card, Art.Card, Art.Interface, Art.Parameters);
			View.Close();
			CHECK(FramesUntil(View, List, [&] { return View.HasBeenShown(); }) == 61);
			const int32 Leaves = FramesUntil(View, List, [&] { return View.IsOver(); });
			CHECK(Leaves > 10);
			CHECK(Leaves < 120);
		}
		// Not told that the scene is ready, it draws aside by itself and leaves the sign that all is being read.
		FSceneCardView View(Card, Art.Card, Art.Interface, Art.Parameters);
		CHECK(FramesUntil(View, List, [&] { return View.IsOver(); }) == 1000);
		View.Close();
		CHECK(FramesUntil(View, List, [&] { return View.IsOver(); }) == 12);
	}
}
