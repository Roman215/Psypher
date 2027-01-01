#include "Formats/AbilityTree.h"
#include "Formats/Fmbs.h"
#include "Formats/MessageSheet.h"
#include "Games/RefinedStageObjects.h"
#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/SkillScreenView.h"
#include "Presentation/Interface/TextPanels.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <functional>
#include <memory>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** Gwendolyn's first skill on her tree (its node FREE), and her weapon's, where the cursor starts. */
	constexpr int32 FreeSkill = 7, WeaponSkill = 0;
	constexpr int32 Prism = 0x266, ActivationLesson = 7;
	constexpr int32 FoundSkill = 0x75, Learned = 0x1AD, Raised = 0x1AE, AskRaise = 0x1AC, FewPhozons = 0x1A8;

	FSpriteAnimationSet Sprites(const FGameFiles& Files, std::string_view Path)
	{
		const auto File = Files.Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	}

	/** Gwendolyn's tree opened over a rest stage, stepped with the stage's screens, its buttons held as asked. */
	struct FTreePlay
	{
		FPlay Play;
		FAbilityTree Tree;
		FSpriteAnimationSet Common, Skills, Abilities;
		FSkillScreenSheets Sheets;
		FLogicalInputs Inputs;
		std::unique_ptr<FSkillScreen> Screen;

		FTreePlay(const FFoundRelease& Release, EReleaseId Id) : Play(FPlay::AtRest(Release, Id, 1885.0f))
		{
			auto Files = FGameFiles::Open(Release, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const auto File = Files->Read("ABILITY/OSE_GWENDLYN_P.OAB");
			REQUIRE(File);
			auto Read = ReadAbilityTree(*File, ReleasePlatform(Id));
			REQUIRE(Read);
			Tree = std::move(*Read);
			Common = Sprites(*Files, "GUI/REHD_SKILL_COMMON.mbs");
			Skills = Sprites(*Files, "GUI/REHD_SKILL_G.mbs");
			Abilities = Sprites(*Files, "GUI/REHD_VitalSkill_G.mbs");
			Sheets.Common = &Common;
			Sheets.Skills[0] = &Skills;
			Sheets.Abilities[0] = &Abilities;
		}

		FRefinedObjects& Objects() { return Play.Scene->Objects()->Objects(); }
		FRefinedPlayer& Player() { return Play.Player(); }
		const FStageScreens& Screens() { return Objects().Screens; }

		void Open(bool bInPlay)
		{
			FScreenFrame Frame{Objects().Screens, Objects(), Player(), Inputs};
			Screen = std::make_unique<FSkillScreen>(Tree, Sheets, Frame, bInPlay);
			Screen->Open();
		}

		void Run(int32 Frames, std::initializer_list<ELogicalInput> Held = {})
		{
			FLogicalInputs::FHeld Buttons;
			for (const ELogicalInput Input : Held)
			{
				Buttons.set(static_cast<std::size_t>(Input));
			}
			for (int32 Tick = 0; Tick < Frames; ++Tick)
			{
				Inputs.Advance(Buttons);
				FScreenFrame Frame{Objects().Screens, Objects(), Player(), Inputs};
				Screen->Logic(Frame);
				Objects().Screens.Logic(Objects(), Player(), Inputs);
				Screen->PosePictures();
				Screen->Finish();
				Objects().Screens.Finish();
			}
		}

		/** Frames run until what is waited for comes, a button tapped now and then. */
		bool Until(const std::function<bool()>& Come, std::optional<ELogicalInput> Tapped = {}, int32 Frames = 600)
		{
			for (int32 Tick = 0; Tick < Frames && !Come(); ++Tick)
			{
				Run(1, Tapped && Tick % 20 == 19 ? std::initializer_list<ELogicalInput>{*Tapped}
					: std::initializer_list<ELogicalInput>{});
			}
			return Come();
		}

		bool AtTree() const
		{
			return Screen->Running() && Screen->Sequence.Steps()[1] == FSkillScreen::AtTree &&
				Screen->Sequence.Steps()[2] == FSkillScreen::Browsing;
		}
	};

	/** What her tree is drawn from: the fonts, the system's and the abilities' lines, the screen's sheets (pictures 2
	 * to 4), its light lines' picture (5) and its font of skill names (6). */
	struct FTreeArtwork
	{
		std::vector<std::string> Lines, Abilities;
		Presentation::FInterfaceArtwork Artwork;
		Presentation::FSkillScreenArtwork Art;

		FTreeArtwork(const FFoundRelease& Release, FTreePlay& Tree)
		{
			auto Files = FGameFiles::Open(Release, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const auto ReadLines = [&](std::string_view Path)
			{
				const auto File = Files->Read(Path);
				REQUIRE(File);
				auto Sheet = ReadMessageSheet(*File, ReleasePlatform(EReleaseId::PlayStation4Europe));
				REQUIRE(Sheet);
				return std::move(Sheet->Messages);
			};
			Lines = ReadLines("msgsheet/SystemMsg.fms");
			Abilities = ReadLines("msgsheet/Ability.fms");
			for (const EGameFont Font : {EGameFont::A, EGameFont::B, EGameFont::C})
			{
				Artwork.Fonts[static_cast<std::size_t>(Font)] = {&GameFontTables(EReleaseId::PlayStation4Europe, Font), 1u};
			}
			Artwork.Lines = Lines;
			Artwork.AbilityLines = Abilities;
			Art.Common = {&Tree.Common, 2};
			Art.Skills[0] = {&Tree.Skills, 3};
			Art.Abilities[0] = {&Tree.Abilities, 4};
			Art.LightLine = 5;
			Art.NameFont = 6;
		}
		FTreeArtwork(const FTreeArtwork&) = delete;
		FTreeArtwork& operator=(const FTreeArtwork&) = delete;
	};
}

TEST_CASE("Her tree tells of a skill found as it opens, and teaches it for nothing", "[Games][Interface][Skills][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FTreePlay Tree(Found, Release);
	FInventoryProgress& Progress = Tree.Player().Progress;
	Progress.Acquired.Indexed[FreeSkill] = 0;
	Progress.Pending[FreeSkill] = 1;
	const uint32 Prisms = Tree.Player().Inventory.CountItem(Prism);

	Tree.Open(true);
	Tree.Run(2);
	const FMessageDialog& Message = Tree.Screens().Message;
	CHECK(Tree.Screen->Hidden());
	CHECK(Message.Message() == FoundSkill);
	CHECK(Message.Item() == SkillAcquisitionItem(FreeSkill));
	REQUIRE(Message.Picture());
	CHECK(Message.Picture()->bItemIcon);

	// Told, it fades in on the skill's item and learns it by itself.
	REQUIRE(Tree.Until([&] { return Tree.Screen->Running(); }, ELogicalInput::MenuConfirm));
	CHECK_FALSE(Tree.Screen->Hidden());
	REQUIRE(Tree.Screen->Chosen() != nullptr);
	CHECK(Tree.Screen->Chosen()->Skill == FreeSkill);
	REQUIRE(Tree.Until([&] { return Tree.Screen->Sequence.Steps()[1] == FSkillScreen::AtLearning; }));
	REQUIRE(Tree.Until([&] { return Message.Message() == Learned && !Message.Closed(); }));
	CHECK(Tree.Screen->Mode() == SkillScreenMode::Learning);
	CHECK(Message.SkillName() == Skills::LevelRecord(FreeSkill, 1)->Name);
	CHECK(Message.Lowered() == 80.0f);
	CHECK(Progress.Acquired.Indexed[FreeSkill] == 0);

	// Its links light, and it is learned: no prism is taken for a skill found.
	REQUIRE(Tree.Until([&] { return Tree.Screen->Mode() == SkillScreenMode::Learned; }, ELogicalInput::MenuConfirm));
	CHECK(Progress.Acquired.Indexed[FreeSkill] == 1);
	CHECK(Progress.Pending[FreeSkill] == 0);
	CHECK(Tree.Player().Inventory.CountItem(Prism) == Prisms);
	CHECK(Tree.Screen->Chosen()->Standing != ESkillStanding::Learnable);
	REQUIRE(Tree.Until([&] { return Tree.AtTree(); }));
}

TEST_CASE("A page after a title's stands on the messages' own panel, without the glow and the picture of the one before", "[Games][Interface][GameData]")
{
	// What her tree's lesson says as it begins, the second in two lines; and the panels' animations, of which each opens, stands and closes.
	constexpr int32 Abilities = 0xE2, AbilitiesTold = 0xE3;
	constexpr int32 TitleStands = 311, MessageStands = 880, EachLine = 3;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	Tree.Open(false);
	REQUIRE(Tree.Until([&] { return Tree.AtTree(); }));
	FTreeArtwork Drawn(Found, Tree);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const FSpriteAnimationSet Interface = Sprites(*Files, "GUI/REHD_Interface.mbs");
	Drawn.Artwork.Sprites = {&Interface, 7};
	Presentation::FDialogView View(Drawn.Artwork);
	FMessageDialog& Message = Tree.Objects().Screens.Message;
	Message.ShowTitle(Abilities, true, 0);
	Message.LetGlow();
	Message.SetPicture({});
	Message.Follow(AbilitiesTold, 0);
	const auto Stands = [&](int32 Number)
	{
		View.Follow(Message, Tree.Objects().Parameters());
		return Message.Message() == Number && Message.Running();
	};
	REQUIRE(Tree.Until([&] { return Stands(Abilities); }));
	CHECK(View.PanelPicture() == TitleStands);
	CHECK(Message.Glows());
	REQUIRE(Tree.Until([&] { return Stands(AbilitiesTold); }, ELogicalInput::MenuConfirm));
	REQUIRE(std::ranges::count(View.Words(), '\n') == 1);
	CHECK(View.PanelPicture() == MessageStands + EachLine);
	CHECK_FALSE(Message.Titled());
	CHECK_FALSE(Message.Glows());
	CHECK_FALSE(Message.Picture());
}

TEST_CASE("Her tree raises a skill with her phozons once asked, and refuses one she cannot pay for", "[Games][Interface][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	FRefinedPlayer& Player = Tree.Player();
	Player.Progress.Acquired.Indexed[WeaponSkill] = 1;
	Player.Stock = 100000;
	const FSkillRecord* Next = Skills::LevelRecord(WeaponSkill, 2);
	REQUIRE(Next != nullptr);

	// The first time, the page beside the tree opens by itself, the cursor on the tree's own skill.
	Tree.Open(false);
	// Its frame is not there until it opens, and is then her own of the five.
	CHECK_FALSE(Tree.Screen->PageFrame().Posable());
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && Tree.Screen->PageOpen(); }));
	CHECK(Tree.Screen->PageFrame().Posable());
	const auto& Tracks = Tree.Screen->PageFrame().Picture().Tracks;
	REQUIRE(Tracks.size() == 5);
	for (std::size_t Track = 0; Track < Tracks.size(); ++Track)
	{
		const bool bHidden = (Tracks[Track].Flags & Simulation::SpriteTrackFlags::Hidden) != 0;
		CHECK(bHidden == (static_cast<int32>(Track) != Tree.Screen->TreeCharacter()));
	}
	REQUIRE(Tree.Screen->Chosen() != nullptr);
	CHECK(Tree.Screen->Chosen()->Skill == WeaponSkill);
	CHECK(Tree.Screen->Chosen()->Standing == ESkillStanding::Raisable);
	CHECK(Tree.Screen->CameraPage() == 1);
	CHECK(Tree.Screen->CameraSlide() == -425.0f);
	CHECK(Tree.Screen->KeyLine() == 0x1B6);

	// Asked, and told, by the skill's name and the price.
	const FTreeArtwork Drawn(Found, Tree);
	const FRefinedParameters& Parameters = Tree.Objects().Parameters();
	Presentation::FDialogView Asked(Drawn.Artwork), Told(Drawn.Artwork);
	const FQuestionDialog& Question = Tree.Screens().Question;
	Tree.Run(1, {ELogicalInput::MenuConfirm});
	Asked.Follow(Question, Parameters);
	Tree.Run(1);
	Asked.Follow(Question, Parameters);
	CHECK(Question.Message() == AskRaise);
	CHECK(Question.SkillName() == Next->Name);
	CHECK(Question.Figure() == Next->StockCost);
	const std::string& Name = Drawn.Abilities[static_cast<std::size_t>(Next->Name)];
	const std::array<Presentation::FLineFilling, 2> Asking{Name, Next->StockCost};
	CHECK(Asked.Words() == Presentation::FillLine(Drawn.Artwork.Line(AskRaise), Asking));
	REQUIRE(Tree.Until([&] { return Tree.Screen->Sequence.Steps()[1] == FSkillScreen::AtRaising; },
		ELogicalInput::MenuConfirm));
	const FMessageDialog& Message = Tree.Screens().Message;
	REQUIRE(Tree.Until([&]
	{
		Told.Follow(Message, Parameters);
		return Message.Message() == Raised && !Message.Closed();
	}));
	CHECK(Told.Words().find(Name) != std::string::npos);
	CHECK(Told.Down() == Message.Lowered());
	REQUIRE(Tree.Until([&] { return Tree.AtTree(); }, ELogicalInput::MenuConfirm));
	CHECK(Player.Progress.Acquired.Indexed[WeaponSkill] == 2);
	CHECK(Player.Stock == 100000 - Next->StockCost);

	// Without the phozons, it is refused.
	Player.Stock = 0;
	Tree.Run(30);
	Tree.Run(1, {ELogicalInput::MenuConfirm});
	Tree.Run(1);
	CHECK(Tree.Screen->Sequence.Steps()[2] == FSkillScreen::Refused);
	CHECK(Message.Message() == FewPhozons);
	CHECK(Player.Progress.Acquired.Indexed[WeaponSkill] == 2);
}

