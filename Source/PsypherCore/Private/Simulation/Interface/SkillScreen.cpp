#include "Simulation/Interface/SkillScreen.h"

#include "Simulation/ArrangementDrops.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <numbers>

namespace Psypher
{
	namespace
	{
		/** The parameters the screen reads. */
		namespace Parameter
		{
			/** The page's alphas a frame: the near's rise, the far's rise, the near's fall, the far's fall. */
			constexpr std::size_t NearRise = 1681, FarRise = 1682, NearFall = 1683, FarFall = 1684;
			/** The cursor's move to an item, and the lesson's lead: its frames, its speeding up and slowing down. */
			constexpr std::size_t CursorMove = 1687, CursorLead = 1690;
			/** The zoom's nearest and farthest; the slide beside the page. */
			constexpr std::size_t ZoomNearest = 1693, ZoomFarthest = 1695, Slide = 1696;
			/** The slides to the page and back: their start, end, speeding up and slowing down. */
			constexpr std::size_t SlideToPage = 1721, SlideFromPage = 1725;
			constexpr std::size_t LearnedLowered = 1764, DefaultZoom = 1765;
			/** The light lines' half width; the background picture's height and scale. */
			constexpr std::size_t LineWidth = 1757, BackgroundY = 1761, BackgroundScaleX = 1762, BackgroundScaleY = 1763;
			/** The light lines' brightness at the farthest zoom; how far each background follows the view. */
			constexpr std::size_t LineAlpha = 1758, FarRate = 1759, NearRate = 1760;
		}

		/** The messages it shows. */
		namespace Text
		{
			constexpr int32 Found = 0x75, Learned = 0x1AD, Raised = 0x1AE;
			constexpr int32 AskRaise = 0x1AC, AskSkill = 0x1AA, AskAbility = 0x1AB;
			constexpr int32 KeysOnTree = 0x1B4, KeysOnPage = 0x1B6;
			/** The refusals: unable to acquire, at the highest level, acquired already, not acquired, too few phozons,
			 * too few skill points. */
			constexpr int32 Unable = 0x1A4, AtHighest = 0x1A5, HasIt = 0x1A6, NotAcquired = 0x1A7, FewPhozons = 0x1A8,
				FewPoints = 0x1A9;
		}

		/** The prism that teaches a skill's first level; the lesson the screen begins, and the one that waits on it. */
		constexpr int32 Prism = 0x266, ActivationLesson = 7, PsypherLesson = 6;
		/** The skill the lesson leads the cursor to. */
		constexpr int32 LessonSkill = 0x6E;
		/** The ability that, learned, lets her rise from a fall, and the effect it gives her. */
		constexpr int32 RiseSkill = 0xA0;
		/** The cross fades of the view: as a found skill is next, and after a learning or raising on the page. */
		constexpr int32 FoundFade = 30, PageFade = 10;
		/** The fades in and out of the screen. */
		constexpr int32 ScreenFade = 10;
		/** The frames a found skill is shown before it is learned; a learning's close. */
		constexpr uint32 FoundFrames = 31, LearnedFrames = 61;
		/** How near the cursor must be to an item to be on it. */
		constexpr uint32 Reach = 100;
		/** The stick's pace across the tree; the pull toward the item it is on (its reach and its strength). */
		constexpr float StickPace = 13.0f, PullReach = 220.0f, PullStrength = 12.0f / 48400.0f;
		/** The lesson's zoom out: a frame, and the farthest; its wait. */
		constexpr float LessonZoomStep = 0.015f, LessonZoom = 0.85f;
		constexpr uint32 LessonWait = 72;
		/** The zoom's steps in and out a frame. */
		constexpr float ZoomIn = 0.008f, ZoomOut = 0.01f;
		/** The camera's ages are counted to this. */
		constexpr int32 CameraAges = 600;
		/** The skill panel's alpha a frame. */
		constexpr int32 PanelAlphaStep = 32;
		/** The page frame's animations: at first, as the page opens and as it closes. */
		constexpr int32 PageOpens = 8, PageCloses = 10;
		/** How far across the frame's own animations take it to be out of the original's picture. */
		constexpr float PageAway = 884.0f;
		/** The cursor's first part shows its next animation over an item yet to be learned. */
		constexpr int32 UnlearnedOffset = 1;

		/** The cursor's seek: the first band holding any item gives its nearest (the cosine above, the distance below). */
		struct FBand
		{
			uint32 Cosine;
			float Reach;
		};
		constexpr FBand Bands[] = {{0x3F7C1AEF, 600.0f}, {0x3F708E69, 600.0f}, {0x3F5DB121, 600.0f},
			{0x3F000171, 600.0f}, {0x3E31DD1A, 600.0f}, {0x3F7C1AEF, 1000.0f}, {0x3F708E69, 1000.0f},
			{0x3F5DB121, 1000.0f}, {0x3F441AEF, 1000.0f}, {0x3F000171, 1000.0f}, {0x3F000171, 1200.0f},
			{0x80000000, 1200.0f}};
		/** An item nearer than this to the seek's start is passed over. */
		constexpr float SeekLeast = 50.0f;
		/** The background picture's animation. */
		constexpr int32 BackgroundAnimation = 6;
		/** The screen the views fill, the tree's view's height above the cursor, and how far the names' sight is narrowed. */
		constexpr float ScreenWidth = 1920.0f, ScreenHeight = 1080.0f, CursorHeight = 120.0f, NamesInset = 50.0f;
		/** The order the marks and flashes are drawn at, and the level's plate; an item's name and level below it. */
		constexpr int32 OverOrder = 10, PlateOrder = 1;
		constexpr float NameBelow = 102.0f, LevelBelow = 137.0f, LevelScale = 0.525f;
		/** A link's points' alpha by the zoom (0-1): the farthest, and what the nearest adds. */
		constexpr float PointsAlpha = 45.0f, PointsZoomAlpha = 210.0f;
		/** How much a link's line ends are widened to be found in sight. */
		constexpr float LineSightMargin = 1.1f;

		/** The light line's pieces (its start, its end, and between): the rows of its texture a segment's start and end
		 * take. */
		constexpr float LineThird = std::bit_cast<float>(0x3EAAB368u), LineTwoThirds = std::bit_cast<float>(0x3F2AACDAu);
		constexpr std::array<std::array<float, 2>, 3> LineRows{{{0.0f, LineThird}, {LineTwoThirds, 1.0f},
			{LineThird, LineTwoThirds}}};
		constexpr int32 LineStart = 0, LineEnd = 1, LineBetween = 2, NoPiece = 3;

