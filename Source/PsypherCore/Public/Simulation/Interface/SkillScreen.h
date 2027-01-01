#pragma once

#include "Formats/AbilityTree.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <vector>

namespace Psypher
{
	class FLessons;
	struct FSkillRecord;

	/** What the skills screen is doing, as its items, sprites and links read it; each change counts its age anew. */
	namespace SkillScreenMode
	{
		constexpr int32 None = 0, Browsing = 1, Dialog = 2, PageOpening = 3, PageClosing = 4, Learning = 5, Raising = 6,
			Lighting = 7, Learned = 8;
	}

	/** Where a skill stands on her tree. */
	enum class ESkillStanding : int32
	{
		/** Not learned, and no skill learned that leads to it. */
		Shut = 0,
		/** Not learned, and open to be: a skill that leads to it learned, none leading to it, or found and pending. */
		Learnable = 1,
		Raisable = 2,
		Highest = 3,
	};

	/** The sheets the skills screen's sprites are drawn from: its common one, and each character's skills' and abilities'
	 * (whose sheet holds the tree's background picture too). */
	struct FSkillScreenSheets
	{
		const FSpriteAnimationSet* Common = nullptr;
		std::array<const FSpriteAnimationSet*, 5> Skills{}, Abilities{};
		/** A part's sheet by its number (0 the common, 1-5 the skills', 6-10 the abilities'). */
		const FSpriteAnimationSet* Sheet(int32 Number) const;
	};

	/**
	 * A picture of the tree in the character's own colours: an animation of five tracks shows only the character's, the
	 * others hidden and held still.
	 */
	class PSYPHERCORE_API FCharacterSprite : public FScreenSprite
	{
	public:
		int32 Character = 0;

		void Change(int32 Animation);
		void Restart(int32 Animation, float Pace = 1.0f);

	private:
		void ShowCharacter();
	};

	/** A box (x0, y0, x1, y1) wholly outside what a view shows (x0, y0, x1, y1). */
	inline bool OutOfSight(const std::array<float, 4>& Box, const std::array<float, 4>& Seen)
	{
		return !(Seen[1] <= Box[3] && Box[1] <= Seen[3] && Box[0] <= Seen[2] && Seen[0] <= Box[2]);
	}

	/** One of the tree's sprites: the animation each of its states plays, the state it is in, and its picture. */
	class PSYPHERCORE_API FSkillSprite
	{
	public:
		const FAbilityPart* Record = nullptr;
		FCharacterSprite Picture;
		/** Its order among those drawn on its layer. */
		int32 Order = 0;
		/** Its state (below 0: hidden). */
		int32 State = -1;
		/** Shown whole through a learning's or raising's dimming: asked anew each frame. */
		bool bLit = false;
		/** Drawn last frame, and wholly outside the view since: not drawn. */
		bool bCulled = false;

		/** A state taken: unchanged unless asked again (posed anew then); an offset added to the state's animation. */
		void SetState(int32 Number, bool bAgain = false, int32 Offset = 0);
		/** An ability's icon's tracks shown for a state, by the ability's own track: the plain state (0) leaves its
		 * animation's own, the learning's (1), the chosen and the lit (2, 3) show only the ability's. */
		void ShowTracks(int32 Number, int32 IconTrack);
		/** One frame at a pace, unless hidden: culled by the view seen (x0, y0, x1, y1); as a mode begins, its colour
		 * toward dim in a learning's or raising's start unless it is lit, else toward white. */
		void Step(int32 Mode, int32 ModeAge, float Pace, const std::array<float, 4>& Seen);
		/** Posed as drawn, unless hidden or culled: at a place plus its own, its scale grown, on a view. */
		void Draw(float Grow, const std::array<float, 2>& Place, int16 View);
	};

	/** A point of a link, and whether it is culled (left at rest, unless its item is the chosen). */
	struct FSkillPoint
	{
		FCharacterSprite Picture;
		bool bCulled = false;
	};

	/** A vertex of a light line: its place and its texture's coordinates (0-1). */
	struct FLightLineVertex
	{
		float X = 0.0f, Y = 0.0f, U = 0.0f, V = 0.0f;
	};

