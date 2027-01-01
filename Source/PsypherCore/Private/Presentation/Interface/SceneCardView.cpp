#include "Presentation/Interface/SceneCardView.h"

#include "Formats/RefinedParameters.h"
#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/RoundStages.h"
#include "Simulation/Sprites/PosedBox.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t Pace = 0x18D3, CurtainTime = 0x18D6, LeastTime = 0x18D7, MostTime = 0x18D8, GainResting = 0x18D9,
				GainFading = 0x18DA, CaptionScale = 0x18DB, CaptionX = 0x18DC, CaptionY = 0x18DD;
		}

		/** The card that goes on standing is a later addition of one release's, before all the others. */
		constexpr std::string_view Standing = "drama_a_1", StandingFirst = "drama_a", Curtains = "drama_b";
		/** The card before a home stage as it comes and as it rests, and before another stage. */
		constexpr std::string_view HomeComes = "home", HomeRests = "home_1", BeforeStage = "battle";
		/** The words' animations, from the first book's: in the western letters, and the Japanese ones before them. */
		constexpr std::string_view FirstBook = "L_VALKYRIE_1", FirstJapaneseBook = "L_VALKYRIE";
		constexpr int32 FrameAt = 7, PrologueAt = 8, LastChapterAt = 9, ChaptersAt = 10, FiguresAt = 17;
		constexpr int32 LastChapter = 7;
		/** The books whose last chapter comes earlier. */
		constexpr std::array<std::array<int32, 2>, 2> EarlierEnds{{{5, 6}, {6, 2}}};
		constexpr int32 ReadingSign = 0x1BA;
		constexpr std::array<float, 2> ReadingPlace{300.0f, 174.0f};
		constexpr int32 LeavingTime = 11;
		constexpr int16 FadeTime = 60;
		constexpr std::size_t Books = 5, Chapters = LastChapter + 1;

		/** The places before a home stage (none at a book's prologue), and before the stage a chapter's story goes on at. */
		constexpr std::string_view HomePlaces[Books][Chapters]{{"", "12", "12", "12", "31", "31", "31", "31"},
			{"", "01", "12", "05", "05", "40", "40", "05"}, {"", "44", "06", "44", "05", "16", "44", "16"},
			{"", "44", "44", "44", "01", "12", "31", "05"}, {"", "40", "40", "40", "40", "12", "40", "04"}};
		constexpr std::string_view StoryPlaces[Books][Chapters]{{"04_3", "13_3", "06", "02", "03", "08", "07", "01"},
			{"01_B", "01_b", "03", "06", "02", "13_3", "08", "05"}, {"07", "06", "07", "02", "05", "01", "08", "13_3"},
			{"02", "03", "13_3", "06", "01", "02", "05", "08"}, {"06", "01", "07", "04_2", "02", "06", "05", "03"}};
		constexpr std::string_view FirstCafePlace = "37", LastCafePlace = "36";
		/** A boss's, by its character type; one book's own where the same is another's as well (-1: every book's). */
		struct FBossPlace
		{
			int32 Boss, Book;
			std::string_view Place;
		};
		constexpr FBossPlace BossPlaces[]{{0x18, -1, "50"}, {0x19, -1, "58"}, {0x1A, -1, "57"}, {0x1B, -1, "63"}, {0x1C, -1, "66"},
			{0x1D, -1, "54"}, {0x1E, 4, "67"}, {0x1E, -1, "52"}, {0x1F, 4, "67"}, {0x1F, -1, "60"}, {0x20, 1, "68"}, {0x20, -1, "53"},
			{0x21, 0, "55"}, {0x21, -1, "56"}, {0x22, -1, "65"}, {0x23, -1, "51"}, {0x24, -1, "64"}, {0x26, -1, "61"}, {0x27, -1, "62"},
			{0x28, -1, "65"}, {0x3A, -1, "59"}};
		/** The figures before a home stage, a lesson's, another and a boss's. */
		constexpr int32 HomeFigure = 1, LessonFigure = 2, StageFigure = 3, BossFigure = 5;
		/** The book of the last battles, each a boss's; and their figure. */
		constexpr int32 LastBook = 5, LastBattleFigure = 2;
		constexpr float HalfWidth = 400.0f, HalfHeight = 224.0f;
		/** What the name under a card gains and loses of its light a frame. */
		constexpr int32 CaptionComes = 7, CaptionGoes = 80;

		/** The places that have a card, in the order of the messages that name them. */
		constexpr std::array<std::string_view, 61> Places{"01", "01_b", "02", "03", "04", "04_2", "04_3", "04_4", "05", "05_2", "06", "07", "08", "10",
			"11", "12", "13", "13_2", "13_3", "13_4", "14", "15", "16", "17", "18", "19", "31", "33", "36", "37", "40", "40_1", "41", "42", "43", "44",
			"45", "50", "51", "52", "53", "54", "55", "56", "57", "58", "59", "60", "61", "62", "63", "64", "65", "66", "67", "68", "70", "71", "72",
			"73", "74"};

		int32 ChapterSign(int32 Book, int32 Chapter)
		{
			if (Chapter == 0) { return PrologueAt; }
			const bool bLast = Chapter == LastChapter
				|| std::ranges::find(EarlierEnds, std::array{Book, Chapter}) != EarlierEnds.end();
			return bLast ? LastChapterAt : Chapter + ChaptersAt;
		}
	}

	int32 CardPlaceNumber(std::string_view Name)
	{
		const auto Named = std::ranges::find(Places, Name);
		return Named == Places.end() ? 0 : static_cast<int32>(Named - Places.begin());
	}

	struct FSceneCardView::FCaption
	{
		FInterfaceArtwork Artwork;
		FTextWidget Words{Artwork, EGameFont::A};
		int32 Alpha = 0;

		explicit FCaption(const FCardCaption& Named)
		{
			Artwork.Letters = Named.Letters;
			Artwork.Fonts[static_cast<std::size_t>(EGameFont::A)] = {&Artwork.Letters.Font(EGameFont::A), Named.Font};
			Words.View = static_cast<int32>(View);
			Words.Across = ETextAlignment::Centre;
			Words.SetText(Named.Words);
		}
	};

	std::string SceneCardPicture(const FSceneCard& Card) { return "GUI/HD_StageName" + Card.Name + ".ftx"; }

	std::optional<FSceneCard> StageCard(const FCardStage& Stage)
	{
		const bool bLastBattle = Stage.Book == LastBook;
		if (Stage.Book < 0 || (static_cast<int32>(Books) <= Stage.Book && !bLastBattle) || Stage.Chapter < 0 || LastChapter < Stage.Chapter)
		{
			return std::nullopt;
		}
		FSceneCard Card{{}, Stage.Book, Stage.Chapter, 0, ECardBefore::Stage};
		for (const FBossPlace& Each : BossPlaces)
		{
			if (Each.Boss == Stage.Boss && (Each.Book < 0 || Each.Book == Stage.Book))
			{
				Card.Name = Each.Place;
				Card.Figure = bLastBattle ? LastBattleFigure : BossFigure;
				return Card;
			}
		}
		if (bLastBattle)
		{
			return std::nullopt;
		}
		const std::size_t Book = static_cast<std::size_t>(Stage.Book), Chapter = static_cast<std::size_t>(Stage.Chapter);
		if (!Stage.bHome)
		{
			Card.Name = StoryPlaces[Book][Chapter];
			Card.Figure = Stage.bLesson ? LessonFigure : StageFigure;
			return Card;
		}
		Card.Before = ECardBefore::Home;
		Card.Figure = HomeFigure;
		Card.Name = Stage.StageType == MapStageType::FirstCafe ? FirstCafePlace : Stage.StageType == MapStageType::LastCafe ? LastCafePlace
			: HomePlaces[Book][Chapter];
		return Card.Name.empty() ? std::nullopt : std::optional(Card);
	}

	void FSceneCardView::SetUpView(FDisplayList& List)
	{
		FViewSettings& Settings = List.Settings[View];
		SetViewport(Settings, 0.0f, 0.0f, List.Screen.Width, RefinedScreenHeight);
		Settings.Order = static_cast<uint32>(ELayerOrder::Ascending);
		SetProjection(Settings, RefinedProjection(List.Screen.Across(HalfWidth * 2.0f), HalfHeight * 2.0f, false));
		SetView(Settings, FMatrix44::Identity());
	}

	FSceneCardView::FSceneCardView(const FSceneCard& Named, const FSpriteSheet& Art, const FSpriteSheet& Interface,
		const FRefinedParameters& Parameters, ELanguage Language, const std::optional<FCardCaption>& PlaceName)
		: Before(Named.Before), Picture(Art.Picture), InterfacePicture(Interface.Picture),
		  LeastTime(Parameters.Float(Parameter::LeastTime)), MostTime(Parameters.Float(Parameter::MostTime)),
		  CurtainTime(Parameters.Float(Parameter::CurtainTime)), GainResting(Parameters.Float(Parameter::GainResting) * 0.1f),
		  GainFading(Parameters.Float(Parameter::GainFading) * 0.1f)
	{
		for (std::size_t Index = 0; Index < Sprites; ++Index)
		{
			FSprite& Sprite = Parts[Index];
			Sprite.Set = Index == Reading ? Interface.Sprites : Art.Sprites;
			Sprite.Flags |= SpriteFlags::Playing;
			Sprite.DisplayList = View;
			Sprite.Speed = static_cast<int32>(Parameters.Float(Parameter::Pace) * 1000.0f);
		}
		const FSprite& Any = Parts[Card];
		if (Before == ECardBefore::Scene)
		{
			const int32 Stands = Any.FindAnimation(Standing);
			Parts[Card].SetAnimation(0 <= Stands ? Stands : Any.FindAnimation(StandingFirst), 0.0f, nullptr);
		}
		else
		{
			Part = EPart::Comes;
			Parts[Card].SetAnimation(Any.FindAnimation(Before == ECardBefore::Home ? HomeComes : BeforeStage), 0.0f, nullptr);
		}
		const int32 From = Any.FindAnimation(Language == ELanguage::Japanese ? FirstJapaneseBook : FirstBook);
		Parts[Book].SetAnimation(From + Named.Book, 0.0f, nullptr);
		Parts[Chapter].SetAnimation(From + ChapterSign(Named.Book, Named.Chapter), 0.0f, nullptr);
		Parts[Figure].SetAnimation(From + FiguresAt + Named.Figure, 0.0f, nullptr);
		Parts[Frame].SetAnimation(From + FrameAt, 0.0f, nullptr);
		if (PlaceName)
		{
			Caption = std::make_unique<FCaption>(*PlaceName);
			Caption->Words.SetScale(Parameters.Float(Parameter::CaptionScale));
			Caption->Words.Position = {Parameters.Float(Parameter::CaptionX), Parameters.Float(Parameter::CaptionY)};
		}
	}

	FSceneCardView::~FSceneCardView() = default;

	bool FSceneCardView::Tells() const
	{
		switch (Before)
		{
		case ECardBefore::Scene: return Part == EPart::Stands && !bShown;
		case ECardBefore::Home: return Part == EPart::Comes || Part == EPart::Rests;
		default: return (Parts[Chapter].Flags & SpriteFlags::Marked) != 0;
		}
	}

	std::string_view FSceneCardView::Plays(std::size_t Sprite) const
	{
		const FSprite& Asked = Parts[Sprite];
		return Asked.Set != nullptr && 0 <= Asked.Animation
			? std::string_view(Asked.Set->Animations[static_cast<std::size_t>(Asked.Animation)].Name) : std::string_view();
	}

	void FSceneCardView::StepBeforeStage()
	{
		FSprite& Stands = Parts[Card];
		const bool bPlayed = (Stands.Flags & SpriteFlags::Marked) != 0 || Stands.MainTrackTurnedBack();
		if (Part == EPart::Comes && bPlayed)
		{
			Part = Before == ECardBefore::Home ? EPart::Rests : EPart::Over;
			LeavingSteps = 0;
			return;
		}
		if (Part == EPart::Rests)
		{
			if (LeavingSteps++ == 0)
			{
				Stands.SetAnimation(Stands.FindAnimation(HomeRests), 0.0f, nullptr);
				Gain = GainResting;
			}
			else
			{
				Part = EPart::Fades;
				Gain = GainFading;
				for (FSprite& Sprite : Parts)
				{
					Sprite.ColourTargets[0] = {255, 255, 255, 0};
					Sprite.ColourFades[0] = FadeTime;
				}
			}
		}
		else if (Part == EPart::Fades && Stands.ColourFades[0] == 0)
		{
			Part = EPart::Over;
		}
	}

	void FSceneCardView::Step()
	{
		if (Before != ECardBefore::Scene)
		{
			StepBeforeStage();
			return;
		}
		switch (Part)
		{
		case EPart::Stands:
		{
			const float Time = Parts[Card].Time;
			if (Time < LeastTime) { break; }
			bShown = true;
			if (bClosed || MostTime < Time)
			{
				Part = EPart::DrawsAside;
				Parts[Curtain].SetAnimation(Parts[Curtain].FindAnimation(Curtains), CurtainTime, nullptr);
			}
			break;
		}
		case EPart::DrawsAside:
		{
			FSprite& Edge = Parts[Curtain];
			Edge.Pose();
			if (const std::optional<FPosedBox> Box = FindPosedBox(Edge, 0, ESpriteSpace::World))
			{
				const auto [X, Y] = Box->Corner(0, EMultiplyAdd::Rounded);
				const float Bottom = Y + HalfHeight * 2.0f;
				Left = {std::min(-HalfWidth, X), std::min(-HalfHeight, Bottom), std::max(-HalfWidth, X), std::max(-HalfHeight, Bottom)};
			}
			if (Edge.MainTrackTurnedBack())
			{
				Part = bClosed ? EPart::Over : EPart::Waits;
				if (!bClosed)
				{
					FSprite& Sign = Parts[Reading];
					Sign.Speed = 1000;
					Sign.SetAnimation(ReadingSign, 0.0f, nullptr);
					Sign.Matrix.Rows[3][0] = ReadingPlace[0];
					Sign.Matrix.Rows[3][1] = ReadingPlace[1];
				}
			}
			break;
		}
		case EPart::Waits:
			if (bClosed)
			{
				Part = EPart::Leaves;
				LeavingSteps = 0;
			}
			break;
		case EPart::Leaves:
			if (LeavingTime <= ++LeavingSteps) { Part = EPart::Over; }
			break;
		default: break;
		}
	}

	void FSceneCardView::KeepToItself(FDisplayList& List) const
	{
		const float Whole = List.Screen.Across(HalfWidth), Reach = std::min(HalfWidth * Scale, Whole);
		const auto CutTo = [&List](float From, float To)
		{
			List.Queue(View, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Units), From, -HalfHeight, To - From, HalfHeight * 2.0f});
		};
		if (Reach < Whole)
		{
			const std::array<uint8, 4> Black{0, 0, 0, Parts[Card].Colours[0].A};
			const std::array<FShapeVertex, 2> Corners{{{{-Whole, -HalfHeight, 0.0f}, Black, {}}, {{Whole, HalfHeight, 0.0f}, Black, {}}}};
			FShapeDrawItem Beside;
			Beside.Kind = static_cast<uint32>(EShapeKind::Rectangles);
			Beside.Vertices = Corners;
			CutTo(-Whole, -Reach);
			List.Queue(View, 0, 0, Beside);
			CutTo(Reach, Whole);
			List.Queue(View, 0, 0, Beside);
		}
		CutTo(-Reach, Reach);
	}

	void FSceneCardView::Draw(FDisplayList& List)
	{
		if (Part == EPart::Over) { return; }
		const bool bCut = Before == ECardBefore::Scene && Part != EPart::Stands;
		Scale += Gain;
		Parts[Card].Matrix.Rows[0][0] = Parts[Card].Matrix.Rows[1][1] = Scale;
		const bool bKeeps = Part == EPart::Fades && List.Screen.IsWide();
		if (bKeeps) { KeepToItself(List); }
		for (std::size_t Index = 0; Index < Sprites; ++Index)
		{
			FSprite& Sprite = Parts[Index];
			if (Index == Card && bCut)
			{
				List.Queue(View, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Units), Left[0], Left[1], Left[2] - Left[0],
					Left[3] - Left[1]});
			}
			if (0 <= Sprite.Animation)
			{
				Sprite.Pose();
				QueueSpriteDraws(List, Sprite, {}, Index == Reading ? InterfacePicture : Picture);
			}
			if (Index == Card && bCut) { List.Queue(View, 0, 0, FScissorItem{}); }
		}
		if (bKeeps) { List.Queue(View, 0, 0, FScissorItem{}); }
		if (Caption != nullptr)
		{
			Caption->Alpha = std::clamp(Caption->Alpha + (Tells() ? CaptionComes : -CaptionGoes), 0, 255);
			Caption->Words.Colour.Now[3] = static_cast<uint8>(Caption->Alpha);
			Caption->Words.Draw(List);
		}
		for (FSprite& Sprite : Parts)
		{
			if (0 <= Sprite.Animation) { Sprite.Step(nullptr); }
		}
	}
}
