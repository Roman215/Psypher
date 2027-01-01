#include "Simulation/StageCameraSequence.h"

#include "Formats/RefinedParameters.h"

namespace Psypher
{
	namespace
	{
		FStageCameraFocus PlayerFrame(uint32 Player, std::array<float, 2> Offset, float Zoom, int32 In, int32 Out)
		{
			FStageCameraFocus Focus;
			Focus.Subject = Player;
			Focus.Position = Offset;
			Focus.Zoom = Zoom;
			Focus.ScaleOffsetByInverseZoom = Focus.SymmetricZoomIn = true;
			Focus.PositionIn = Focus.ZoomIn = {0, In};
			Focus.PositionOut = Focus.ZoomOut = {0, Out};
			return Focus;
		}
	}

	void FStageCameraSequence::FrameStageClear(uint32 Player)
	{
		EndFocusTask(TaskSerial);
		const bool Scrolling = Mode() == EStageCameraMode::Scroll;
		auto Request = PlayerFrame(Player, {200, -100}, 1, 25, 80);
		Request.PositionIn.Delay = 5;
		Request.ZoomIn = Scrolling ? FCameraBlendTime{60, 240} : FCameraBlendTime{340, 600};
		BeginFocus(Request);
		if (Scrolling) { ReturnMode = EStageCameraMode::Follow; }
	}

	void FStageCameraSequence::FrameCounter(ECounterView View, uint32 Player, float FacingX, const FRefinedParameters& P)
	{
		struct FFraming
		{
			float X, Zoom;
			std::size_t LeftAdjustment;
			int32 In, Out;
		};
		constexpr std::array<FFraming, 5> Views{{
			{255, 1, 1582, 90, 50}, {190, 0.95f, 1584, 90, 50}, {90, 0.95f, 1583, 50, 80},
			{255, 0.95f, 1582, 90, 50}, {130, 1, 1583, 60, 60}
		}};
		const auto& Frame = Views[static_cast<std::size_t>(View)];
		const float X = FacingX <= 0 ? Frame.X + P.Float(Frame.LeftAdjustment) : Frame.X;
		BeginFocus(PlayerFrame(Player, {X, -130}, Frame.Zoom, Frame.In, Frame.Out));
	}

	void FStageCameraSequence::FramePlayerOffset(uint32 Player, std::array<float, 2> Offset)
	{
		BeginFocus(PlayerFrame(Player, Offset, Pose.Zoom, 90, 50));
	}

	void FStageCameraSequence::FrameScenePoint(uint32 Player, std::array<float, 2> PlayerPosition,
		std::array<float, 2> Point)
	{
		const float Inverse = 1.f / Pose.Zoom;
		const float X = (Point[0] - PlayerPosition[0]) * 0.5f * Inverse;
		const float Y = (Point[1] - PlayerPosition[1]) * 0.5f * Inverse - 150.f;
		BeginFocus(PlayerFrame(Player, {X, Y}, 1, 30, 25));
	}
}