	/** A link from an item to the item of another skill, its points lit one after another as a learning goes. */
	struct FSkillLink
	{
		const FAbilityLink* Record = nullptr;
		std::vector<FSkillPoint> Points;
		/** A point has played out its lighting since none played anything else. */
		bool bLit = false;
		/** How far its light line reaches (0-1), and how bright it is drawn (0-255). */
		float Light = 0.0f;
		int32 Alpha = 0;
		/** Its light line: a strip of quads along its course, each four vertices (a segment's start and end), its whole
		 * length, and how many of its vertices come before the segment its light reaches into. */
		std::vector<FLightLineVertex> Strip;
		float Length = 0.0f;
		int32 Reach = 0;
		/** The zoom as a share from the farthest (0) through the default (0.5) to the nearest (1). */
		float ZoomShare = 0.0f;
		/** Its line's ends are within the view: it is drawn this frame. */
		bool bSeen = false;
	};

	/** An item of the tree: a node, its skill and where that stands, its sprites and links, and its own steps. */
	class PSYPHERCORE_API FSkillItem
	{
	public:
		/** Its own steps (level 0): at rest, the learning, the raising, the links lit, the learned. */
		static constexpr uint16 AtRest = 0;
		static constexpr uint16 InLearning = 1;
		static constexpr uint16 InRaising = 2;
		static constexpr uint16 LinksLighting = 3;
		static constexpr uint16 AfterLearning = 4;

		const FAbilityNode* Node = nullptr;
		int32 Skill = -1;
		ESkillStanding Standing = ESkillStanding::Shut;
		/** The skill's first level's record, and the level learned. */
		const FSkillRecord* First = nullptr;
		int32 Level = 0;
		/** Its next level is its highest, as last found while it was raisable. */
		bool bNextHighest = false;
		/** It is the item the cursor is on. */
		bool bChosen = false;
		std::vector<FSkillSprite> Parts;
		std::vector<FSkillLink> Links;
		/** The items whose links lead to it. */
		std::vector<const FSkillItem*> LedFrom;
		FTaskSequence Sequence;
		/** Its level's plate, the mark of an ability open to be learned, and the learning's and raising's two flashes. */
		FCharacterSprite Plate, Mark;
		FScreenSprite Flash, Glow;
		/** How strongly its name and level are shown (0-255). */
		int32 LevelAlpha = 0;
		/** Its colour (its mark's), dimmed through a learning's or raising's start. */
		FSpriteColour Colour{0xFF, 0xFF, 0xFF, 0xFF}, ColourTarget{0xFF, 0xFF, 0xFF, 0xFF};
		int16 ColourFrames = 0;
		/** Its name stands within the view, and is drawn this frame. */
		bool bNamed = false;
		/** What its level's text tells, as set when each of its own steps begins: mastered (at its highest), or its level
		 * of its highest. */
		bool bMasteredTold = false;
		int32 LevelTold = 0, HighestTold = 0;

		bool IsAbility() const;
		/** The first of its parts of a role from a role on (2 the frame, 3 the icon, 4 and 5 the marks), each looked for
		 * at its own place among them; or none. */
		FSkillSprite* FirstFrom(int32 Role);
		/** The part at a role's own place, when it is of that role. */
		FSkillSprite* OfRole(int32 Role);
	};

	/**
	 * The skills screen (Refined): her tree of skills and abilities, gone over with a cursor, a skill learned with her
	 * prisms and an ability with her skill points once a skill leading to it is learned, and each raised with her phozon
	 * stock. A page beside the tree tells of the item the cursor is on. Made each time it is opened, from her tree's file.
	 */
	class PSYPHERCORE_API FSkillScreen final : public FInterfaceScreen
	{
	public:
		/** Opened over the stage's play, a skill found and pending is told of as it opens. */
		FSkillScreen(const FAbilityTree& InTree, const FSkillScreenSheets& InSheets, FScreenFrame& Frame, bool bInInPlay);

		/** Its levels' own steps while it runs: the tree, a learning, a raising, the closing. */
		static constexpr uint16 AtTree = 0;
		static constexpr uint16 AtLearning = 1;
		static constexpr uint16 AtRaising = 2;
		static constexpr uint16 AtClose = 3;
		/** The tree's steps: browsing, a refusal told, a price asked, the page opening and closing. */
		static constexpr uint16 Browsing = 0;
		static constexpr uint16 Refused = 1;
		static constexpr uint16 Asked = 2;
		static constexpr uint16 PageOpening = 3;
		static constexpr uint16 PageClosing = 4;