TEST_CASE("Her tree's cursor goes to the nearest item the pad points to, and its cancel closes the page, then the tree", "[Games][Interface][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	FRefinedPlayer& Player = Tree.Player();
	Player.Progress.TutorialsDone.set(ActivationLesson);
	Tree.Open(false);
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && Tree.Screen->PageOpen(); }));
	const FSkillItem* Start = Tree.Screen->Chosen();
	REQUIRE(Start != nullptr);
	// With lesson 7 done, her abilities are on the tree.
	CHECK(std::ranges::any_of(Tree.Screen->Items(), [](const FSkillItem& Item) { return Item.IsAbility(); }));

	Tree.Run(1, {ELogicalInput::PadRight});
	Tree.Run(30);
	const FSkillItem* Moved = Tree.Screen->Chosen();
	REQUIRE(Moved != nullptr);
	CHECK(Moved != Start);
	CHECK(Start->Node->X + 50.0f <= Moved->Node->X);
	CHECK(Tree.Screen->CursorPlace() == std::array<float, 2>{Moved->Node->X, Moved->Node->Y});

	Tree.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && !Tree.Screen->PageOpen(); }));
	CHECK(Tree.Screen->CameraPage() == 0);
	Tree.Run(30);
	CHECK(Tree.Screen->CameraSlide() == 0.0f);
	CHECK(Tree.Screen->KeyLine() == 0x1B4);
	Tree.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Tree.Until([&] { return Tree.Screen->Closed(); }));
	CHECK(Tree.Screen->Hidden());
	for (const FSkillItem& Item : Tree.Screen->Items())
	{
		if (Item.IsAbility())
		{
			CHECK(Player.Progress.AbilityMarks[static_cast<std::size_t>(Item.Skill)] ==
				(Item.Standing == ESkillStanding::Learnable ? 1 : 0));
		}
	}
}

