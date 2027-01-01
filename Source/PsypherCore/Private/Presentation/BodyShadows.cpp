#include "Presentation/BodyShadows.h"

#include "Presentation/DisplayList.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"
#include "Presentation/StageCameraViews.h"
#include "Presentation/StageShadow.h"
#include "Simulation/Objects/CastShadow.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageFloors.h"

#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		namespace Parameter
		{
			/** The most a figure rises over the floor with its body, and the height that takes. */
			constexpr std::size_t FigureRise = 0xB4, FigureRiseOver = 0xB5;
			/** A round shadow's least size, the height that takes, and the height it is gone at. */
			constexpr std::size_t RoundLeast = 0xB6, RoundLeastOver = 0xB7, RoundGoneAt = 0xB8;
			/** A floor leaning over: its shadows' place, its wall's height and its depth. */
			constexpr std::size_t LeaningPlace = 0xBA, LeaningWall = 0xBD, LeaningDepth = 0xBE;
			constexpr std::size_t EdgeLength = 0xBB, EdgeRate = 0xBF;
			/** The picture's size to the stage's. */
			constexpr std::size_t PictureScale = 0xC0;
			/** A round shadow to the box its body is struck by: times, and added. */
			constexpr std::size_t StruckTimes = 0xC2, StruckAdded = 0xC3;
			constexpr std::size_t BandPlace = 0xC5, FloorHeight = 0xC6, LeaningHeight = 0xC7;
		}

		constexpr uint8 RoundFloor = 1, MeasuredFloor = 0;
		constexpr int16 ShadowView = 0, ShadowLayer = 3;
	}

	void FBodyShadows::DrawFigure(FDisplayList& List, const Simulation::FMatrix44& StageView,
		const FRefinedObjects& Objects, const FCastShadow& Shadow, uint32 Picture) const
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		Simulation::FSprite& Figure = *Shadow.Figure;
		FRefinedSpritePlacement Placement;
		Placement.Position = {Objects.NearerTheView(Shadow.Place[0]), Shadow.Place[1]};
		Placement.Rotation[2] = Shadow.Turn;
		Placement.Scale = Shadow.Scale;
		std::optional<FShadowHeightLimit> Limit;
		if (Shadow.Floor->ShadowType == MeasuredFloor)
		{
			Limit = {Shadow.Floor->Position[1], Parameters.Float(Parameter::FigureRise),
				Parameters.Float(Parameter::FigureRiseOver)};
		}
		Figure.Matrix = RefinedSpriteShadowMatrix(Placement, Figure.Flags, StageView,
			Parameters.Float(Parameter::PictureScale), Limit);
		Figure.DisplayList = ShadowView;
		Figure.Priority = ShadowLayer;
		Figure.Colours[0] = Figure.ColourTargets[0] = {255, 255, 255, Shadow.Alpha};
		Figure.Pose();
		// Its outline alone, whatever its picture's colours.
		FSpriteLook Look;
		Look.FogSwitch = 1;
		Look.FogBlend = 255;
		Look.FogColours[1] = {255, 255, 255, 255};
		Look.Grey = 255;
		QueueSpriteDraws(List, Figure, Look, Picture);
	}

	void FBodyShadows::Draw(FDisplayList& List, uint32 View, FRefinedObjects& Objects, const FPictures& Pictures)
	{
		const FStageCameraLayout& Stage = Objects.Stage();
		if (!Stage.Floors)
		{
			return;
		}
		const FRefinedParameters& Parameters = Objects.Parameters();
		const auto Read = [&Parameters](std::size_t Index) { return Parameters.Float(Index); };
		const FViewSettings& Settings = List.Settings[View];
		const Simulation::FMatrix44 StageView = Settings.View;
		const FStageCameraPose& Pose = Objects.Camera().Views().Pose;
		const FStageCameraBounds Lane = StageLaneBounds(Simulation::Invert(Settings.Pixels), List.Screen.Width, RefinedScreenHeight);
		const std::vector<FStageShadowFloor> Floors = StageShadowFloorsOf(Stage.Floors->LinkedFloors(), Stage.Bounds.Left,
			Stage.Bounds.Right, Stage.Loop);

		FCircularShadowView RoundView;
		RoundView.StageView = StageView;
		RoundView.Placement = {Pose.X, Stage.Loop, Stage.StageWidth, Stage.StageReach};
		RoundView.CameraZoom = Pose.Zoom;
		if (List.Screen.IsWide())
		{
			RoundView.Edges = {Lane.Left, Lane.Right};
		}
		RoundView.Picture = Round ? Round->Picture : 0;
		RoundView.TextureSize = Round ? Round->Size : FTextureSize{};
		const FCircularShadowStyle RoundStyle{Read(Parameter::RoundLeast), Read(Parameter::RoundLeastOver),
			Read(Parameter::RoundGoneAt), Read(Parameter::FloorHeight), Read(Parameter::LeaningHeight),
			Read(Parameter::PictureScale)};

		BeginStageShadowTarget(List);
		for (FRefinedObject* Object : Objects.Objects())
		{
			const std::optional<FCastShadow> Cast = Object->CastShadow();
			if (!Cast)
			{
				continue;
			}
			if (Cast->Floor->ShadowType != RoundFloor)
			{
				if (const auto Found = Pictures.find(Cast->Figure->Set); Found != Pictures.end())
				{
					DrawFigure(List, StageView, Objects, *Cast, Found->second);
				}
				continue;
			}
			FWidth& Width = Widths[Object->Arrival];
			Width.bDrawn = true;
			std::optional<FShadowDamageBounds> Struck;
			if (Cast->Struck)
			{
				Struck = {(*Cast->Struck)[0], (*Cast->Struck)[1], Read(Parameter::StruckTimes), Read(Parameter::StruckAdded)};
			}
			FCircularShadow Shadow;
			Shadow.HorizontalBounds = Width.Bounds.Update(*Cast->Body, Cast->Facing, Cast->Radius[0], Struck);
			if (!Round || !Cast->Floor->LinkedFloor)
			{
				continue;
			}
			Shadow.StageX = Cast->Place[0];
			Shadow.SpriteY = Cast->Place[1];
			Shadow.GroundY = Cast->Floor->Position[1];
			Shadow.RadiusX = Cast->Radius[0];
			Shadow.RadiusY = Cast->Radius[1];
			Shadow.Alpha = Cast->Alpha;
			if (Stage.Loop && 0.0f < Stage.FloorPeriod && Stage.FloorPeriod <= Cast->Place[0])
			{
				Shadow.FloorOffsetX = Stage.FloorPeriod * static_cast<float>(static_cast<int32>(Cast->Place[0] / Stage.FloorPeriod));
			}
			QueueCircularStageShadow(List, Shadow, RoundStyle, RoundView, Floors, *Cast->Floor->LinkedFloor);
		}
		EndStageShadowTarget(List);
		for (auto Width = Widths.begin(); Width != Widths.end();)
		{
			const bool bGone = !Width->second.bDrawn;
			Width->second.bDrawn = false;
			Width = bGone ? Widths.erase(Width) : std::next(Width);
		}

		const FStageShadowMaterial Material{View, StagePicture, Read(Parameter::PictureScale), Read(Parameter::EdgeLength), 0.0f,
			Read(Parameter::BandPlace), std::nullopt};
		const FStageShadowProfileStyle Style{Read(Parameter::FloorHeight), Read(Parameter::LeaningHeight),
			Read(Parameter::LeaningWall), Read(Parameter::LeaningDepth), Read(Parameter::LeaningPlace), Read(Parameter::EdgeRate)};
		const FStageShadowView Seen = StageShadowViewOf(Stage, Lane);
		for (const FStageShadowFloor& Floor : VisibleStageShadowFloors(Floors, Seen))
		{
			QueueStageShadow(List, Floor, Material, Style);
		}
	}
}