		int32 Mode() const { return CurrentMode; }
		int32 ModeAge() const { return ModeFrames; }
		const std::vector<FSkillItem>& Items() const { return Shown; }
		/** The item the cursor is on, or none. */
		const FSkillItem* Chosen() const { return ChosenItem; }
		std::array<float, 2> CursorPlace() const { return Cursor.Place; }
		const std::vector<FSkillSprite>& CursorParts() const { return Cursor.Parts; }
		/** Not drawn: as it opens and once it has closed. */
		bool Hidden() const { return bHidden; }
		/** The page beside the tree is open; its change has played out. */
		bool PageOpen() const { return bPageOpen; }
		/** The page's words are drawn: while it opens or closes, and while it is open. */
		bool PageWordsShown() const;
		/** How many times the page has been told of the item anew: as the screen is built, as the cursor's item changes,
		 * and as a learning or raising takes its level. */
		uint32 PageRefreshes() const { return PageRefreshCount; }
		/** Her abilities are on the tree (all but Gwendolyn's before lesson 7): her skill points are shown too. */
		bool AbilitiesShown() const { return bAbilitiesOnTree; }
		/** Her abilities are open to her: any character's but Gwendolyn's, hers once lesson 7 has taught them or while it
		 * does. */
		static bool AbilitiesOpen(const FRefinedPlayer& Player, const FLessons& Lessons);
		bool PageChanged() const { return Page.bChanged; }
		/** The camera's page (1 the item's), the one before, their age; its slide, the slide's progress, its zoom. */
		int32 CameraPage() const { return Camera.Page; }
		int32 CameraBefore() const { return Camera.Before; }
		float CameraSlide() const { return Camera.Slide; }
		float CameraProgress() const { return Camera.Progress; }
		float Zoom() const { return Camera.Zoom; }
		/** Each item's level shown, and the key line shown. */
		bool ShowsLevels() const { return bLevelsShown; }
		bool ShowsKeys() const { return bKeysShown; }
		/** The key line shown at the foot (a message), or -1. */
		int32 KeyLine() const;
		/** The pace its sprites play at. */
		float Pace() const { return SpritePace; }
		/** The items' extent widened (the views'), and the cursor's bounds (x0, y0, x1, y1). */
		const std::array<float, 4>& Bounds() const { return Extent; }
		const std::array<float, 4>& CursorBounds() const { return CursorExtent; }
		/** The page's change: its near and far alphas, the skill panel's (0-255), and its frame's sprite. */
		int32 NearAlpha() const { return Page.Near; }
		int32 FarAlpha() const { return Page.Far; }
		int32 SkillPanelAlpha() const { return Page.SkillAlpha; }
		const FScreenSprite& PageFrame() const { return Page.Frame; }

		/** Its pictures posed as they are drawn, once all the frame's logic is through. */
		void PosePictures();

		/** The views it draws on: the far background's, the near one's (its picture), the tree's, the page's. */
		static constexpr int16 FarView = 0x33;
		static constexpr int16 NearView = 0x34;
		static constexpr int16 TreeView = 0x35;
		static constexpr int16 PageView = 0x36;
		/** The tree's view: its scale and its offset; what of the tree it shows (x0, y0, x1, y1), and that narrowed. */
		float ViewScale() const { return Views.Scale; }
		const std::array<float, 2>& ViewOffset() const { return Views.Offset; }
		const std::array<float, 4>& Seen() const { return Views.Seen; }
		const std::array<float, 4>& SeenWithin() const { return Views.Within; }
		/** The screen is so many times as wide as the original's: what stands beside that one's picture is seen too. */
		void SetWider(float Times) { Wider = Times; }
		/** The background's parts and its picture. */
		const std::vector<FSkillSprite>& BackgroundParts() const { return Background.Parts; }
		const FScreenSprite& BackgroundPicture() const { return Background.Picture; }
		/** How far the far and the near background follow the tree's view (0 not at all, 1 with it). */
		const std::array<float, 2>& ScrollRates() const { return BackgroundRates; }
		/** The character whose tree it is, and how bright the light lines are drawn at the farthest zoom (0-255). */
		int32 TreeCharacter() const { return Character; }
		int32 LineAlpha() const { return LightLineAlpha; }