TEST_CASE("Her tree is posed as drawn: the view follows the cursor, what lies out of it is culled, each link's line is a strip", "[Games][Interface][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	Tree.Player().Progress.TutorialsDone.set(ActivationLesson);
	Tree.Open(false);
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && Tree.Screen->PageOpen(); }));
	const FSkillScreen& Screen = *Tree.Screen;
	const FSkillItem* Chosen = Screen.Chosen();
	REQUIRE(Chosen != nullptr);

	// The tree's view fills the screen at its zoom or nearer; what it shows holds the cursor's item.
	CHECK(Screen.Zoom() <= Screen.ViewScale());
	const std::array<float, 4>& Seen = Screen.Seen();
	CHECK(Seen[2] - Seen[0] == Catch::Approx(1920.0f / Screen.ViewScale()));
	CHECK(Seen[3] - Seen[1] == Catch::Approx(1080.0f / Screen.ViewScale()));
	CHECK_FALSE(OutOfSight({Chosen->Node->X, Chosen->Node->Y, Chosen->Node->X, Chosen->Node->Y}, Seen));
	CHECK(Screen.SeenWithin()[0] == Seen[0] + 50.0f);
	CHECK(Screen.SeenWithin()[3] == Seen[3] - 50.0f);

	// The background on its two views, the chosen item's parts on the tree's.
	CHECK(Screen.BackgroundPicture().Shown());
	CHECK(Screen.BackgroundPicture().Picture().DisplayList == FSkillScreen::NearView);
	CHECK(std::ranges::any_of(Screen.BackgroundParts(), [](const FSkillSprite& Part)
		{ return Part.Picture.Shown() && Part.Picture.Picture().DisplayList == FSkillScreen::FarView; }));
	CHECK(std::ranges::any_of(Chosen->Parts, [](const FSkillSprite& Part)
		{ return Part.Picture.Shown() && Part.Picture.Picture().DisplayList == FSkillScreen::TreeView; }));

	// A part out of sight, drawn once, is culled the next frame and drawn again the one after: its step clears what
	// the draw showed.
	const FSkillSprite* Far = nullptr;
	for (const FSkillItem& Item : Screen.Items())
	{
		const std::array<float, 2> Place{Item.Node->X, Item.Node->Y};
		if (OutOfSight({Place[0] - 300.0f, Place[1] - 300.0f, Place[0] + 300.0f, Place[1] + 300.0f}, Seen))
		{
			for (const FSkillSprite& Part : Item.Parts)
			{
				Far = Far == nullptr && 0 <= Part.State ? &Part : Far;
			}
		}
	}
	REQUIRE(Far != nullptr);
	const bool bCulled = Far->bCulled;
	Tree.Run(1);
	CHECK(Far->bCulled != bCulled);
	Tree.Run(1);
	CHECK(Far->bCulled == bCulled);

	// The links' lines: four vertices a segment, from the texture's top, their last pair meeting at the last point.
	std::size_t Lines = 0;
	for (const FSkillItem& Item : Screen.Items())
	{
		for (const FSkillLink& Link : Item.Links)
		{
			const std::vector<FAbilityLineVertex>& Line = Link.Record->Line;
			if (Line.size() < 2)
			{
				continue;
			}
			++Lines;
			REQUIRE(Link.Strip.size() == 4 * (Line.size() - 1));
			CHECK(Link.Strip[0].U == 0.0f);
			CHECK(Link.Strip[0].V == 0.0f);
			CHECK(Link.Strip[1].U == 1.0f);
			CHECK(Link.Strip.back().V == 1.0f);
			CHECK(Link.Strip.back().X == Line.back().X);
			CHECK(Link.Strip[Link.Strip.size() - 2].Y == Line.back().Y);
			CHECK(0.0f < Link.Length);
		}
	}
	CHECK(0 < Lines);

	// Her animations of five tracks show only hers.
	std::size_t Fives = 0;
	for (const FSkillItem& Item : Screen.Items())
	{
		for (const FSkillLink& Link : Item.Links)
		{
			for (const FSkillPoint& Point : Link.Points)
			{
				const Simulation::FSprite& Sprite = Point.Picture.Picture();
				if (Sprite.Tracks.size() == 5)
				{
					++Fives;
					for (std::size_t Track = 0; Track < 5; ++Track)
					{
						CHECK(((Sprite.Tracks[Track].Flags & Simulation::SpriteTrackFlags::Hidden) == 0) == (Track == 0));
					}
				}
			}
		}
	}
	CHECK(0 < Fives);
}