		/** A pair of vertices across a light line at a point: the ending piece's, then the beginning one's. */
		int32 AddLinePair(std::vector<FLightLineVertex>& Strip, float Width, const FAbilityLineVertex& Point,
			const std::array<float, 2>& Normal, int32 Beginning, int32 Ending)
		{
			const float LeftX = Normal[0] * Width + Point.X, LeftY = Normal[1] * Width + Point.Y;
			const float RightX = Point.X - Normal[0] * Width, RightY = Point.Y - Normal[1] * Width;
			for (const int32 Piece : {Ending, Beginning})
			{
				if (Piece < NoPiece)
				{
					const float V = LineRows[static_cast<std::size_t>(Piece)][Piece == Ending ? 1 : 0];
					Strip.push_back({LeftX, LeftY, 0.0f, V});
					Strip.push_back({RightX, RightY, 1.0f, V});
				}
			}
			return Beginning;
		}

		std::array<float, 2> LineNormal(float Across, float Down)
		{
			const float Length = std::sqrt(Across * Across + Down * Down);
			if (Length < std::numeric_limits<float>::epsilon())
			{
				return {0.0f, 0.0f};
			}
			const float Inverse = 1.0f / Length;
			return {Inverse * -Down, Across * Inverse};
		}

		/** A link's light line made a strip of quads along its course, each point's pair across it by the course
		 * through its neighbours; a point marked 3 breaks it. */
		void MakeLightLine(FSkillLink& Link, float Width)
		{
			const std::vector<FAbilityLineVertex>& Line = Link.Record->Line;
			const std::size_t Count = Line.size();
			if (Count < 2)
			{
				return;
			}
			const auto Breaks = [](const FAbilityLineVertex& Vertex) { return (Vertex.Word & 0xFFu) == 3u; };
			int32 Ending = AddLinePair(Link.Strip, Width, Line[0], LineNormal(Line[1].X - Line[0].X,
				Line[1].Y - Line[0].Y), LineStart, NoPiece);
			for (std::size_t Index = 1; Index + 1 < Count; ++Index)
			{
				const int32 Beginning = Breaks(Line[Index + 1]) ? LineEnd : Breaks(Line[Index]) ? LineStart
					: Index == Count - 2 ? LineEnd : LineBetween;
				Ending = AddLinePair(Link.Strip, Width, Line[Index], LineNormal(Line[Index + 1].X - Line[Index - 1].X,
					Line[Index + 1].Y - Line[Index - 1].Y), Beginning, Ending);
			}
			// The last pair's course is taken from the last point to itself: it has none, and meets at the point.
			AddLinePair(Link.Strip, Width, Line[Count - 1], LineNormal(0.0f, 0.0f), NoPiece, Ending);
			for (std::size_t Index = 1; Index < Count; ++Index)
			{
				const float Across = Line[Index].X - Line[Index - 1].X, Down = Line[Index].Y - Line[Index - 1].Y;
				Link.Length = std::sqrt(Across * Across + Down * Down) + Link.Length;
			}
		}

		/** A link's line drawn: its ends, widened, within what the view shows. */
		bool LineInSight(const FSkillLink& Link, const std::array<float, 4>& Seen)
		{
			if (Link.Strip.empty())
			{
				return true;
			}
			const FLightLineVertex& First = Link.Strip.front();
			const FLightLineVertex& Last = Link.Strip.back();
			const float X0 = std::min(First.X, Last.X), X1 = std::max(First.X, Last.X);
			const float Y0 = std::min(First.Y, Last.Y), Y1 = std::max(First.Y, Last.Y);
			const float Across = (X0 + X1) * 0.5f, Down = (Y0 + Y1) * 0.5f;
			const float Width = (X1 - X0) * LineSightMargin, Height = (Y1 - Y0) * LineSightMargin;
			const float Left = Across - Width * 0.5f, Right = Width * 0.5f + Across;
			const float Top = Down - Height * 0.5f, Bottom = Height * 0.5f + Down;
			return !OutOfSight({std::min(Left, Right), std::min(Top, Bottom), std::max(Left, Right), std::max(Top, Bottom)},
				Seen);
		}

		/** A sprite's matrix at a place and a scale. */
		Simulation::FMatrix44 Placed(float X, float Y, float ScaleX = 1.0f, float ScaleY = 1.0f)
		{
			Simulation::FMatrix44 Matrix = Simulation::FMatrix44::Identity();
			Matrix.Rows[0][0] = ScaleX;
			Matrix.Rows[1][1] = ScaleY;
			Matrix.Rows[3] = {X, Y, 0.0f, 1.0f};
			return Matrix;
		}

		/** The pad's way in degrees (0 right, 90 down), or -1: opposites cancel, two ways make a corner. */
		int32 PadWay(bool bUp, bool bDown, bool bLeft, bool bRight)
		{
			if (bUp && bDown) { bUp = bDown = false; }
			if (bLeft && bRight) { bLeft = bRight = false; }
			if (bUp) { return bLeft ? 225 : bRight ? 315 : 270; }
			if (bDown) { return bLeft ? 135 : bRight ? 45 : 90; }
			return bLeft ? 180 : bRight ? 0 : -1;
		}

		/** A slide's easing, of four parameters from the first: its start, its length after the start, its speeding up
		 * and its slowing down. */
		float Eased(const FRefinedParameters& Parameters, std::size_t First, int32 Age)
		{
			const float Start = Parameters.Float(First);
			const float End = Start + Parameters.Float(First + 1);
			return Simulation::EasedProgress(static_cast<float>(Age), Start, End, Parameters.Float(First + 2),
				Parameters.Float(First + 3));
		}

		/** The cursor's move: from its start over its frames (the first parameter), eased by the next two. */
		float Moved(const FRefinedParameters& Parameters, std::size_t First, int32 Age)
		{
			return Simulation::EasedProgress(static_cast<float>(Age), 0.0f, Parameters.Float(First),
				Parameters.Float(First + 1), Parameters.Float(First + 2));
		}
	}

	const FSpriteAnimationSet* FSkillScreenSheets::Sheet(int32 Number) const
	{
		if (Number == 0) { return Common; }
		if (1 <= Number && Number <= 5) { return Skills[static_cast<std::size_t>(Number - 1)]; }
		if (6 <= Number && Number <= 10) { return Abilities[static_cast<std::size_t>(Number - 6)]; }
		return nullptr;
	}

	FSkillScreen::FSkillScreen(const FAbilityTree& InTree, const FSkillScreenSheets& InSheets, FScreenFrame& Frame,
		bool bInInPlay)
		: Tree(InTree), Sheets(InSheets), Character(Frame.Player.Character), bInPlay(bInInPlay)
	{
		Camera.Zoom = Frame.Objects.Parameters().Float(Parameter::DefaultZoom);
		Build(Frame);
	}

	bool FSkillScreen::PendingSkill(const FScreenFrame& Frame) const
	{
		return 0 <= Frame.Player.Progress.NextPendingSkill(Character);
	}

	FSkillItem* FSkillScreen::Find(int32 Skill)
	{
		const auto Found = std::find_if(Shown.begin(), Shown.end(),
			[Skill](const FSkillItem& Item) { return Item.Skill == Skill; });
		return Found != Shown.end() ? &*Found : nullptr;
	}

