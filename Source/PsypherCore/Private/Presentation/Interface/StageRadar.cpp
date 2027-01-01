#include "Presentation/Interface/StageRadar.h"

#include "Presentation/Interface/MapWindow.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "../../Simulation/Objects/StagePlaces.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 RadarView = 48;
		/** The interface's texture that softens its edges. */
		constexpr int32 Edge = 3;
		/** Its layers: the stage, the ways out and most bodies; her own; items, and the camera's frame. */
		constexpr int32 StageLayer = 0, HerLayer = 1, TopLayer = 2, Layers = 3;
		/** The camera's frame, and how much of the stage it is drawn about. */
		constexpr int32 FramePicture = 225;
		constexpr float FrameWidth = 140.0f;
		/** The words for a radar that is jammed. */
		constexpr int32 JamPicture = 322;
		/** A way to another stage, one that leads elsewhere, and a key's door still locked. */
		constexpr int32 ExitPicture = 595, WayOutPicture = 596, LockedPicture = 597;
		/** How fast the signs give way to the jam and come back. */
		constexpr int32 ShareStep = 6, WholeShare = 0xFF;
		/** The views a stage's bodies are drawn in. */
		constexpr uint32 FirstLane = 1, LastLane = 36;

		namespace Parameter { constexpr std::size_t Background = 5685, Width = 6054, Height = 6055, Scale = 6056; }
	}

	FStageRadar::FStageRadar(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Seen(InArtwork, FramePicture), Jam(InArtwork, JamPicture)
	{
		Sign.Flags |= Simulation::SpriteFlags::Playing;
		Seen.View = Jam.View = RadarView;
		Seen.Layer = TopLayer;
	}

	void FStageRadar::Enter(const FRadarStage& Stage)
	{
		Shown = Stage;
		Share = WholeShare;
		Exits.clear();
		Bodies.clear();
	}

	void FStageRadar::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		const bool bShown = ShownByPlay(Frame) && !Objects.Settings.Options.bNoRadar;
		FTimedWidget::Follow(bShown);
		const FRefinedParameters& Parameters = Objects.Parameters();
		Size = {Parameters.Float(Parameter::Width), Parameters.Float(Parameter::Height)};
		Magnified = Parameters.Float(Parameter::Scale);
		Background = Parameters.Float(Parameter::Background);
		const FStageCameraTask& Sees = Objects.Camera();
		Camera = {Sees.Pose().X, Sees.Pose().Y};
		SeenAcross = Sees.Right() - Sees.Left();
		Lap = Objects.Stage().Loop ? Objects.Stage().StageWidth : 0.0f;
		bHeld = Objects.Lessons.HidesRadar();
		FollowExits(Frame);
		FollowBodies(Frame);

		if (!Shown.bJammed)
		{
			Share = std::min(Share + ShareStep, WholeShare);
		}
		else if (Share == WholeShare)
		{
			Jam.Restart(JamPicture);
			Share = 0;
		}
	}

	void FStageRadar::FollowExits(const FCockpitFrame& Frame)
	{
		const FStageExits* Ways = Frame.Objects.Exits;
		const FStageEncounter* Encounter = Frame.Objects.Encounter;
		if (Ways == nullptr)
		{
			Exits.clear();
			return;
		}
		if (Exits.size() != Ways->All().size())
		{
			Exits.clear();
			for (std::size_t Each = 0; Each < Ways->All().size(); ++Each)
			{
				FSpriteWidget& Made = *Exits.emplace_back(std::make_unique<FSpriteWidget>(Artwork, ExitPicture));
				Made.View = RadarView;
			}
		}
		const bool bFights = Encounter != nullptr && Encounter->State().HoldsDoors();
		for (std::size_t Each = 0; Each < Exits.size(); ++Each)
		{
			FSpriteWidget& Mark = *Exits[Each];
			const FStageExit& Exit = Ways->All()[Each];
			const FMapPortalFields* Door = Ways->Door(Exit);
			const int32 Kind = Exit.Portal->PortalType;
			const bool bKeys = Door != nullptr && !Door->KeyLabel.empty();
			Mark.bHidden = bFights || Door == nullptr || Kind == PortalKind::Pit || Kind == PortalKind::Point
				|| !(bKeys || Ways->Open(Exit)) || !Ways->Told(Exit);
			if (Mark.bHidden)
			{
				continue;
			}
			Mark.Change(Door->PortalDst != PortalLeads::Stage ? WayOutPicture : Ways->Locked(Exit) ? LockedPicture : ExitPicture);
			Mark.Position = {StagePlaces::NearerX(&Frame.Objects.Stage(), Camera[0], Exit.Portal->CheckPos[0]),
				Exit.Portal->CheckPos[1]};
		}
	}

	void FStageRadar::FollowBodies(const FCockpitFrame& Frame)
	{
		Bodies.clear();
		for (const FRefinedObject* Body : Frame.Objects.Objects())
		{
			const uint32 Lane = Body->SceneView.value_or(FirstLane);
			const auto Sheets = Signs.find(Body->Sprite().Set);
			if (Sheets == Signs.end() || Lane < FirstLane || LastLane < Lane || !Body->OnRadar())
			{
				continue;
			}
			const auto Sheet = Sheets->second.find(Body->RadarSign());
			if (Sheet == Sheets->second.end())
			{
				continue;
			}
			const std::array<float, 2>& Place = Body->Body.Motion.Position;
			FSign& Made = Bodies.emplace_back();
			Made.Sheet = &Sheet->second;
			Made.Animation = Body->Sprite().Animation;
			Made.Time = Body->Sprite().Time;
			Made.Place = {StagePlaces::NearerX(&Frame.Objects.Stage(), Camera[0], Place[0]), Place[1]};
			Made.Scale = Body->BodyScale();
			Made.Turn = Body->DrawnTurn();
			Made.bMirrored = Body->Facing() < 0.0f;
			Made.Opacity = Body->RadarOpacity();
			Made.Layer = Body == &Frame.Player ? HerLayer : Body->IsWorldItem() ? TopLayer : StageLayer;
		}
	}

	void FStageRadar::DrawStage(FDisplayList& List, const FScreenMask& Mask, uint8 Opacity) const
	{
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Flags = ShapeDrawFlags::Bilinear;
		Item.Texture = FTextureReference{*Shown.Picture, 0};
		Item.Mask = Mask;
		const std::array<uint8, 4> Tint{0xFF, 0xFF, 0xFF, static_cast<uint8>(std::clamp(Background * static_cast<float>(Opacity),
			0.0f, 255.0f))};
		const FStageTreeFields& Cut = Shown.Cut;
		const float Top = Shown.Least[1] + Cut.RadarBounds[1], Bottom = Shown.Most[1] + Cut.RadarBounds[3];
		const auto Place = [&](float Left, float Right)
		{
			// The picture is as wide as the graphics of its day could hold: a wider stage goes on in a row of its own below.
			for (uint32 Piece = 0; Piece < Cut.RadarPictures; ++Piece)
			{
				const bool bLast = Piece + 1 == Cut.RadarPictures;
				const float From = Left + static_cast<float>(Piece) * Cut.RadarWorldWidth;
				const float To = bLast ? Right : From + Cut.RadarWorldWidth;
				const uint32 Texels = Cut.RadarPictures == 1 ? Cut.RadarStageWidth
					: bLast ? Cut.RadarStageWidth % Cut.RadarWidth : Cut.RadarWidth;
				const float Row = static_cast<float>(Piece * Cut.RadarHeight);
				const std::array<FShapeVertex, 2> Corners{{{{From, Top, 0.0f}, Tint, {1.0f, Row}},
					{{To, Bottom, 0.0f}, Tint, {static_cast<float>(Texels) - 1.0f, Row + static_cast<float>(Cut.RadarStageHeight)}}}};
				Item.Vertices = Corners;
				List.Queue(RadarView, StageLayer, 0, Item);
			}
		};
		if (Lap <= 0.0f)
		{
			Place(Shown.Least[0] + Cut.RadarBounds[0], Shown.Most[0] + Cut.RadarBounds[2]);
			return;
		}
		const float Half = Size[0] * 0.5f / Magnified;
		float From = Shown.Least[0];
		while (Camera[0] - Half < From)
		{
			From -= Lap;
		}
		do
		{
			Place(From + Cut.RadarBounds[0], From + Lap + Cut.RadarBounds[2]);
			From += Lap;
		}
		while (From + Cut.RadarBounds[0] < Camera[0] + Half);
	}

	void FStageRadar::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		if (!Shown.Picture || bHeld)
		{
			return;
		}
		FViewSettings& Settings = List.Settings[RadarView];
		SetView(Settings, FMapWindow::Looks(Camera, Position, Magnified));
		const FMapWindow Window{Position, Size, Edge};
		const FScreenMask Mask = Window.Mask(Artwork, List.Screen);
		const auto [Left, Top, Width, Height] = Settings.Rectangle;
		const FScissorItem Cut{static_cast<uint32>(EScissorKind::Pixels), (Mask.X + 1.0f) * 0.5f * Width + Left,
			(1.0f - Mask.Y) * 0.5f * Height + Top, Mask.Width * 0.5f * Width, -Mask.Height * 0.5f * Height};
		for (int32 Each = 0; Each < Layers; ++Each)
		{
			List.Queue(RadarView, Each, 0, Cut);
		}

		const uint8 Opacity = static_cast<uint8>(At.Colour[3] * Share / WholeShare);
		// What keeps its size on the picture, however small the stage is on it.
		const float Whole = 1.0f / Magnified;
		if (Opacity != 0)
		{
			DrawStage(List, Mask, Opacity);
		}
		for (const std::unique_ptr<FSpriteWidget>& Exit : Exits)
		{
			Exit->SetScale(Whole);
			Exit->SetMask(Mask);
			Exit->Colour.FadeAlphaTo(Opacity, 0);
			Exit->Draw(List);
		}
		FSpriteLook Look;
		Look.Mask = Mask;
		Sign.DisplayList = RadarView;
		for (const FSign& Body : Bodies)
		{
			Sign.Set = Body.Sheet->Sprites;
			if (Opacity == 0 || !Sign.SetAnimation(Body.Animation, Body.Time, nullptr))
			{
				continue;
			}
			Sign.Flags = Body.bMirrored ? Sign.Flags | Simulation::SpriteFlags::MirrorX
				: Sign.Flags & ~Simulation::SpriteFlags::MirrorX;
			FRefinedSpritePlacement Placement;
			Placement.Position = Body.Place;
			Placement.Scale = Body.Scale;
			Placement.Rotation[2] = Body.Turn;
			Sign.Matrix = RefinedSpriteMatrix(Placement, Sign.Flags);
			Sign.Colours[0].A = Opacity;
			Sign.Colours[1].A = Body.Opacity;
			Sign.Priority = Body.Layer;
			Sign.Pose();
			QueueSpriteDraws(List, Sign, Look, Body.Sheet->Picture);
		}
		Seen.Position = Jam.Position = Camera;
		Seen.SetScale(SeenAcross / FrameWidth);
		Seen.Colour.FadeAlphaTo(Opacity, 0);
		Jam.SetScale(Whole);
		Jam.Colour.FadeAlphaTo(static_cast<uint8>(At.Colour[3] - Opacity), 0);
		for (FSpriteWidget* Part : {&Seen, &Jam})
		{
			Part->SetMask(Mask);
			Part->Draw(List);
		}
		for (int32 Each = 0; Each < Layers; ++Each)
		{
			List.Queue(RadarView, Each, 0, FScissorItem{});
		}
	}

	void FStageRadar::StepOwn()
	{
		FTimedWidget::StepOwn();
		for (const std::unique_ptr<FSpriteWidget>& Exit : Exits)
		{
			Exit->Step();
		}
		Seen.Step();
		Jam.Step();
	}
}
