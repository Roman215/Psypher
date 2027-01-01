#include "Presentation/SceneSpeech.h"

namespace Psypher::Presentation
{
	std::optional<FSceneVoiceCue> ScenePageVoice(int32 PageSound, uint32 Clock, std::optional<float> StageX)
	{
		if (PageSound < 0) { return std::nullopt; }
		const auto Start = Simulation::TruncateToInt32(static_cast<float>(Clock) * 16.68335f);
		return FSceneVoiceCue{PageSound == 451 ? 760 : PageSound, static_cast<uint32>(Start), StageX};
	}

	FRefinedSceneLine PrepareSceneLine(const FSceneKey& Key, const FSceneCommandContext& Context,
		bool HasSheetName, std::size_t MessageCount, bool RestartVoice, int32 PageSound, uint32 Clock, float VoiceX)
	{
		FRefinedSceneLine Line;
		const bool Unchecked = Key.Kind == ESceneKeyKind::UncheckedBalloon;
		if (!Unchecked && Key.Kind != ESceneKeyKind::Balloon) { return Line; }
		if (RestartVoice)
		{
			Line.Voice = ScenePageVoice(PageSound, Clock, Context.PlayerRelativeScene ? std::optional(VoiceX) : std::nullopt);
		}
		if (!HasSheetName || (!Unchecked && (Key.Message < 0 || static_cast<std::size_t>(Key.Message) >= MessageCount)))
		{
			return Line;
		}
		const int32 Style = Key.Integers[0] == -1 ? 0 : Key.Integers[0];
		if (Style == 4) { return Line; }
		const uint32 Flags = (Key.Flags & 0xfe7fu) | ((static_cast<uint32>(Style) & 15) << 8)
			| ((static_cast<uint32>(Key.Integers[1]) & 15) << 16);
		Line.Balloon = FSceneBalloonRequest{Key.Message, Key.Length, Flags, {Key.Values[2], Key.Values[3]},
			(Key.Flags & 1) != 0, !Unchecked && Context.SceneDirection() < 0, Style == 0};
		return Line;
	}

	std::array<float, 2> PlaceSceneLine(const FSceneBalloonRequest& Request, const FSceneBalloonMetrics& M,
		const FBalloonMessagePlacement* Layout, FBalloonStack& Stack, EBalloonOffsets Offsets,
		Simulation::EMultiplyAdd Arithmetic)
	{
		FBalloonPlacementFrame Frame;
		Frame.Anchor = M.AnchorInView;
		Frame.Speaker = M.BoundsInView;
		Frame.Scale = M.WidgetScale[0];
		Frame.LineHeight = M.WidgetScale[0] * 34.f;
		Frame.SimpleStyle = Request.SimpleStyle;
		Frame.Balloon.Left = M.ActorInView[0] + Request.Offset[0];
		Frame.Balloon.Top = M.ActorInView[1] + Request.Offset[1];
		Frame.Balloon.Right = Simulation::MultiplyAdd(M.WidgetSize[0], M.WidgetScale[0], Frame.Balloon.Left, Arithmetic);
		Frame.Balloon.Bottom = Simulation::MultiplyAdd(M.WidgetSize[1], M.WidgetScale[1], Frame.Balloon.Top, Arithmetic);
		const auto Placed = PlaceBalloon(Request.Offset, Layout, Frame, Stack, Offsets, Arithmetic);
		auto Position = Request.FollowActor ? M.ActorWorld : M.WidgetPosition;
		for (unsigned I = 0; I < 2; ++I) { Position[I] += Placed[I] - Request.Offset[I]; }
		if (Request.Mirror)
		{
			Position[0] = Simulation::MultiplyAdd(-M.WidgetSize[0], M.WidgetScale[0], -Position[0], Arithmetic);
		}
		return Position;
	}
}