	bool FSkillScreen::AbilitiesOpen(const FRefinedPlayer& Player, const FLessons& Lessons)
	{
		return Player.Character != 0 || FLessons::Done(Player, ActivationLesson)
			|| (Lessons.Running() != nullptr && Lessons.Running()->Number() == ActivationLesson);
	}

	void FSkillScreen::Build(FScreenFrame& Frame)
	{
		FLessons& Lessons = Frame.Objects.Lessons;
		const auto Teaching = [&Lessons](int32 Number)
		{
			return Lessons.Running() != nullptr && Lessons.Running()->Number() == Number;
		};
		// Lesson 7 begins on her tree: Gwendolyn's, in play past the story's second chapter, until it is done.
		bLesson = false;
		if (Character == 0 && bInPlay && 2 < Frame.Objects.Settings.StageLevel &&
			!FLessons::Done(Frame.Player, ActivationLesson))
		{
			Lessons.Start(Frame.Objects, ActivationLesson);
			bLesson = Teaching(ActivationLesson);
			LessonStep = 0;
		}
		bLessonSix = Teaching(PsypherLesson);

		const auto MakeSprites = [this](const std::vector<FAbilityPart>& Records)
		{
			std::vector<FSkillSprite> Sprites(Records.size());
			for (std::size_t Index = 0; Index < Records.size(); ++Index)
			{
				Sprites[Index].Record = &Records[Index];
				Sprites[Index].Order = Records[Index].Order;
				Sprites[Index].Picture.SetAnimations(Sheets.Sheet(Records[Index].Sheet));
				Sprites[Index].Picture.Character = Character;
			}
			return Sprites;
		};
		Cursor.Parts = MakeSprites(Tree.Cursor);
		if (1 < Cursor.Parts.size())
		{
			Cursor.Parts[1].Order -= 8;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Background.Parts = MakeSprites(Tree.Background);
		Background.Picture.SetAnimations(Sheets.Sheet(6 + Character));
		Background.Picture.Change(BackgroundAnimation);
		BackgroundY = Parameters.Float(Parameter::BackgroundY);
		BackgroundScale = {Parameters.Float(Parameter::BackgroundScaleX), Parameters.Float(Parameter::BackgroundScaleY)};
		BackgroundRates = {Parameters.Float(Parameter::FarRate), Parameters.Float(Parameter::NearRate)};
		LightLineAlpha = Parameters.Int(Parameter::LineAlpha);
		Page.Frame.SetAnimations(Sheets.Common);
		Page.Frame.Character = Character;
		const float LineWidth = Parameters.Float(Parameter::LineWidth);

		// Gwendolyn's abilities stay off her tree until lesson 7 has taught them.
		const bool bAbilitiesShown = AbilitiesOpen(Frame.Player, Lessons);
		bAbilitiesOnTree = bAbilitiesShown;
		std::array<float, 4> Spread{100000.0f, 100000.0f, -100000.0f, -100000.0f};
		Shown.clear();
		Shown.reserve(Tree.Nodes.size());
		for (const FAbilityNode& Node : Tree.Nodes)
		{
			const FSkillRecord* First = 0 <= Node.Skill ? Skills::LevelRecord(Node.Skill, 1) : nullptr;
			if (!bAbilitiesShown && First != nullptr && First->Kind == 1)
			{
				continue;
			}
			FSkillItem& Item = Shown.emplace_back();
			Item.Node = &Node;
			Item.Skill = Node.Skill;
			Item.First = First;
			Item.Parts = MakeSprites(Node.Parts);
			for (const FAbilityLink& Record : Node.Links)
			{
				FSkillLink& Link = Item.Links.emplace_back();
				Link.Record = &Record;
				Link.Points.resize(Record.Points.size());
				for (FSkillPoint& Point : Link.Points)
				{
					Point.Picture.SetAnimations(Sheets.Common);
					Point.Picture.Character = Character;
				}
				MakeLightLine(Link, LineWidth);
			}
			for (FScreenSprite* Sprite : {static_cast<FScreenSprite*>(&Item.Plate), static_cast<FScreenSprite*>(&Item.Mark),
				&Item.Flash, &Item.Glow})
			{
				Sprite->SetAnimations(Sheets.Common);
			}
			Item.Plate.Character = Item.Mark.Character = Character;
			Spread = {std::min(Spread[0], Node.X), std::min(Spread[1], Node.Y), std::max(Spread[2], Node.X),
				std::max(Spread[3], Node.Y)};
		}
		CursorExtent = {Spread[0] - 200.0f, Spread[1] - 400.0f, Spread[2] + 200.0f, Spread[3] + 400.0f};
		Extent = {Spread[0] - 1400.0f, Spread[1] - 800.0f, Spread[2] + 1400.0f, Spread[3] + 680.0f};
		// Each item gathers those whose links name its skill: the items that lead to it.
		for (FSkillItem& Item : Shown)
		{
			for (const FSkillItem& Other : Shown)
			{
				for (const FSkillLink& Link : Other.Links)
				{
					if (Link.Record->Skill == Item.Skill)
					{
						Item.LedFrom.push_back(&Other);
					}
				}
			}
		}
		for (FSkillItem& Item : Shown)
		{
			Refresh(Item, Frame);
		}

		// The cursor starts on a found skill's item, else on the tree's own.
		const int32 Found = Frame.Player.Progress.NextPendingSkill(Character);
		FSkillItem* Start = 0 <= Found ? Find(Found) : nullptr;
		if (Start == nullptr && 0 <= Tree.CursorSkill)
		{
			Start = Find(Tree.CursorSkill);
		}
		if (Start != nullptr)
		{
			ChosenItem = Start;
			Cursor.Place = {Start->Node->X, Start->Node->Y};
		}
		++PageRefreshCount;
	}

	bool FSkillScreen::PageWordsShown() const
	{
		const uint16 Step = Sequence.Steps()[2];
		return Step == PageOpening || Step == PageClosing || bPageOpen;
	}

	void FSkillScreen::Refresh(FSkillItem& Item, const FScreenFrame& Frame) const
	{
		Item.First = Skills::LevelRecord(Item.Skill, 1);
		if (Item.First == nullptr)
		{
			return;
		}
		const FInventoryProgress& Progress = Frame.Player.Progress;
		const auto Learned = [&Progress](int32 Skill) { return Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)]; };
		Item.Level = Learned(Item.Skill);
		if (Item.Level == 0)
		{
			// A skill found and pending is open to be learned, and bears no mark.
			if (Item.Skill == Progress.NextPendingSkill(Character))
			{
				Item.Standing = ESkillStanding::Learnable;
				return;
			}
			bool bOpen = Item.LedFrom.empty();
			for (const FSkillItem* From : Item.LedFrom)
			{
				bOpen = bOpen || (From->First != nullptr && Learned(From->Skill) != 0);
			}
			Item.Standing = bOpen ? ESkillStanding::Learnable : ESkillStanding::Shut;
		}
		else if (Item.First->MaxLevel <= Item.Level)
		{
			Item.Standing = ESkillStanding::Highest;
		}
		else
		{
			Item.Standing = ESkillStanding::Raisable;
			Item.bNextHighest = Item.Level + 1 == Item.First->MaxLevel;
		}
		// Open to be learned, it takes its record's mark, if it has none yet.
		constexpr uint32 Marks = 6;
		if (Item.Standing == ESkillStanding::Learnable && Item.Mark.Playing() < 0 &&
			static_cast<uint32>(Item.First->Mark) < Marks)
		{
			Item.Mark.Change(Item.First->Mark == 0 ? -1 : 0x6F + 3 * (Item.First->Mark - 1));
		}
	}

	void FSkillScreen::SetMode(int32 Mode)
	{
		if (CurrentMode != Mode)
		{
			ModeFrames = 0;
			LastMode = CurrentMode;
			CurrentMode = Mode;
		}
	}

	void FSkillScreen::ToPage(int32 Number)
	{
		if (Camera.Page != Number)
		{
			Camera.Before = Camera.Page;
			Camera.Page = Number;
			Camera.Age = 0;
		}
	}

	void FSkillScreen::SetItemsStep(uint16 Step)
	{
		for (FSkillItem& Item : Shown)
		{
			Item.Sequence.SetStep(0, Step);
		}
	}

	int32 FSkillScreen::KeyLine() const
	{
		const bool bBrowsing = Running() && Sequence.Steps()[1] == AtTree && Sequence.Steps()[2] == Browsing;
		return bBrowsing && bKeysShown ? Camera.Page == 1 ? Text::KeysOnPage : Text::KeysOnTree : -1;
	}

	bool FSkillScreen::Affordable(const FScreenFrame& Frame) const
	{
		const FSkillRecord* Next = Skills::LevelRecord(ChosenItem->Skill, ChosenItem->Level + 1);
		if (Next == nullptr)
		{
			return false;
		}
		const FRefinedPlayer& Player = Frame.Player;
		switch (ChosenItem->Standing)
		{
		case ESkillStanding::Learnable:
			if (Next->Kind == 1)
			{
				return static_cast<uint32>(Next->StockCost) <= static_cast<uint32>(Player.SkillPoints);
			}
			return Next->Kind != 0 || Next->PrismCost <= static_cast<int32>(Player.Inventory.CountItem(Prism));
		case ESkillStanding::Raisable:
			return static_cast<uint32>(Next->StockCost) <= static_cast<uint32>(Player.Stock);
		default:
			return false;
		}
	}

	void FSkillScreen::AskPrice(FScreenFrame& Frame)
	{
		Frame.PlaySound(MenuSound::Decided);
		if (ChosenItem != nullptr)
		{
			Sequence.SetStep(2, Affordable(Frame) ? Asked : Refused);
		}
		Sequence.StopRepeating = true;
	}

	void FSkillScreen::EaseSpeed(const FScreenFrame& Frame)
	{
		using enum ELogicalInput;
		const bool bHastened = Frame.Held(MenuConfirm) || Frame.Held(MenuCancel) || Frame.Held(MenuSquare) ||
			Frame.Held(MenuTriangle) || Frame.Held(MenuOther);
		SpritePace += ((bHastened ? 2.0f : 1.0f) - SpritePace) * 0.1f;
	}

	bool FSkillScreen::Told(FScreenFrame& Frame, uint32 Level, int32 Message, float Down, int32 Name)
	{
		FMessageDialog& Dialog = Frame.Screens.Message;
		if (Sequence.OnEntry(Level, true))
		{
			Dialog.Show(Message);
			Dialog.NameSkill(Name);
			Dialog.Lower(Down);
		}
		return Dialog.Closed();
	}

	bool FSkillScreen::LinksLit(uint32 Level)
	{
		if (ChosenItem == nullptr)
		{
			return true;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetItemsStep(FSkillItem::LinksLighting);
			}
			if (ChosenItem->bChosen && std::all_of(ChosenItem->Links.begin(), ChosenItem->Links.end(),
				[](const FSkillLink& Link) { return Link.bLit; }))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// As long again as its first link's points take to light one after another.
			int32 Time = 0;
			if (ChosenItem->bChosen && !ChosenItem->Links.empty())
			{
				const std::vector<FAbilityLinkPoint>& Points = ChosenItem->Links.front().Record->Points;
				Time = 1 < Points.size() ? Points[1].Frame - Points[0].Frame : 0;
			}
			return Time <= static_cast<int32>(Sequence.Ages()[Level]);
		}
		default:
			return false;
		}
	}

	void FSkillScreen::WhileOpening(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			bHidden = true;
			Sequence.SetStep(1, bInPlay && PendingSkill(Frame) ? 1 : 2);
			return;
		case 1:
			// The skill found is told of first, with the icon of the item that brought it.
			if (Sequence.OnEntry(1, true))
			{
				FMessageDialog& Dialog = Frame.Screens.Message;
				Dialog.Show(Text::Found, SkillAcquisitionItem(Frame.Player.Progress.NextPendingSkill(Character)));
				FDialogPicture Icon;
				Icon.Sheet = FDialogPicture::ESheet::Items;
				Icon.Scale = 0.55f;
				Icon.bItemIcon = true;
				Dialog.SetPicture(Icon);
			}
			if (Frame.Screens.Message.Gone())
			{
				Sequence.SetStep(1, 2);
			}
			return;
		case 2:
			bHidden = false;
			if (Sequence.OnEntry(1, true))
			{
				Frame.Screens.Fade.Begin(FScreenFade::EWay::In, ScreenFade);
			}
			if (Frame.Screens.Fade.Over(FScreenFade::EWay::In))
			{
				Sequence.SetStep(0, ScreenStep::Running);
			}
			return;
		default:
			return;
		}
	}

	void FSkillScreen::WhileRunning(FScreenFrame& Frame)
	{
		const bool bBegun = Sequence.OnEntry(0, true);
		switch (Sequence.Steps()[1])
		{
		case AtTree:
			if (Sequence.OnEntry(1, true))
			{
				SetItemsStep(FSkillItem::AtRest);
				SpritePace = 1.0f;
			}
			Cursor.bHeld = bLesson;
			Browse(Frame, bBegun);
			return;
		case AtLearning:
			Learn(Frame);
			return;
		case AtRaising:
			Raise(Frame);
			return;
		case AtClose:
			Sequence.SetStep(0, ScreenStep::Closing);
			return;
		default:
			return;
		}
	}

	void FSkillScreen::Browse(FScreenFrame& Frame, bool bBegun)
	{
		switch (Sequence.Steps()[2])
		{
		case Browsing:
		{
			const bool bEntered = Sequence.OnEntry(2, true);
			SetMode(SkillScreenMode::Browsing);
			if (PendingSkill(Frame))
			{
				// A skill found is learned at once, its item shown a moment first.
				FSkillItem* Found = Find(Frame.Player.Progress.NextPendingSkill(Character));
				if (Found == nullptr)
				{
					bHidden = true;
					Sequence.SetStep(0, ScreenStep::Closed);
					return;
				}
				ChosenItem = Found;
				if (bBegun || !bEntered)
				{
					Cursor.Place = {Found->Node->X, Found->Node->Y};
					if (FoundFrames <= Sequence.Ages()[2])
					{
						Sequence.SetStep(1, AtLearning);
					}
					return;
				}
				Frame.Screens.CrossFade.Begin(FoundFade);
			}
			else if (bFirstTime)
			{
				bFirstTime = false;
				ToPage(1);
				Sequence.SetStep(2, PageOpening);
			}
			else if (!bLesson)
			{
				using enum ELogicalInput;
				if (Frame.Pressed(MenuConfirm))
				{
					if (!bPageOpen)
					{
						ToPage(1);
						Sequence.SetStep(2, PageOpening);
					}
					else
					{
						AskPrice(Frame);
					}
				}
				else if (Frame.Pressed(MenuCancel))
				{
					if (!bPageOpen)
					{
						Frame.PlaySound(MenuSound::Cancelled);
						Frame.Inputs.Suppress(Pause);
						Sequence.SetStep(1, AtClose);
					}
					else
					{
						if (Camera.Page != Camera.Before)
						{
							std::swap(Camera.Page, Camera.Before);
							Camera.Age = 0;
						}
						Sequence.SetStep(2, PageClosing);
					}
				}
				else if (Frame.Pressed(MenuView))
				{
					bLevelsShown = !bLevelsShown;
				}
				else if (Frame.Pressed(MenuEquip))
				{
					bKeysShown = !bKeysShown;
				}
			}
			else
			{
				Lesson(Frame);
			}
			// The cursor is on the nearest item within its reach.
			FSkillItem* Nearest = nullptr;
			uint32 Least = 100000;
			for (FSkillItem& Item : Shown)
			{
				const float Across = Cursor.Place[0] - Item.Node->X, Down = Cursor.Place[1] - Item.Node->Y;
				const uint32 Distance = static_cast<uint32>(static_cast<int64>(std::sqrt(Across * Across + Down * Down)));
				if (Distance < Least && Distance < Reach)
				{
					Nearest = &Item;
					Least = Distance;
				}
			}
			PageRefreshCount += Nearest != ChosenItem ? 1 : 0;
			ChosenItem = Nearest;
			return;
		}
		case Refused:
		{
			SetMode(SkillScreenMode::Dialog);
			FMessageDialog& Dialog = Frame.Screens.Message;
			if (ChosenItem != nullptr)
			{
				const bool bSkill = ChosenItem->First != nullptr && ChosenItem->First->Kind == 0;
				int32 Message = -1;
				switch (ChosenItem->Standing)
				{
				case ESkillStanding::Shut: Message = bSkill ? Text::NotAcquired : Text::Unable; break;
				case ESkillStanding::Learnable: Message = bSkill ? Text::NotAcquired : Text::FewPoints; break;
				case ESkillStanding::Raisable: Message = Text::FewPhozons; break;
				case ESkillStanding::Highest: Message = bSkill ? Text::AtHighest : Text::HasIt; break;
				}
				if (Sequence.OnEntry(3, true))
				{
					Dialog.Show(Message);
				}
				if (!Dialog.Closed())
				{
					return;
				}
			}
			Sequence.SetStep(2, Browsing);
			Sequence.StopRepeating = true;
			return;
		}
		case Asked:
		{
			SetMode(SkillScreenMode::Dialog);
			FQuestionDialog& Question = Frame.Screens.Question;
			if (ChosenItem != nullptr)
			{
				if (Sequence.OnEntry(2, true))
				{
					const FSkillRecord* First = ChosenItem->First;
					if (ChosenItem->Standing == ESkillStanding::Raisable)
					{
						Question.Ask(Text::AskRaise);
						if (const FSkillRecord* Next = Skills::LevelRecord(ChosenItem->Skill, ChosenItem->Level + 1))
						{
							Question.Fill(Next->Name, Next->StockCost);
						}
					}
					else if (ChosenItem->Standing == ESkillStanding::Learnable && First != nullptr)
					{
						Question.Ask(First->Kind == 0 ? Text::AskSkill : Text::AskAbility);
						Question.Fill(First->Name, First->Kind == 0 ? First->PrismCost : First->StockCost);
					}
					return;
				}
				if (!Question.Closed())
				{
					return;
				}
				if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					if (ChosenItem->Standing == ESkillStanding::Raisable)
					{
						Sequence.SetStep(1, AtRaising);
						return;
					}
					if (ChosenItem->Standing == ESkillStanding::Learnable)
					{
						Sequence.SetStep(1, AtLearning);
						return;
					}
				}
			}
			Sequence.SetStep(2, Browsing);
			Sequence.StopRepeating = true;
			return;
		}
		case PageOpening:
		case PageClosing:
		{
			const bool bOpening = Sequence.Steps()[2] == PageOpening;
			SetMode(bOpening ? SkillScreenMode::PageOpening : SkillScreenMode::PageClosing);
			if (Sequence.OnEntry(2, true))
			{
				Page.bChanged = false;
			}
			else if (Page.bChanged)
			{
				Sequence.SetStep(2, Browsing);
				bPageOpen = bOpening;
			}
			return;
		}
		default:
			return;
		}
	}

	void FSkillScreen::Lesson(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[3])
		{
		case 0:
			if (Sequence.OnEntry(3, true))
			{
				if (LessonStep == 3)
				{
					Sequence.SetStep(3, 3);
					return;
				}
				LessonStep = 1;
			}
			else if (LessonStep == 2)
			{
				Sequence.NextStep(3);
			}
			return;
		case 1:
			LessonStep = 2;
			Camera.Zoom = std::max(Camera.Zoom - LessonZoomStep, LessonZoom);
			if (LessonWait < Sequence.Ages()[3])
			{
				Sequence.NextStep(3);
			}
			return;
		case 2:
			LessonStep = 2;
			if (Sequence.OnEntry(3, true) && Cursor.Sequence.Steps()[0] != 1)
			{
				Cursor.LeadSkill = LessonSkill;
				Cursor.Sequence.SetStep(0, 1);
			}
			if (Cursor.Sequence.Steps()[0] == 0)
			{
				Sequence.NextStep(3);
			}
			return;
		case 3:
			LessonStep = 3;
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				AskPrice(Frame);
			}
			return;
		default:
			return;
		}
	}

	void FSkillScreen::Learn(FScreenFrame& Frame)
	{
		FSkillItem* Item = ChosenItem;
		if (Item == nullptr)
		{
			Sequence.SetStep(1, AtTree);
			Sequence.StopRepeating = true;
			return;
		}
		switch (Sequence.Steps()[2])
		{
		case 0:
			EaseSpeed(Frame);
			SetMode(SkillScreenMode::Learning);
			if (Sequence.OnEntry(2, true))
			{
				SetItemsStep(FSkillItem::InLearning);
			}
			if (3 <= Item->Sequence.Steps()[1])
			{
				Sequence.SetStep(2, 1);
			}
			return;
		case 1:
			if (Told(Frame, 3, Text::Learned, Frame.Objects.Parameters().Float(Parameter::LearnedLowered),
				Item->First != nullptr ? Item->First->Name : -1))
			{
				Sequence.SetStep(2, 2);
				Sequence.StopRepeating = true;
			}
			return;
		case 2:
			SetMode(SkillScreenMode::Lighting);
			EaseSpeed(Frame);
			if (LinksLit(3))
			{
				Sequence.SetStep(2, 3);
				if (Camera.Page == 1)
				{
					Frame.Screens.CrossFade.Begin(PageFade);
					Sequence.StopRepeating = true;
				}
			}
			return;
		case 3:
			SetMode(SkillScreenMode::Learned);
			if (Sequence.OnEntry(2, true))
			{
				SetItemsStep(FSkillItem::AfterLearning);
				FRefinedPlayer& Player = Frame.Player;
				const FSkillRecord* First = Item->First;
				// A skill found is learned for nothing.
				if (!PendingSkill(Frame) && First != nullptr)
				{
					if (First->Kind == 0)
					{
						Player.Inventory.SetCount(Prism, static_cast<int32>(Player.Inventory.CountItem(Prism)) -
							First->PrismCost);
					}
					else
					{
						Player.SkillPoints -= First->StockCost;
					}
				}
				Player.Progress.IncreaseSkillLevel(Item->Skill);
				Refresh(*Item, Frame);
				++PageRefreshCount;
				Frame.Objects.Lessons.LearnedSkill(Frame.Objects, Item->Skill);
				if (Item->Skill == RiseSkill)
				{
					Player.GiveLearnedRise();
				}
				Frame.Objects.Trophies.Learn(Player.Character, First != nullptr && First->Kind != 0, Player.Progress);
			}
			if (LearnedFrames <= Sequence.Ages()[2])
			{
				Sequence.SetStep(1, AtTree);
			}
			return;
		default:
			return;
		}
	}

	void FSkillScreen::Raise(FScreenFrame& Frame)
	{
		FSkillItem* Item = ChosenItem;
		if (Item == nullptr)
		{
			Sequence.SetStep(1, AtTree);
			Sequence.StopRepeating = true;
			return;
		}
		switch (Sequence.Steps()[2])
		{
		case 0:
			SetMode(SkillScreenMode::Raising);
			EaseSpeed(Frame);
			if (Sequence.OnEntry(2, true))
			{
				SetItemsStep(FSkillItem::InRaising);
			}
			if (2 <= Item->Sequence.Steps()[1])
			{
				Sequence.SetStep(2, 1);
			}
			return;
		case 1:
			if (Told(Frame, 3, Text::Raised, 0.0f, Item->First != nullptr ? Item->First->Name : -1))
			{
				Sequence.SetStep(2, 2);
				if (Camera.Page == 1)
				{
					Frame.Screens.CrossFade.Begin(PageFade);
					Sequence.StopRepeating = true;
				}
			}
			return;
		case 2:
			SetMode(SkillScreenMode::Lighting);
			EaseSpeed(Frame);
			if (Sequence.OnEntry(2, true))
			{
				FRefinedPlayer& Player = Frame.Player;
				if (const FSkillRecord* Next = Skills::LevelRecord(Item->Skill, Item->Level + 1))
				{
					const uint32 Left = static_cast<uint32>(Player.Stock) - static_cast<uint32>(Next->StockCost);
					Player.Stock = static_cast<int32>(std::min(Left, static_cast<uint32>(Player.StockLimit)));
				}
				Player.Progress.IncreaseSkillLevel(Item->Skill);
				Refresh(*Item, Frame);
				++PageRefreshCount;
			}
			if (LinksLit(3))
			{
				Sequence.SetStep(1, AtTree);
			}
			return;
		default:
			return;
		}
	}

	void FSkillScreen::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			// Her save keeps which abilities stood open to be learned.
			for (const FSkillItem& Item : Shown)
			{
				if (Item.IsAbility())
				{
					Frame.Player.Progress.AbilityMarks[static_cast<std::size_t>(Item.Skill)] =
						Item.Standing == ESkillStanding::Learnable ? 1 : 0;
				}
			}
			// What she has learned here is hers to use from now on: the skill menu and her gauge's bonuses know it.
			Frame.Player.RefreshSkills();
			Frame.Screens.Fade.Begin(FScreenFade::EWay::Out, ScreenFade);
		}
		if (Frame.Screens.Fade.Over(FScreenFade::EWay::Out))
		{
			bHidden = true;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FSkillScreen::Carry(FScreenFrame& Frame)
	{
		if (Step() == ScreenStep::Made || Step() == ScreenStep::Closed)
		{
			return;
		}
		// Its parts in the order they were made: the cursor, the background, the page, the items; then the camera and
		// the views; the mode's age.
		StepCursor(Frame);
		StepBackground();
		StepPage(Frame);
		for (FSkillItem& Item : Shown)
		{
			StepItem(Item, Frame);
		}
		StepCamera(Frame);
		++ModeFrames;
	}

	void FSkillScreen::StepCursor(FScreenFrame& Frame)
	{
		++Cursor.Age;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Cursor.Sequence.Update([&](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			if (Cursor.Sequence.Steps()[0] != 1)
			{
				if (!Cursor.bHeld)
				{
					Hand(Frame);
				}
				return true;
			}
			// The lesson leads it to its skill's item.
			if (Cursor.Sequence.Steps()[1] != 0)
			{
				Cursor.Sequence.SetStep(0, 0);
				return true;
			}
			if (Cursor.Sequence.OnEntry(1, true))
			{
				Cursor.Target = Find(Cursor.LeadSkill);
				Cursor.Age = 0;
				Cursor.From = Cursor.Place;
			}
			if (Cursor.Target == nullptr)
			{
				Cursor.Sequence.SetStep(0, 0);
				return true;
			}
			const float Progress = Moved(Parameters, Parameter::CursorLead, Cursor.Age);
			Cursor.Place = {Progress * Cursor.Target->Node->X + (1.0f - Progress) * Cursor.From[0],
				Progress * Cursor.Target->Node->Y + (1.0f - Progress) * Cursor.From[1]};
			if (Parameters.Int(Parameter::CursorLead) <= Cursor.Age)
			{
				Cursor.Sequence.NextStep(1);
			}
			return true;
		});
		Cursor.Place = {Cursor.Place[0] < CursorExtent[0] ? CursorExtent[0] : std::min(CursorExtent[2], Cursor.Place[0]),
			Cursor.Place[1] < CursorExtent[1] ? CursorExtent[1] : std::min(CursorExtent[3], Cursor.Place[1])};
		for (std::size_t Index = 0; Index < Cursor.Parts.size(); ++Index)
		{
			FSkillSprite& Part = Cursor.Parts[Index];
			const bool bOnUnlearned = Index == 0 && ChosenItem != nullptr &&
				static_cast<int32>(ChosenItem->Standing) < static_cast<int32>(ESkillStanding::Raisable);
			Part.SetState(ChosenItem != nullptr ? 0 : 1, false, bOnUnlearned ? UnlearnedOffset : 0);
			Part.bLit = true;
			Part.Step(CurrentMode, ModeFrames, SpritePace, Views.Seen);
		}
	}

	void FSkillScreen::Hand(FScreenFrame& Frame)
	{
		using Input = ELogicalInput;
		std::array<float, 2> Stick{};
		const bool bAnswers = !PendingSkill(Frame) && (CurrentMode == SkillScreenMode::Browsing ||
			CurrentMode == SkillScreenMode::PageOpening || CurrentMode == SkillScreenMode::PageClosing);
		if (bAnswers)
		{
			if (Frame.Held(Input::StickUp) || Frame.Held(Input::StickDown) || Frame.Held(Input::StickLeft) ||
				Frame.Held(Input::StickRight))
			{
				Cursor.bFree = true;
			}
			Stick = {StickPace * (Frame.Value(Input::StickRight) - Frame.Value(Input::StickLeft)),
				StickPace * (Frame.Value(Input::StickDown) - Frame.Value(Input::StickUp))};
			const int32 Way = PadWay(Frame.Pressed(Input::PadUp), Frame.Pressed(Input::PadDown),
				Frame.Pressed(Input::PadLeft), Frame.Pressed(Input::PadRight));
			if (Way < 0)
			{
				if (Cursor.bFree)
				{
					Cursor.Place = {Cursor.Place[0] + Stick[0], Cursor.Place[1] + Stick[1]};
				}
			}
			else
			{
				Cursor.bFree = false;
				const float Radians = static_cast<float>(Way) * std::numbers::pi_v<float> / 180.0f;
				const std::array<float, 2> Toward{std::cos(Radians), std::sin(Radians)};
				const FSkillItem* const Was = Cursor.Target;
				const std::array<float, 2> From = Was != nullptr ? std::array<float, 2>{Was->Node->X, Was->Node->Y}
					: Cursor.Place;
				// The nearest item that way, in the first band holding any.
				const FSkillItem* Found = nullptr;
				for (const FBand& Band : Bands)
				{
					const float Least = std::bit_cast<float>(Band.Cosine);
					float Nearest = Band.Reach;
					for (const FSkillItem& Item : Shown)
					{
						const float Across = Item.Node->X - From[0], Down = Item.Node->Y - From[1];
						const float Distance = std::sqrt(Across * Across + Down * Down);
						if (Distance < SeekLeast || Nearest <= Distance)
						{
							continue;
						}
						if (Least < (Across * Toward[0] + Down * Toward[1]) / Distance)
						{
							Found = &Item;
							Nearest = Distance;
						}
					}
					if (Found != nullptr)
					{
						break;
					}
				}
				if (Was == nullptr || Found != nullptr)
				{
					Cursor.Target = Found;
					if (Found != Was)
					{
						Cursor.Age = 0;
						Cursor.From = Cursor.Place;
					}
				}
			}
		}
		if (!Cursor.bFree)
		{
			if (Cursor.Target != nullptr)
			{
				const float Progress = Moved(Frame.Objects.Parameters(), Parameter::CursorMove, Cursor.Age);
				Cursor.Place = {Progress * Cursor.Target->Node->X + (1.0f - Progress) * Cursor.From[0],
					Progress * Cursor.Target->Node->Y + (1.0f - Progress) * Cursor.From[1]};
			}
			return;
		}
		// Let go, it is drawn to the item it is on.
		Cursor.Target = ChosenItem;
		if (std::numeric_limits<float>::epsilon() <= Stick[0] * Stick[0] + Stick[1] * Stick[1] || ChosenItem == nullptr)
		{
			return;
		}
		const float Across = ChosenItem->Node->X - Cursor.Place[0], Down = ChosenItem->Node->Y - Cursor.Place[1];
		const float Distance = std::sqrt(Across * Across + Down * Down);
		if (Distance < std::numeric_limits<float>::epsilon())
		{
			return;
		}
		const float Pull = std::min(Distance, (PullReach - Distance) * (PullReach - Distance) * PullStrength);
		Cursor.Place = {Cursor.Place[0] + Across / Distance * Pull, Cursor.Place[1] + Down / Distance * Pull};
	}

	void FSkillScreen::StepCamera(const FScreenFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Camera.Age = std::min(Camera.Age + 1, CameraAges);
		const float Slide = Parameters.Float(Parameter::Slide);
		if (Camera.Page == 1 && Camera.Before == 0)
		{
			Camera.Progress = Eased(Parameters, Parameter::SlideToPage, Camera.Age);
			Camera.Slide = Slide * Camera.Progress;
		}
		else if (Camera.Page == 0 && Camera.Before == 1)
		{
			Camera.Progress = Eased(Parameters, Parameter::SlideFromPage, Camera.Age);
			Camera.Slide = Slide * (1.0f - Camera.Progress);
		}
		else
		{
			Camera.Progress = 1.0f;
			Camera.Slide = Camera.Page == 1 ? Slide : 0.0f;
		}
		if (CurrentMode == SkillScreenMode::Browsing)
		{
			if (Frame.Held(ELogicalInput::RightStickUp))
			{
				Camera.Zoom = std::min(Camera.Zoom + ZoomIn, Parameters.Float(Parameter::ZoomNearest));
			}
			else if (Frame.Held(ELogicalInput::RightStickDown))
			{
				Camera.Zoom = std::max(Camera.Zoom - ZoomOut, Parameters.Float(Parameter::ZoomFarthest));
			}
		}
		PlaceViews();
	}

	void FSkillScreen::PlaceViews()
	{
		// The tree's view fills the screen at the zoom, at least, and follows the cursor, held within the bounds.
		float Across = Camera.Slide - Cursor.Place[0], Down = CursorHeight - Cursor.Place[1];
		const float Scale = std::max(std::max(ScreenWidth / (Extent[2] - Extent[0]), ScreenHeight / (Extent[3] - Extent[1])),
			Camera.Zoom);
		const float HalfWidth = (ScreenWidth / Scale) * 0.5f, HalfHeight = (ScreenHeight / Scale) * 0.5f;
		if (Extent[2] < HalfWidth - Across)
		{
			Across = Across + ((HalfWidth - Across) - Extent[2]);
		}
		else if (-HalfWidth - Across < Extent[0])
		{
			Across = Across - (Extent[0] - (-HalfWidth - Across));
		}
		if (Extent[3] < HalfHeight - Down)
		{
			Down = Down + ((HalfHeight - Down) - Extent[3]);
		}
		else if (-HalfHeight - Down < Extent[1])
		{
			Down = Down - (Extent[1] - (-HalfHeight - Down));
		}
		Views.Scale = Scale;
		Views.Offset = {Across, Down};
		// What of the tree the screen shows, and that narrowed for the names.
		Views.Seen = {-HalfWidth - Across, -HalfHeight - Down, HalfWidth - Across, HalfHeight - Down};
		Views.Within = {Views.Seen[0] + NamesInset, Views.Seen[1] + NamesInset, Views.Seen[2] - NamesInset,
			Views.Seen[3] - NamesInset};
		const float Beside = HalfWidth * (Wider - 1.0f);
		Views.Seen[0] -= Beside;
		Views.Seen[2] += Beside;
	}

	void FSkillScreen::PosePictures()
	{
		if (bHidden || bPaused)
		{
			return;
		}
		// As the program draws them: the cursor, the background, the items, then the page's frame.
		for (FSkillSprite& Part : Cursor.Parts)
		{
			Part.Draw(0.0f, Cursor.Place, TreeView);
		}
		const std::array<float, 2> BackgroundPlace{Tree.BackgroundX, Tree.BackgroundY};
		for (FSkillSprite& Part : Background.Parts)
		{
			Part.Draw(1.0f, BackgroundPlace, FarView);
		}
		Background.Picture.Pose(Placed(0.0f, BackgroundY, BackgroundScale[0], BackgroundScale[1]), NearView, 0);
		for (FSkillItem& Item : Shown)
		{
			DrawItem(Item);
		}
		Page.Frame.SetAlpha(255);
		Page.Frame.Pose(Placed(0.0f, 0.0f), PageView, 0);
		// Out of a wider picture it goes as much farther, by as much of the way as it has gone.
		if (const auto& Tracks = Page.Frame.Picture().Tracks; 1.0f < Wider && static_cast<std::size_t>(Character) < Tracks.size())
		{
			const float Gone = std::clamp(Tracks[static_cast<std::size_t>(Character)].World.Rows[3][0] / PageAway, 0.0f, 1.0f);
			Page.Frame.Pose(Placed(Gone * ScreenWidth * 0.5f * (Wider - 1.0f), 0.0f), PageView, 0);
		}
	}

	void FSkillScreen::DrawItem(FSkillItem& Item)
	{
		const std::array<float, 2> Place{Item.Node->X, Item.Node->Y};
		for (FSkillSprite& Part : Item.Parts)
		{
			Part.Draw(0.0f, Place, TreeView);
		}
		for (FSkillLink& Link : Item.Links)
		{
			Link.bSeen = LineInSight(Link, Views.Seen);
			if (!Link.bSeen)
			{
				continue;
			}
			const uint8 Alpha = static_cast<uint8>(static_cast<int32>(Link.ZoomShare * PointsZoomAlpha + PointsAlpha));
			for (std::size_t Index = 0; Index < Link.Points.size(); ++Index)
			{
				FSkillPoint& Point = Link.Points[Index];
				const FAbilityLinkPoint& At = Link.Record->Points[Index];
				Point.Picture.SetAlpha(Alpha);
				if (!Point.bCulled)
				{
					Point.Picture.Pose(Placed(At.X + Place[0], At.Y + Place[1]), TreeView, 0);
				}
			}
		}
		// The name and the level while they are shown, and the name stands within the narrowed sight.
		const float NameX = Place[0], NameY = Place[1] + NameBelow;
		const std::array<float, 4>& Within = Views.Within;
		Item.bNamed = Item.LevelAlpha != 0 && Within[1] <= NameY && NameY <= Within[3] && NameX <= Within[2] &&
			Within[0] <= NameX;
		if (Item.bNamed && (Item.Standing == ESkillStanding::Raisable || Item.Standing == ESkillStanding::Highest))
		{
			Item.Plate.SetAlpha(static_cast<uint8>(Item.LevelAlpha));
			Item.Plate.Pose(Placed(Place[0], Place[1] + LevelBelow, LevelScale, LevelScale), TreeView, PlateOrder);
		}
		if (Item.Standing == ESkillStanding::Learnable)
		{
			Item.Mark.SetColour(Item.Colour);
			Item.Mark.Pose(Placed(Place[0], Place[1]), TreeView, OverOrder);
		}
		Item.Flash.Pose(Placed(Place[0], Place[1]), TreeView, OverOrder);
		Item.Glow.Pose(Placed(Place[0], Place[1]), TreeView, OverOrder);
	}

	void FSkillScreen::StepPage(const FScreenFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Page.Sequence.Update([&](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			const uint16 Change = Page.Sequence.Steps()[0];
			if (Change == 0)
			{
				if (!Page.bChanged)
				{
					if (CurrentMode == SkillScreenMode::PageClosing)
					{
						Page.Sequence.SetStep(0, 2);
					}
					else if (CurrentMode == SkillScreenMode::PageOpening)
					{
						Page.Sequence.SetStep(0, 1);
					}
				}
				return true;
			}
			// Opening, the tree fades and the page comes; closing, the other way about.
			const bool bOpening = Change == 1;
			int32& Leaving = bOpening ? Page.Far : Page.Near;
			int32& Coming = bOpening ? Page.Near : Page.Far;
			switch (Page.Sequence.Steps()[1])
			{
			case 0:
				if (Page.Sequence.OnEntry(1, true))
				{
					Page.bChanged = false;
					Page.Near = bOpening ? 0 : 255;
					Page.Far = bOpening ? 255 : 0;
				}
				Leaving -= Parameters.Int(bOpening ? Parameter::FarFall : Parameter::NearFall);
				if (Leaving < 0)
				{
					Leaving = 0;
					Page.Sequence.NextStep(1);
				}
				return true;
			case 1:
				if (Page.Sequence.OnEntry(1, true))
				{
					Page.Frame.Restart(bOpening ? PageOpens : PageCloses, 1.0f);
				}
				if (Page.Frame.Marked())
				{
					Page.Sequence.NextStep(1);
				}
				return true;
			case 2:
				Coming += Parameters.Int(bOpening ? Parameter::NearRise : Parameter::FarRise);
				if (255 < Coming)
				{
					Coming = 255;
					Page.bChanged = true;
					Page.Sequence.SetStep(0, 0);
				}
				return true;
			default:
				return true;
			}
		});
		if (ChosenItem != nullptr)
		{
			Page.bAbility = ChosenItem->IsAbility();
		}
		Page.SkillAlpha = Page.bAbility ? std::max(Page.SkillAlpha - PanelAlphaStep, 0)
			: std::min(Page.SkillAlpha + PanelAlphaStep, 255);
		Page.Frame.Step();
	}
}
