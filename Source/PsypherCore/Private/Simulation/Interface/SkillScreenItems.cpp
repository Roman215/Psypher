#include "Simulation/Interface/SkillScreen.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		/** A part's states by the item's standing (shut, learnable, raisable, highest): the frame at rest, beside a
		 * learning or raising, and as the links light. */
		constexpr int32 FrameAtRest[] = {0, 2, 4, 6}, FrameBeside[] = {0, 7, 9, 0xB}, FrameLighting[] = {0, 8, 10, 0xC};
		/** The common sheet's animations: the learning's flash, the raising's, the glow after (each character's
		 * following), the level's plate, and an ability's first mark. */
		constexpr int32 LearnFlash = 0x29, RaiseFlash = 0x83, GlowAnimation = 0x2A, PlateAnimation = 0xD;
		/** The learning's first wait; the frame's change; the longest a learning or raising waits on its marks. */
		constexpr uint32 LearnWait = 49, FrameChange = 32, LongestWait = 121;
		/** The colours a part fades to: dim through a learning's or raising's start, else white. */
		constexpr FSpriteColour Dim{0x35, 0x35, 0x35, 0xFF}, White{0xFF, 0xFF, 0xFF, 0xFF};
		constexpr int16 DimFrames = 30, WhiteFrames = 23, PointsWhiteFrames = 20;
		/** The sound of a link's points lighting. */
		constexpr int32 LinkLights = 100696;
		/** The level shown at a zoom this near is let go while the page is open or changing. */
		constexpr float LevelZoom = 1.2f;
		/** An ability icon's tracks: the frame's, the ability's own after it, and those of the lit and chosen states. */
		constexpr int32 IconFrameTrack = 0, IconLitTracks = 0x19, IconOwnLit = 0x1C, IconOwnLearning = 0x1B,
			IconLearningExtras = 0x33;
		/** The zoom's nearest, its default and its farthest. */
		constexpr std::size_t ZoomNearest = 1693, ZoomDefault = 1694, ZoomFarthest = 1695;

		int32 IconTrack(const FSkillItem& Item)
		{
			return Item.First != nullptr ? Item.First->IconTrack : 0;
		}

		/** The segment of a light line (from 1) its light reaches into at a distance along it; past its end, its
		 * vertices' count. */
		int32 ReachedSegment(const std::vector<FAbilityLineVertex>& Line, float Distance)
		{
			for (std::size_t Index = 1; Index < Line.size(); ++Index)
			{
				const float Across = Line[Index].X - Line[Index - 1].X, Down = Line[Index].Y - Line[Index - 1].Y;
				const float Length = std::sqrt(Across * Across + Down * Down);
				if (Distance < Length)
				{
					return static_cast<int32>(Index);
				}
				Distance -= Length;
			}
			return static_cast<int32>(Line.size());
		}

		int32 Standing(const FSkillItem& Item)
		{
			return static_cast<int32>(Item.Standing);
		}

		bool Learned(const FSkillItem& Item)
		{
			return Item.Standing == ESkillStanding::Raisable || Item.Standing == ESkillStanding::Highest;
		}

		/** The icon's state by the item's standing, as the others show beside a learning: lit when learned, else an
		 * ability's plain one, a skill's none. */
		void IconBeside(FSkillItem& Item)
		{
			FSkillSprite* Icon = Item.FirstFrom(3);
			if (Icon == nullptr)
			{
				return;
			}
			if (Learned(Item))
			{
				Icon->SetState(3);
				if (Item.IsAbility())
				{
					Icon->ShowTracks(3, IconTrack(Item));
				}
			}
			else if (Item.IsAbility())
			{
				Icon->SetState(0);
				Icon->ShowTracks(0, IconTrack(Item));
			}
			else
			{
				Icon->SetState(-1);
			}
		}

		/** The frame's state by a table of the item's standing. */
		void FrameBy(FSkillItem& Item, const int32 (&States)[4])
		{
			if (FSkillSprite* Frame = Item.FirstFrom(2))
			{
				Frame->SetState(States[Standing(Item)]);
			}
		}

		void HideMarks(FSkillItem& Item)
		{
			if (FSkillSprite* Mark = Item.FirstFrom(4))
			{
				Mark->SetState(-1);
			}
		}

		/** The mark whose end closes a learning or raising: the third part's, else the fourth's. */
		const FSkillSprite* EndingMark(FSkillItem& Item)
		{
			if (FSkillSprite* Mark = Item.OfRole(4))
			{
				return Mark;
			}
			return Item.OfRole(5);
		}
	}

	void FCharacterSprite::Change(int32 Animation)
	{
		if (Playing() != Animation)
		{
			Restart(Animation);
		}
	}

	void FCharacterSprite::Restart(int32 Animation, float Pace)
	{
		FScreenSprite::Restart(Animation, Pace);
		ShowCharacter();
	}

	void FCharacterSprite::ShowCharacter()
	{
		constexpr int32 CharacterTracks = 5;
		if (TrackCount() == CharacterTracks)
		{
			HideTracks();
			ShowTrack(Character);
		}
	}

	void FSkillSprite::SetState(int32 Number, bool bAgain, int32 Offset)
	{
		if (!bAgain && State == Number)
		{
			return;
		}
		State = Number;
		if (Number < 0 || Record == nullptr || Record->States.size() <= static_cast<std::size_t>(Number))
		{
			return;
		}
		const int32 Animation = Record->States[static_cast<std::size_t>(Number)] + Offset;
		if (bAgain)
		{
			Picture.Restart(Animation, 1.0f);
		}
		else
		{
			Picture.Change(Animation);
		}
	}

	void FSkillSprite::ShowTracks(int32 Number, int32 IconTrack)
	{
		if (Number == 2 || Number == 3)
		{
			Picture.HideTracks();
			for (const int32 Track : {IconFrameTrack, IconTrack + 1, IconLitTracks, IconLitTracks + 1, IconLitTracks + 2,
				IconTrack + IconOwnLit})
			{
				Picture.ShowTrack(Track);
			}
		}
		else if (Number == 1)
		{
			Picture.HideTracks();
			for (const int32 Track : {IconFrameTrack, IconTrack + 1, IconLitTracks, IconLitTracks + 1,
				IconTrack + IconOwnLearning})
			{
				Picture.ShowTrack(Track);
			}
			for (int32 Track = IconLearningExtras; Track < Picture.TrackCount(); ++Track)
			{
				Picture.ShowTrack(Track);
			}
		}
	}

	void FSkillSprite::Step(int32 Mode, int32 ModeAge, float Pace, const std::array<float, 4>& Seen)
	{
		if (State < 0)
		{
			return;
		}
		std::array<float, 4> Extent{};
		bCulled = Picture.Shown() && Picture.PlacedExtent(Extent) && OutOfSight(Extent, Seen);
		Picture.SetPace(Pace);
		Picture.Step();
		const bool bDimmed = !bLit && (Mode == SkillScreenMode::Learning || Mode == SkillScreenMode::Raising);
		if (ModeAge == 0)
		{
			Picture.FadeColour(bDimmed ? Dim : White, bDimmed ? DimFrames : WhiteFrames);
		}
		bLit = false;
	}

	void FSkillSprite::Draw(float Grow, const std::array<float, 2>& Place, int16 View)
	{
		if (State < 0 || bCulled || Record == nullptr)
		{
			return;
		}
		Simulation::FMatrix44 Matrix = Simulation::FMatrix44::Identity();
		Matrix.Rows[0][0] = Grow + Record->ScaleX;
		Matrix.Rows[1][1] = Grow + Record->ScaleY;
		Matrix.Rows[3] = {Record->X + Place[0], Record->Y + Place[1], 0.0f, 1.0f};
		Picture.Pose(Matrix, View, Order);
	}

	bool FSkillItem::IsAbility() const
	{
		return First != nullptr && First->Kind == 1;
	}

	FSkillSprite* FSkillItem::OfRole(int32 Role)
	{
		const std::size_t Place = static_cast<std::size_t>(Role - 2);
		return 2 <= Role && Place < Parts.size() && Parts[Place].Record->Role == Role ? &Parts[Place] : nullptr;
	}

	FSkillSprite* FSkillItem::FirstFrom(int32 Role)
	{
		for (int32 Each = Role; Each <= 5; ++Each)
		{
			if (FSkillSprite* Part = OfRole(Each))
			{
				return Part;
			}
		}
		return nullptr;
	}

	void FSkillScreen::StepBackground()
	{
		for (FSkillSprite& Part : Background.Parts)
		{
			if (Part.Record->Role == 0)
			{
				Part.SetState(0);
			}
			Part.Step(CurrentMode, ModeFrames, SpritePace, Views.Seen);
		}
		Background.Picture.SetPace(SpritePace);
		Background.Picture.Step();
		if (ModeFrames == 0)
		{
			const bool bDimmed = CurrentMode == SkillScreenMode::Learning || CurrentMode == SkillScreenMode::Raising;
			Background.Picture.FadeColour(bDimmed ? Dim : White, bDimmed ? DimFrames : WhiteFrames);
		}
	}

	void FSkillScreen::StepItem(FSkillItem& Item, FScreenFrame& Frame)
	{
		Item.Sequence.Update([&](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			Refresh(Item, Frame);
			Item.bChosen = ChosenItem == &Item;
			const bool bEntered = Item.Sequence.OnEntry(0, true);
			if (bEntered)
			{
				Item.bMasteredTold = Item.Standing == ESkillStanding::Highest;
				Item.LevelTold = Item.Level;
				Item.HighestTold = Item.First != nullptr ? Item.First->MaxLevel : 0;
			}
			switch (Item.Sequence.Steps()[0])
			{
			case FSkillItem::AtRest:
				ItemAtRest(Item);
				break;
			case FSkillItem::InLearning:
			case FSkillItem::InRaising:
				if (Item.bChosen)
				{
					Item.Sequence.Steps()[0] == FSkillItem::InLearning ? ItemLearning(Item) : ItemRaising(Item);
				}
				else
				{
					// The others stand dimmed beside it until it is through.
					ItemBeside(Item);
					if (ChosenItem == nullptr || ChosenItem->Sequence.Steps()[0] == FSkillItem::AtRest)
					{
						Item.Sequence.SetStep(0, FSkillItem::AtRest);
					}
				}
				break;
			case FSkillItem::LinksLighting:
				if (bEntered && !Item.bChosen)
				{
					ItemLinksLighting(Item);
				}
				break;
			case FSkillItem::AfterLearning:
				ItemLearned(Item);
				break;
			default:
				break;
			}
			ItemFrame(Item, Frame);
			return true;
		});
	}

	void FSkillScreen::ItemAtRest(FSkillItem& Item) const
	{
		FrameBy(Item, FrameAtRest);
		if (FSkillSprite* Icon = Item.FirstFrom(3))
		{
			if (Learned(Item))
			{
				if (!Item.bChosen)
				{
					Icon->SetState(3);
					if (Item.IsAbility())
					{
						Icon->ShowTracks(3, IconTrack(Item));
					}
				}
				else if (Icon->State != 1 && Icon->State != 4)
				{
					Icon->SetState(2);
					if (Item.IsAbility())
					{
						Icon->ShowTracks(2, IconTrack(Item));
					}
				}
			}
			else if (Item.IsAbility())
			{
				Icon->SetState(0);
				Icon->ShowTracks(0, IconTrack(Item));
			}
			else
			{
				Icon->SetState(-1);
			}
		}
		HideMarks(Item);
		if (FSkillSprite* Last = Item.OfRole(5))
		{
			if (Item.Standing == ESkillStanding::Shut)
			{
				Last->SetState(0);
			}
			else if (Item.bChosen)
			{
				Last->SetState(3);
			}
			else if (Last->State != 1)
			{
				Last->SetState(2);
			}
		}
	}

	void FSkillScreen::ItemLearning(FSkillItem& Item) const
	{
		for (FSkillSprite& Part : Item.Parts)
		{
			Part.bLit = true;
		}
		FTaskSequence& Steps = Item.Sequence;
		const uint32 Age = Steps.Ages()[1];
		switch (Steps.Steps()[1])
		{
		case 0:
			if (LearnWait <= Age)
			{
				Steps.NextStep(1);
			}
			return;
		case 1:
		{
			// A skill's icon comes in under a flash; an ability's goes on at once.
			if (Steps.OnEntry(1, true))
			{
				if (Item.IsAbility())
				{
					Steps.NextStep(1);
					return;
				}
				if (FSkillSprite* Frame = Item.FirstFrom(2))
				{
					Frame->SetState(2);
				}
				if (FSkillSprite* Icon = Item.FirstFrom(3))
				{
					Icon->SetState(0);
				}
				HideMarks(Item);
				if (FSkillSprite* Last = Item.OfRole(5))
				{
					Last->SetState(3);
				}
				Item.Flash.Restart(LearnFlash, 1.0f);
			}
			const FSkillSprite* Icon = Item.FirstFrom(3);
			if ((Icon != nullptr && Icon->Picture.Signalled()) || Item.Flash.Marked())
			{
				Steps.NextStep(1);
			}
			return;
		}
		case 2:
		{
			if (Steps.OnEntry(1, true))
			{
				if (FSkillSprite* Frame = Item.FirstFrom(2))
				{
					Frame->SetState(2);
				}
				if (FSkillSprite* Icon = Item.FirstFrom(3))
				{
					Icon->SetState(1);
					if (Item.IsAbility())
					{
						Icon->ShowTracks(1, IconTrack(Item));
					}
				}
				if (FSkillSprite* Mark = Item.FirstFrom(4))
				{
					Mark->SetState(0);
				}
				if (FSkillSprite* Last = Item.OfRole(5))
				{
					Last->SetState(3);
				}
				Item.Glow.Restart(GlowAnimation + Character, 1.0f);
			}
			FSkillSprite* Frame = Item.FirstFrom(2);
			if (Frame != nullptr && FrameChange < Age)
			{
				Frame->SetState(3);
			}
			const FSkillSprite* Ending = EndingMark(Item);
			if (Ending != nullptr && (Ending->Picture.Marked() || LongestWait <= Age))
			{
				Steps.NextStep(1);
			}
			return;
		}
		default:
			return;
		}
	}

	void FSkillScreen::ItemRaising(FSkillItem& Item) const
	{
		for (FSkillSprite& Part : Item.Parts)
		{
			Part.bLit = true;
		}
		FTaskSequence& Steps = Item.Sequence;
		switch (Steps.Steps()[1])
		{
		case 0:
			if (Steps.OnEntry(1, true))
			{
				Item.Flash.Restart(RaiseFlash, 1.0f);
			}
			if (Item.Flash.Signalled())
			{
				Steps.NextStep(1);
			}
			if (Item.Flash.Marked())
			{
				Steps.NextStep(1);
			}
			return;
		case 1:
		{
			if (Steps.OnEntry(1, true))
			{
				if (FSkillSprite* Icon = Item.FirstFrom(3))
				{
					Icon->SetState(4, true);
				}
				if (FSkillSprite* Mark = Item.FirstFrom(4))
				{
					Mark->SetState(0, true);
				}
				Item.Glow.Restart(GlowAnimation + Character, 1.0f);
			}
			FSkillSprite* Frame = Item.FirstFrom(2);
			const uint32 Age = Steps.Ages()[1];
			if (Frame != nullptr && Item.bNextHighest && FrameChange < Age)
			{
				Frame->SetState(5);
			}
			const FSkillSprite* Ending = EndingMark(Item);
			if (Ending != nullptr && (Ending->Picture.Marked() || LongestWait <= Age))
			{
				Steps.NextStep(1);
			}
			return;
		}
		default:
			return;
		}
	}

	void FSkillScreen::ItemBeside(FSkillItem& Item) const
	{
		if (Item.bChosen)
		{
			return;
		}
		FrameBy(Item, FrameBeside);
		IconBeside(Item);
		HideMarks(Item);
		if (FSkillSprite* Last = Item.OfRole(5))
		{
			Last->SetState(Item.Standing == ESkillStanding::Shut ? 0 : 4);
		}
	}

	void FSkillScreen::ItemLinksLighting(FSkillItem& Item) const
	{
		FrameBy(Item, FrameLighting);
		IconBeside(Item);
		HideMarks(Item);
		if (FSkillSprite* Last = Item.OfRole(5))
		{
			Last->SetState(Item.Standing == ESkillStanding::Shut ? 0 : 1);
		}
	}

	void FSkillScreen::ItemLearned(FSkillItem& Item) const
	{
		FTaskSequence& Steps = Item.Sequence;
		switch (Steps.Steps()[1])
		{
		case 0:
		{
			// An item the learned skill leads to opens, unless it showed open already.
			bool bLed = false;
			if (!Item.bChosen && ChosenItem != nullptr)
			{
				bLed = std::any_of(Item.LedFrom.begin(), Item.LedFrom.end(),
					[this](const FSkillItem* From) { return From->Skill == ChosenItem->Skill; });
			}
			const FSkillSprite* Frame = Item.FirstFrom(2);
			Steps.SetStep(1, bLed && (Frame == nullptr || Frame->State == 0) ? 1 : 2);
			return;
		}
		case 1:
		{
			const bool bEntered = Steps.OnEntry(1, true);
			for (FSkillSprite& Part : Item.Parts)
			{
				switch (Part.Record->Role)
				{
				case 2:
				case 5:
					Part.SetState(1);
					break;
				case 3:
					Part.SetState(Item.IsAbility() ? 0 : -1);
					break;
				case 4:
					Part.SetState(-1);
					break;
				default:
					break;
				}
				if (Part.Record->Role == 2 && !bEntered && Part.Picture.Marked())
				{
					Steps.NextStep(1);
				}
			}
			return;
		}
		case 2:
			Steps.SetStep(0, FSkillItem::AtRest);
			return;
		default:
			return;
		}
	}

	void FSkillScreen::ItemFrame(FSkillItem& Item, FScreenFrame& Frame)
	{
		for (FSkillSprite& Part : Item.Parts)
		{
			Part.Step(CurrentMode, ModeFrames, SpritePace, Views.Seen);
		}
		if (ModeFrames == 0)
		{
			const bool bDimmed = CurrentMode == SkillScreenMode::Learning || CurrentMode == SkillScreenMode::Raising;
			Item.ColourTarget = bDimmed ? Dim : White;
			Item.ColourFrames = bDimmed ? DimFrames : WhiteFrames;
		}
		for (FSkillLink& Link : Item.Links)
		{
			StepLink(Link, Item, Frame);
		}
		Item.Plate.Change(PlateAnimation);
		Item.Plate.Step();
		Item.Mark.Step();
		// The level is let go while it would crowd the view, or while something is learned.
		const uint16 ItemStep = Item.Sequence.Steps()[0];
		const bool bNear = LevelZoom <= Camera.Zoom;
		const bool bChanging = CurrentMode == SkillScreenMode::PageOpening || CurrentMode == SkillScreenMode::PageClosing;
		const bool bLetGo = !bLevelsShown || (Camera.Page == 1 && bNear) || ((bChanging || bPageOpen) && bNear) ||
			(FSkillItem::InLearning <= ItemStep && ItemStep <= FSkillItem::LinksLighting) || PendingSkill(Frame);
		Item.LevelAlpha = bLetGo ? std::max(Item.LevelAlpha - 32, 0) : std::min(Item.LevelAlpha + 10, 255);
		Item.Flash.SetPace(SpritePace);
		Item.Flash.Step();
		Item.Glow.SetPace(SpritePace);
		Item.Glow.Step();
		if (0 < Item.ColourFrames)
		{
			const int32 Frames = Item.ColourFrames;
			const auto Fade = [Frames](uint8 From, uint8 To) { return static_cast<uint8>(From + (To - From) / Frames); };
			const FSpriteColour& To = Item.ColourTarget;
			Item.Colour = {Fade(Item.Colour.R, To.R), Fade(Item.Colour.G, To.G), Fade(Item.Colour.B, To.B),
				Fade(Item.Colour.A, To.A)};
			--Item.ColourFrames;
		}
	}

	void FSkillScreen::StepLink(FSkillLink& Link, const FSkillItem& Item, FScreenFrame& Frame) const
	{
		for (FSkillPoint& Point : Link.Points)
		{
			std::array<float, 4> Box{};
			Point.bCulled = Point.Picture.Shown() && Point.Picture.PlacedExtent(Box) && OutOfSight(Box, Views.Seen);
		}
		const std::array<int32, 5>& Plays = Link.Record->Animations;
		// Its animations: dark, lighting, lit, dimmed, and kept lit while learned.
		const int32 Dark = Plays[0], Lighting = Plays[1], Lit = Plays[2], Dimmed = Plays[3], Kept = Plays[4];
		const bool bLearned = Learned(Item);
		const int32 Resting = bLearned ? Kept : Dark;
		float Light = 0.0f;
		if (CurrentMode == SkillScreenMode::Lighting)
		{
			if (ModeFrames == 0)
			{
				for (FSkillPoint& Point : Link.Points)
				{
					Point.Picture.FadeColour(White, PointsWhiteFrames);
				}
			}
			if (!Item.bChosen || bLearned)
			{
				Light = bLearned ? 1.0f : 0.0f;
				for (FSkillPoint& Point : Link.Points)
				{
					Point.Picture.Change(Resting);
					Point.Picture.SetPace(SpritePace);
				}
			}
			else
			{
				// The chosen being learned: its points in sight light one after another as their frames come.
				if (ModeFrames == 0)
				{
					Frame.PlaySound(LinkLights);
				}
				const std::vector<FAbilityLinkPoint>& Points = Link.Record->Points;
				for (std::size_t Index = 0; Index < Link.Points.size(); ++Index)
				{
					FSkillPoint& Point = Link.Points[Index];
					if (!Point.bCulled)
					{
						Point.Picture.Change(ModeFrames <= Points[Index].Frame ? Dark : Lighting);
						Point.Picture.SetPace(SpritePace);
					}
				}
				const int32 Apart = 1 < Points.size() ? Points[1].Frame - Points[0].Frame : 0;
				const int32 Whole = static_cast<int32>(Points.size() - 1) * Apart;
				Light = ModeFrames == 0 ? 0.0f
					: Whole != 0 ? static_cast<float>(ModeFrames) / static_cast<float>(Whole) : 1.0f;
			}
			Link.Alpha += 10;
		}
		else if (CurrentMode == SkillScreenMode::Learning || CurrentMode == SkillScreenMode::Raising)
		{
			for (FSkillPoint& Point : Link.Points)
			{
				const int32 Playing = Point.Picture.Playing();
				if (Playing == Lit || Playing == Lighting || Playing == Kept)
				{
					Point.Picture.Change(Dimmed);
				}
				if (ModeFrames == 0)
				{
					Point.Picture.FadeColour(Dim, DimFrames);
				}
				Point.Picture.SetPace(SpritePace);
			}
			Light = bLearned ? 1.0f : 0.0f;
			for (FSkillPoint& Point : Link.Points)
			{
				Point.Picture.Change(Resting);
				Point.Picture.SetPace(SpritePace);
			}
			Link.Alpha -= 32;
		}
		else
		{
			if (ModeFrames == 0)
			{
				for (FSkillPoint& Point : Link.Points)
				{
					Point.Picture.FadeColour(White, PointsWhiteFrames);
				}
			}
			LinkAtRest(Link, Item);
			Link.Alpha += 10;
		}

		// Lit once a point has played out its lighting with none since playing anything else; the last decides.
		if (Link.Points.empty())
		{
			if (Link.bLit)
			{
				Light = 1.0f;
			}
		}
		else
		{
			bool bLastLit = false;
			for (const FSkillPoint& Point : Link.Points)
			{
				const int32 Playing = Point.Picture.Playing();
				if (Playing == Lighting || Playing == Lit || Playing == Kept)
				{
					if (!Link.bLit && Point.Picture.Signalled())
					{
						Link.bLit = true;
					}
					bLastLit = Link.bLit;
				}
				else
				{
					Link.bLit = false;
					bLastLit = false;
				}
			}
			if (bLastLit)
			{
				Light = 1.0f;
			}
			// Those out of sight rest, unless their item is the chosen.
			for (FSkillPoint& Point : Link.Points)
			{
				if (!Point.bCulled || Item.bChosen)
				{
					Point.Picture.Step();
				}
			}
		}
		if (std::numeric_limits<float>::epsilon() <= std::fabs(Link.Light - Light))
		{
			Link.Light = Light;
			Link.Reach = ReachedSegment(Link.Record->Line, Light * Link.Length) * 4 - 2;
		}
		Link.Alpha = std::clamp(Link.Alpha, 0, 255);
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Nearest = Parameters.Float(ZoomNearest), Middle = Parameters.Float(ZoomDefault);
		const float Farthest = Parameters.Float(ZoomFarthest);
		Link.ZoomShare = Camera.Zoom <= Middle ? ((Camera.Zoom - Farthest) * 0.5f) / (Middle - Farthest)
			: (1.0f - (Nearest - Camera.Zoom) / (Nearest - Middle)) * 0.5f + 0.5f;
	}

	void FSkillScreen::LinkAtRest(FSkillLink& Link, const FSkillItem& Item) const
	{
		const std::array<int32, 5>& Plays = Link.Record->Animations;
		int32 Animation = Link.Points.empty() ? -1 : Link.Points.back().Picture.Playing();
		if (Learned(Item))
		{
			if (Animation != Plays[2] && Animation != Plays[4])
			{
				Animation = Plays[1];
			}
		}
		else
		{
			Animation = Plays[0];
		}
		for (FSkillPoint& Point : Link.Points)
		{
			Point.Picture.Change(Animation);
			Point.Picture.SetPace(SpritePace);
		}
	}
}