TEST_CASE("Her tree is drawn as posed: its views follow the camera, its sprites from their sheets, its lit links as light, its items named", "[Games][Interface][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	Tree.Player().Progress.TutorialsDone.set(ActivationLesson);
	// A skill learned: its links stand lit.
	Tree.Player().Progress.Acquired.Indexed[FreeSkill] = 1;
	Tree.Open(false);
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && Tree.Screen->PageOpen(); }));
	const FSkillScreen& Screen = *Tree.Screen;
	const FTreeArtwork Drawn(Found, Tree);
	Presentation::FSkillScreenView View(Drawn.Artwork, Drawn.Art, Screen, Tree.Objects().Parameters(), Tree.Player());
	Presentation::FDisplayList List;
	View.Draw(List);

	// The tree's view at its scale and offset; the backgrounds' grown and slid at their rates.
	const float Scale = Screen.ViewScale();
	const Simulation::FMatrix44& TreeView = List.Settings[FSkillScreen::TreeView].View;
	CHECK(TreeView.Rows[0][0] == Scale);
	CHECK(TreeView.Rows[3][0] == Scale * Screen.ViewOffset()[0]);
	CHECK(TreeView.Rows[3][1] == Scale * Screen.ViewOffset()[1]);
	const float Near = Screen.ScrollRates()[1];
	CHECK(Near == Catch::Approx(0.54f));
	const Simulation::FMatrix44& NearView = List.Settings[FSkillScreen::NearView].View;
	CHECK(NearView.Rows[1][1] == Catch::Approx(Near * (Scale - 1.0f) + 1.0f));
	CHECK(NearView.Rows[3][1] == Catch::Approx(NearView.Rows[1][1] * Near * Screen.ViewOffset()[1]));

	// What the tree expects drawn: its named items' names (each over its shadow) and levels, its lit links seen.
	std::size_t Words = 0, Lit = 0;
	for (const FSkillItem& Item : Screen.Items())
	{
		const bool bLevel = Item.Standing == ESkillStanding::Raisable || Item.Standing == ESkillStanding::Highest;
		Words += Item.bNamed ? (bLevel ? 3 : 2) : 0;
		for (const FSkillLink& Link : Item.Links)
		{
			Lit += Link.bSeen && 3 < Link.Strip.size() && 1.0f <= Link.Light ? 1 : 0;
		}
	}
	CHECK(0 < Words);
	CHECK(0 < Lit);
	const Presentation::FDisplayFrame Frame = List.FinishFrame();
	const auto& Items = Frame.Views()[FSkillScreen::TreeView].Items;
	std::size_t Texts = 0, Lights = 0;
	for (const Presentation::FDisplayItem& Item : Items)
	{
		Texts += std::holds_alternative<Presentation::FTextDrawItem>(Item) ? 1 : 0;
		if (const auto* Shape = std::get_if<Presentation::FShapeDrawItem>(&Item))
		{
			++Lights;
			// Her colour, each segment's four vertices as six, from the light lines' picture, added.
			CHECK(Shape->Vertices.size() % 6 == 0);
			CHECK(Shape->Vertices.front().Colour[2] == 0xD0);
			CHECK(Shape->Texture == Presentation::FTextureReference{5, 0});
			CHECK(Shape->Blend == 1);
		}
	}
	CHECK(Texts == Words);
	CHECK(Lights == Lit);

	// The background's picture alone on the near view, from her abilities' sheet; the far parts from theirs.
	const auto& NearItems = Frame.Views()[FSkillScreen::NearView].Items;
	REQUIRE_FALSE(NearItems.empty());
	CHECK(std::get<Presentation::FSpriteDrawItem>(NearItems.front()).Picture == 4u);
	CHECK_FALSE(Frame.Views()[FSkillScreen::FarView].Items.empty());

	// The chosen item's level told as its step began.
	const FSkillItem* Chosen = Screen.Chosen();
	REQUIRE(Chosen != nullptr);
	CHECK(Chosen->LevelTold == Chosen->Level);
	CHECK(Chosen->HighestTold == Chosen->First->MaxLevel);
}