		/** Lesson 7 runs on it, and where its part stands: 1 waiting for the lesson, 2 led by it, 3 the price asked. */
		bool InLesson() const { return bLesson; }
		int32 LessonStage() const { return LessonStep; }
		/** The lesson has said what it says over the screen's stage 1: the screen goes on. */
		void LessonGoesOn() { LessonStep = 2; }
		/** The lesson is through: the screen is its own again. */
		void LessonOver() { bLesson = false; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		/** They are stepped in its logic. */
		void FinishPictures() override {}

	private:
		struct FCursor
		{
			std::vector<FSkillSprite> Parts;
			FTaskSequence Sequence;
			std::array<float, 2> Place{}, From{};
			/** The item it goes for, and the skill the lesson leads it to. */
			const FSkillItem* Target = nullptr;
			int32 LeadSkill = -1;
			/** The frames since its move began. */
			int32 Age = 0;
			/** Moved by the stick, not by the pad; held still by the lesson. */
			bool bFree = false, bHeld = false;
		};
		struct FCamera
		{
			int32 Page = 0, Before = 0;
			int32 Age = 0;
			float Slide = 0.0f, Progress = 1.0f, Zoom = 1.15f;
		};
		struct FPage
		{
			FTaskSequence Sequence;
			FCharacterSprite Frame;
			int32 Near = 0, Far = 255, SkillAlpha = 255;
			bool bChanged = true;
			/** It tells of an ability. */
			bool bAbility = false;
		};
		struct FBackground
		{
			std::vector<FSkillSprite> Parts;
			FScreenSprite Picture;
		};
		struct FViews
		{
			float Scale = 1.0f;
			std::array<float, 2> Offset{};
			std::array<float, 4> Seen{}, Within{};
		};
		float Wider = 1.0f;

		void Build(FScreenFrame& Frame);
		void Refresh(FSkillItem& Item, const FScreenFrame& Frame) const;
		void SetMode(int32 Mode);
		void ToPage(int32 Number);
		FSkillItem* Find(int32 Skill);
		bool PendingSkill(const FScreenFrame& Frame) const;
		/** The chosen item's next level can be paid for (none: refused). */
		bool Affordable(const FScreenFrame& Frame) const;
		/** The price asked, or the refusal told, of the chosen item's next level. */
		void AskPrice(FScreenFrame& Frame);
		/** The pace eased toward double while any of the menu's buttons is held. */
		void EaseSpeed(const FScreenFrame& Frame);
		/** The learning's and raising's wait on the chosen item and its links, at a level: true once it is over. */
		bool LinksLit(uint32 Level);
		void SetItemsStep(uint16 Step);
		/** A message at a level's entry, naming a skill and lowered as asked: true once it has gone. */
		bool Told(FScreenFrame& Frame, uint32 Level, int32 Message, float Down, int32 Name);

		void Browse(FScreenFrame& Frame, bool bBegun);
		void Lesson(FScreenFrame& Frame);
		void Learn(FScreenFrame& Frame);
		void Raise(FScreenFrame& Frame);

		void StepCursor(FScreenFrame& Frame);
		void Hand(FScreenFrame& Frame);
		void StepBackground();
		void StepCamera(const FScreenFrame& Frame);
		/** The views as the camera stands: the tree's scale and offset, and what of it they show. */
		void PlaceViews();
		void StepPage(const FScreenFrame& Frame);
		void DrawItem(FSkillItem& Item);

		// The items' own steps (SkillScreenItems.cpp).
		void StepItem(FSkillItem& Item, FScreenFrame& Frame);
		void ItemAtRest(FSkillItem& Item) const;
		void ItemLearning(FSkillItem& Item) const;
		void ItemRaising(FSkillItem& Item) const;
		void ItemBeside(FSkillItem& Item) const;
		void ItemLinksLighting(FSkillItem& Item) const;
		void ItemLearned(FSkillItem& Item) const;
		void ItemFrame(FSkillItem& Item, FScreenFrame& Frame);
		void StepLink(FSkillLink& Link, const FSkillItem& Item, FScreenFrame& Frame) const;
		void LinkAtRest(FSkillLink& Link, const FSkillItem& Item) const;

		const FAbilityTree& Tree;
		FSkillScreenSheets Sheets;
		int32 Character = 0;
		bool bInPlay = true;
		std::vector<FSkillItem> Shown;
		FSkillItem* ChosenItem = nullptr;
		FCursor Cursor;
		FCamera Camera;
		FPage Page;
		FBackground Background;
		FViews Views;
		/** The background picture's place and scale. */
		float BackgroundY = 0.0f;
		std::array<float, 2> BackgroundScale{1.0f, 1.0f};
		std::array<float, 2> BackgroundRates{};
		int32 LightLineAlpha = 0;
		std::array<float, 4> Extent{}, CursorExtent{};
		int32 CurrentMode = SkillScreenMode::None, LastMode = SkillScreenMode::None;
		int32 ModeFrames = 0;
		bool bLesson = false, bLessonSix = false;
		int32 LessonStep = 0;
		bool bPageOpen = false, bFirstTime = true, bLevelsShown = true, bKeysShown = true, bHidden = true;
		float SpritePace = 1.0f;
		uint32 PageRefreshCount = 0;
		bool bAbilitiesOnTree = false;
	};
}
