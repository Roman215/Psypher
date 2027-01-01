#include "Presentation/Interface/RoundMapView.h"

#include "Presentation/Interface/TextPanels.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/RoundMapProjection.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/RoundMemory.h"

#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 50;
		constexpr int32 ArrowPicture = 0x256;
		constexpr float ArrowScale = 1.2f;
		/** The dark plate, of the map's own units, and its colour. */
		constexpr float PlateWidth = 1920.0f, PlateHeight = 1080.0f;
		constexpr std::array<uint8, 4> PlateColour{0, 0, 0, 0x7F};
		/** The line that names the buttons, at each kind of exit; over the stage, the way to the check points'. */
		constexpr std::array<int32, 3> ExitLines{722, 720, 721};
		constexpr int32 CheckPointsLine = 815;
		/** The check points' map: its scale, its plate's alpha, its buttons' line, the cursor's picture and the piece that
		 * marks her stage. */
		constexpr float CheckPointsScale = 0.8f;
		constexpr uint8 CheckPointsPlate = 200, DarkOnce = 200;
		constexpr int32 TravelLine = 816, CursorPicture = 599, HereIcon = 0x36;
		/** The view eases a part of the way to the cursor's check point each frame, no farther than so much, once it is
		 * farther than the least. */
		constexpr float EasePart = 0.8f, EaseMost = 50.0f, EaseLeast = 1.0f;
		constexpr auto Rule = Simulation::EMultiplyAdd::Rounded;

		namespace Parameter { constexpr std::size_t MapScale = 6349; }

		float Between(const std::array<float, 2>& From, const std::array<float, 2>& To)
		{
			const float X = From[0] - To[0], Y = From[1] - To[1];
			return std::sqrt(X * X + Y * Y);
		}

		void Ease(std::array<float, 2>& From, const std::array<float, 2>& To)
		{
			if (From == To)
			{
				return;
			}
			const float X = From[0] - To[0], Y = From[1] - To[1];
			const float Step = std::sqrt(X * X + Y * Y) * EasePart;
			if (std::fabs(Step) < std::numeric_limits<float>::epsilon())
			{
				From = To;
				return;
			}
			const float Scale = EaseMost < Step ? EaseMost / Step : 1.0f;
			From = {From[0] - X * EasePart * Scale, From[1] - Y * EasePart * Scale};
		}

		/** The map's opacity by how much of it shows, and its plate's, half as much. */
		uint8 OpacityOf(float Alpha)
		{
			const float Shown = Alpha * 255.0f;
			return Shown < 0.0f ? 0 : Shown <= 255.0f ? static_cast<uint8>(Shown) : 0xFF;
		}

		uint8 PlateOf(float Alpha)
		{
			const float Shown = Alpha * 255.0f;
			return Shown < 0.0f ? 0
				: Shown <= 255.0f ? static_cast<uint8>(static_cast<uint8>(static_cast<int32>(Shown)) >> 1) : PlateColour[3];
		}

		void QueuePlate(FDisplayList& List, const std::array<float, 2>& Middle, uint8 Alpha)
		{
			const std::array<uint8, 4> Colour{PlateColour[0], PlateColour[1], PlateColour[2], Alpha};
			const std::array<FShapeVertex, 2> Corners{{
				{{Middle[0] - PlateWidth * 0.5f, Middle[1] - PlateHeight * 0.5f, 0.0f}, Colour, {}},
				{{Middle[0] + PlateWidth * 0.5f, Middle[1] + PlateHeight * 0.5f, 0.0f}, Colour, {}}
			}};
			FShapeDrawItem Plate;
			Plate.Kind = static_cast<uint32>(EShapeKind::Rectangles);
			Plate.Vertices = Corners;
			List.Queue(View, 0, 0, Plate);
		}
	}

	FRoundMapView::FRoundMapView(const FInterfaceArtwork& Artwork, FRoundMapSource InSource)
		: Source(std::move(InSource)), Items(Artwork.Items), Connections(Source.Round, Rule), Stages(Source.Stages.size()),
		Rewards(Source.Stages.size()), Arrow(Artwork, ArrowPicture), Cursor(Artwork, CursorPicture)
	{
		for (Simulation::FSprite& Reward : Rewards)
		{
			Reward.Set = Items.Sprites;
			Reward.Flags |= Simulation::SpriteFlags::Playing;
		}
		Arrow.View = View;
		Arrow.SetScale(ArrowScale);
		Cursor.View = View;
	}

	void FRoundMapView::Enter(std::size_t Stage)
	{
		Here = Stage;
		bUp = false;
	}

	void FRoundMapView::Refresh(const FRefinedPlayer& Player)
	{
		const FRoundMemory& Memory = Source.Memory;
		const FRoundMapVisibility Known = Connections.Visibility(Memory.Progress, Memory.Grades, Source.Player, Source.Number,
			Player.Character, Player.Progress);
		const FRoundStageIconContext Context{Memory.Progress, Memory.Grades, Source.Player, Source.Number, Memory.WonBattles(),
			Memory.Shift, Rule};
		for (std::size_t Stage = 0; Stage < Stages.size(); ++Stage)
		{
			Stages[Stage].Refresh(Source.Stages[Stage], Context, Known.Stages[Stage], Stage == Here, &Rewards[Stage]);
		}
		Doors.clear();
		for (std::size_t Door = 0; Door < Connections.PortalCount(); ++Door)
		{
			Doors.push_back(Connections.Marker(Door, Known, Memory.Progress, Player.Inventory).value_or(FRoundPortalMarker{}));
		}
		Paths = Connections.BuildPaths(Known);
	}

	void FRoundMapView::Follow(const FInterfaceFrame& Frame, FKeyLine& ButtonLine)
	{
		const FRoundMapScreen& Screen = Frame.Screens.Map;
		const bool bWasUp = std::exchange(bUp, Screen.Use() != FRoundMapScreen::EUse::None);
		const bool bWasCheckPoints = std::exchange(bCheckPoints, Frame.Screens.CheckPoints.Up());
		bDarkOnce = bWasUp && !bUp && Screen.WentToCheckPoints();
		if (bCheckPoints)
		{
			FollowCheckPoints(Frame, ButtonLine, !bWasCheckPoints);
			PointArrow(Frame.Player);
			return;
		}
		if (!bUp)
		{
			if (bWasUp || bWasCheckPoints)
			{
				ButtonLine.Dismiss();
			}
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		if (!bWasUp)
		{
			Refresh(Frame.Player);
		}
		bHidden = (Frame.Objects.Exits != nullptr && Frame.Objects.Exits->MapStage().bJoinsHome)
			|| Frame.Objects.Lessons.OnOwnRound();
		Alpha = Screen.Opacity();
		Arrow.Colour.FadeAlphaTo(OpacityOf(Alpha), 0);
		if (Screen.Use() == FRoundMapScreen::EUse::Exit)
		{
			ButtonLine.Tell(ExitLines[static_cast<std::size_t>(Screen.ExitKind())], Parameters);
		}
		else if (Screen.OffersCheckPoints())
		{
			ButtonLine.Tell(CheckPointsLine, Parameters);
		}
		Middle = Screen.Middle();
		Scale = Parameters.Float(Parameter::MapScale);
		PointArrow(Frame.Player);
	}

	std::optional<std::array<float, 2>> FRoundMapView::CheckPointPlace(const FStageExits& Exits, std::size_t Stage) const
	{
		const std::optional<std::size_t> Door = Exits.CheckPointOn(Stage);
		if (!Door)
		{
			return std::nullopt;
		}
		return FRoundMapProjection(*Exits.Round.Stages()[Stage].Fields, Rule)
			.Project(Exits.Round.Doors()[*Door].Fields->WorldPos);
	}

	void FRoundMapView::FollowCheckPoints(const FInterfaceFrame& Frame, FKeyLine& ButtonLine, bool bBegins)
	{
		const FCheckPointScreen& Screen = Frame.Screens.CheckPoints;
		const FStageExits& Exits = *Frame.Objects.Exits;
		if (bBegins)
		{
			// From her own stage's check point, or from where she stands when it has none.
			Refresh(Frame.Player);
			ButtonLine.Dismiss();
			Cursor.Restart(CursorPicture);
			const auto& Place = Frame.Player.Body.Motion.Position;
			Start = CheckPointPlace(Exits, Screen.Here()).value_or(
				PlaceOf(Place));
			Camera = Target = Start;
			Pointed = Screen.Cursor();
		}
		else if (Pointed != Screen.Cursor())
		{
			Pointed = Screen.Cursor();
			Target = CheckPointPlace(Exits, Pointed).value_or(Target);
		}
		if (EaseLeast < Between(Camera, Target))
		{
			Ease(Camera, Target);
		}
		if (Screen.Offered())
		{
			ButtonLine.Tell(TravelLine, Frame.Objects.Parameters());
		}
		Middle = Camera;
		Scale = CheckPointsScale;
		Alpha = 1.0f;
		Arrow.Colour.FadeAlphaTo(OpacityOf(Alpha), 0);
		bHidden = false;
		Cursor.Position = Target;
	}

	std::array<float, 2> FRoundMapView::PlaceOf(const std::array<float, 2>& Place) const
	{
		return FRoundMapProjection(StageFields(), Rule).Project(Place);
	}

	float FRoundMapView::HeadingOf(const std::array<float, 2>& Place, float Facing) const
	{
		constexpr float Quarter = std::numbers::pi_v<float> * 0.5f;
		const FMapStageFields& Map = StageFields();
		const bool bRight = 0.0f < Facing;
		if (Map.LoopStage)
		{
			const float Round = (1.0f - Place[0] / (Map.StageBoxMax[0] - Map.StageBoxMin[0])) * 360.0f + 90.0f + Map.Rotate;
			return (bRight ? Round + 180.0f : Round) * -0.017453292f;
		}
		return bRight ? Quarter : -Quarter;
	}

	void FRoundMapView::PointArrow(const FRefinedPlayer& Player)
	{
		Arrow.Position = PlaceOf(Player.Body.Motion.Position);
		Arrow.Turn = HeadingOf(Player.Body.Motion.Position, Player.Facing());
	}

	void FRoundMapView::Queue(FDisplayList& List, FRoundMapDrawSettings How)
	{
		How.Frame = Frames;
		How.TextureSet = Source.Picture;
		How.ScreenSize = {List.Screen.Width, RefinedScreenHeight};
		How.InversePixels = Simulation::Invert(List.Settings[How.View].Pixels);
		std::vector<FRoundMapStageDraw> Marked;
		Marked.reserve(Stages.size());
		for (std::size_t Each = 0; Each < Stages.size(); ++Each)
		{
			Marked.push_back({Stages[Each], &Rewards[Each]});
		}
		QueueRoundMap(List, Source.Art, Marked, Doors, Paths, How, [this](FDisplayList& Into, Simulation::FSprite& Reward)
		{
			QueueSpriteDraws(Into, Reward, {}, Items.Picture);
		});
	}

	void FRoundMapView::Draw(FDisplayList& List)
	{
		const bool bDark = bDarkOnce && !bCheckPoints;
		if ((!bUp || bHidden) && !bCheckPoints && !bDark)
		{
			return;
		}
		FViewSettings& Settings = List.Settings[View];
		Simulation::FMatrix44 Looks = Simulation::FMatrix44::Identity();
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			Looks.Rows[Axis][Axis] = Scale;
		}
		Looks.Rows[3][0] = -Middle[0] * Scale;
		Looks.Rows[3][1] = -Middle[1] * Scale;
		SetView(Settings, Looks);
		if (bDark)
		{
			QueuePlate(List, Middle, DarkOnce);
			return;
		}
		QueuePlate(List, Middle, bCheckPoints ? CheckPointsPlate : PlateOf(Alpha));

		FRoundMapDrawSettings How;
		How.View = View;
		How.Opacity = OpacityOf(Alpha);
		Queue(List, How);
		Arrow.Draw(List);
		if (bCheckPoints)
		{
			Cursor.Draw(List);
			FRoundIconStyle Style;
			Style.View = View;
			Style.TextureSet = Source.Picture;
			Source.Art.Queue(List, {HereIcon, Start, 0.0f}, Style, Rule);
		}
	}

	void FRoundMapView::Step()
	{
		++Frames;
		for (Simulation::FSprite& Reward : Rewards)
		{
			Reward.Step(nullptr);
		}
		Arrow.Step();
		if (bCheckPoints)
		{
			Cursor.Step();
		}
	}
}