TEST_CASE("Her tree's page tells of the chosen skill, writes its name in the screen's own letters, and counts her figures toward hers", "[Games][Interface][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTreePlay Tree(Found, EReleaseId::PlayStation4Europe);
	Tree.Player().Progress.TutorialsDone.set(ActivationLesson);
	// Her weapon's skill not learned (open to be), or at its first level.
	const int32 Level = GENERATE(0, 1);
	Tree.Player().Progress.Acquired.Indexed[WeaponSkill] = static_cast<uint8>(Level);
	Tree.Open(false);
	REQUIRE(Tree.Until([&] { return Tree.AtTree() && Tree.Screen->PageOpen(); }));
	const FSkillScreen& Screen = *Tree.Screen;
	const FTreeArtwork Drawn(Found, Tree);
	FRefinedPlayer& Player = Tree.Player();
	Presentation::FSkillScreenView View(Drawn.Artwork, Drawn.Art, Screen, Tree.Objects().Parameters(), Player);
	View.Step(Player);
	const Presentation::FSkillPageView& Page = View.PageView();

	// The cursor starts on her weapon's skill: its name, its kind, what it is; unlearned, that it is to be sought and
	// where; learned, what raising it costs and brings.
	const FSkillItem* Chosen = Screen.Chosen();
	REQUIRE(Chosen != nullptr);
	REQUIRE(Chosen->Skill == WeaponSkill);
	REQUIRE(Chosen->Level == Level);
	const FSkillRecord* Record = Skills::LevelRecord(WeaponSkill, std::max(Level, 1));
	const FSkillRecord* Next = Skills::LevelRecord(WeaponSkill, Level + 1);
	REQUIRE(Record != nullptr);
	REQUIRE(Next != nullptr);
	const Presentation::FInterfaceArtwork& Artwork = Drawn.Artwork;
	const auto Ability = [&Drawn](int32 Message) { return Drawn.Abilities[static_cast<std::size_t>(Message)]; };
	CHECK(Page.Name() == Ability(Record->Name));
	CHECK(Page.Words(2) == Artwork.Line(0x203));
	CHECK(Page.Words(3) == Ability(Record->Description));
	if (Level == 0)
	{
		CHECK(Chosen->Standing == ESkillStanding::Learnable);
		CHECK(Page.Words(0) == Artwork.Line(0x1FD));
		CHECK(Page.Words(4).empty());
		CHECK(Page.Words(5) == Ability(Next->FoundNote));
		CHECK(Page.Words(6).empty());
	}
	else
	{
		CHECK(Chosen->Standing == ESkillStanding::Raisable);
		const std::array<Presentation::FLineFilling, 1> Price{Next->StockCost};
		CHECK(Page.Words(0) == Presentation::FillLine(Artwork.Line(0x1FE), Price));
		CHECK(Page.Words(4) == Artwork.Line(0x204));
		const std::string& Note = Ability(Next->LevelNote);
		CHECK(Page.Words(6) == (Note.starts_with('-') ? std::string() : Note));
	}

	// Her stock and her skill points counted from what she has; a gain counted toward over a share of 18 a frame.
	CHECK(Page.Count(0) == static_cast<float>(Player.Stock));
	CHECK(Page.Count(1) == static_cast<float>(Player.SkillPoints));
	const int32 Before = Player.Stock;
	Player.Stock += 180;
	View.Step(Player);
	CHECK(Page.Count(0) == Catch::Approx(static_cast<float>(Before) + 10.0f));
	for (int32 Frame = 0; Frame < 400; ++Frame)
	{
		View.Step(Player);
	}
	// Its last share too small for a float to take: it rests a hair short, which shows as the figure.
	CHECK(Page.Count(0) == Catch::Approx(static_cast<float>(Player.Stock)).margin(0.001));

	// The name's letters from the name font's picture in her colours, each over a black copy drawn before them all.
	Presentation::FDisplayList List;
	View.Draw(List);
	const Presentation::FDisplayFrame Frame = List.FinishFrame();
	const auto& Items = Frame.Views()[FSkillScreen::PageView].Items;
	std::size_t Letters = 0, Shadows = 0, Sprites = 0, LastShadow = 0, FirstLetter = Items.size();
	for (std::size_t Index = 0; Index < Items.size(); ++Index)
	{
		Sprites += std::holds_alternative<Presentation::FSpriteDrawItem>(Items[Index]) ? 1 : 0;
		const auto* Shape = std::get_if<Presentation::FShapeDrawItem>(&Items[Index]);
		if (Shape == nullptr || Shape->Texture != Presentation::FTextureReference{6, 0})
		{
			continue;
		}
		REQUIRE(Shape->Vertices.size() == 4);
		const uint8 Alpha = static_cast<uint8>(Screen.NearAlpha());
		if (Shape->Vertices[0].Colour == std::array<uint8, 4>{0, 0, 0, Alpha})
		{
			++Shadows;
			LastShadow = Index;
		}
		else
		{
			CHECK(Shape->Vertices[0].Colour == std::array<uint8, 4>{0x82, 0x93, 0xA3, Alpha});
			CHECK(Shape->Vertices[3].Colour == std::array<uint8, 4>{0xD0, 0xDA, 0xEA, Alpha});
			++Letters;
			FirstLetter = std::min(FirstLetter, Index);
		}
	}
	CHECK(0 < Letters);
	CHECK(Letters == Shadows);
	CHECK(LastShadow < FirstLetter);
	CHECK(0 < Sprites);
}
