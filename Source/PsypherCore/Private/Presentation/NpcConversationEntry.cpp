#include "Presentation/NpcConversationEntry.h"

#include "Simulation/NpcTalk.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 Idle = 192, Turn = 196;
	}

	FNpcConversationEntry::FNpcConversationEntry(const FScenePage& Page, std::string_view Speaker)
		: RequestedSlot(SceneTalkTrackSlot(Page, Speaker)), PlayerSlot(SceneTalkTrackSlot(Page, "player"))
	{}

	void FNpcConversationEntry::Step(FTaskSequence& Sequence, FSceneDialogueActor& Npc, const FNpcSpeechAnimations& Poses,
		FNpcConversationInput Input, INpcConversationEntryStage& Stage)
	{
		using Simulation::SpriteFlags::MirrorX;
		auto* Body = Npc.PrimarySprite();
		if (Started || Npc.CurrentAction != 91 || !Body) { return; }
		const auto Mapped = [&](int32 Request) { return Poses.Resolve(Request, Npc.Facing); };
		const auto Playing = [&](int32 Request) { return Body->Animation == Mapped(Request); };
		const auto Change = [&](int32 Request) { Npc.PlayAnimation(Request, 0, ESceneAnimationMethod::ChangeIfDifferent); };
		const auto SlotPose = [&](int32 First) {
			if (ActiveSlot >= 0 && ActiveSlot <= 4) { Change(ActiveSlot ? First + ActiveSlot - 1 : Idle); }
		};
		const auto Marked = [&] { return (Body->Flags & Simulation::SpriteFlags::Marked) != 0; };
		const auto Phase = Sequence.Steps()[1];
		if (Phase <= 1)
		{
			auto& X = Npc.Motion.Velocity[0];
			X = (X < 0 || X > 0) ? X * Input.BrakingFactor : 0.0f;
		}
		switch (Phase)
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				Stage.BindPlayer(PlayerSlot);
				if (Playing(194) || Playing(193)) { Change(195); }
				Stage.FrameSpeaker();
			}
			if (Playing(195))
			{
				if (!Marked() && !Body->MainTrackTurnedBack() && !Playing(194)) { break; }
				ActiveSlot = 0;
				Change(Idle);
			}
			Sequence.SetStep(1, 1);
			break;
		case 1:
			Sequence.OnEntry(1, true);
			if (Mapped(Turn) != Mapped(Idle))
			{
				const float Target = -Input.PlayerFacing;
				if (Target != 0 && Target != Npc.Facing)
				{
					Npc.Turn(Target);
					if (Target < 0) { Body->Flags |= MirrorX; }
					else { Body->Flags &= ~MirrorX; }
					Npc.PlayAnimation(Turn, 0, ESceneAnimationMethod::Set);
					TurnPending = true;
					break;
				}
				if (Playing(Turn) && !Marked() && !Body->MainTrackTurnedBack()) { break; }
			}
			Sequence.SetStep(1, 2);
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				Change(Idle);
				if (TurnPending && (Input.NpcType == 21 || Input.NpcType == 30))
				{
					for (auto& Track : Body->Tracks) { Track.Flags |= Simulation::SpriteTrackFlags::Paused; }
					TurnPending = false;
				}
				ActiveSlot = 0;
				Npc.Motion.Velocity = {};
			}
			if (Input.PlayerAction == 90)
			{
				Direction = Npc.Facing;
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true) && ActiveSlot == RequestedSlot)
			{
				SlotPose(197);
				Sequence.SetStep(1, 7);
			}
			else if (ActiveSlot == 0 || Playing(Idle) || Marked())
			{
				ActiveSlot = 0;
				Change(Idle);
				Sequence.SetStep(1, 6);
			}
			else { Sequence.SetStep(1, 5); }
			break;
		case 5:
			if (Sequence.OnEntry(1, true))
			{
				SlotPose(205);
				ActiveSlot = 0;
			}
			if (Marked() || Playing(Idle)) { Sequence.SetStep(1, 6); }
			break;
		case 6:
			if (Sequence.OnEntry(1, true))
			{
				if (RequestedSlot != -1) { ActiveSlot = RequestedSlot; }
				SlotPose(201);
			}
			if (Marked() || Body->MainTrackTurnedBack() || Playing(Idle))
			{
				SlotPose(197);
				Sequence.SetStep(1, 7);
			}
			break;
		case 7:
			if (Input.CameraHolding)
			{
				Started = true;
				Stage.StartPage(Direction);
				Npc.RequestAction(90);
			}
			break;
		}
	}
}
