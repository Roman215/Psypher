#include "Presentation/StageInteraction.h"

#include "Formats/ItemTree.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/LibrarySort.h"

#include <cmath>

namespace Psypher::Presentation
{
	std::optional<FInteractionNpc> FInteractionNpc::FromCharacter(uint32 Id, const FCharacterFields& Character,
		std::array<float,2> Position, float Direction, uint16 Action)
	{
		const auto* Definition = RefinedNpcInteraction(Character);
		if (!Definition) { return {}; }
		FInteractionNpc Npc;
		Npc.Actor = Id;
		Npc.Target = {Definition->Kind,Action,Position[0],static_cast<float>(Definition->Range)};
		Npc.Y = Position[1];
		Npc.Facing = Direction;
		Npc.NpcType = Character.ObjType;
		Npc.TalkDisabled = Character.NpcReact == 1;
		Npc.RequiresOppositeFacing = Character.Param0 > 0;
		return Npc;
	}
	namespace
	{
		bool InReach(const FInteractionNpc& Npc, const FPlayerInteractionInput& Player, FRefinedView View,
			float ExtraRange, float Height)
		{
			const auto [X,Y] = Player.Position;
			if ((X < Npc.Target.X && Player.Facing < 0) || (Npc.Target.X < X && Player.Facing > 0)) { return false; }
			View.X = Npc.Target.X;
			return std::abs(Npc.Target.X - View.NearerX(X)) < ExtraRange + Npc.Target.InteractionRange
				&& std::abs(Npc.Y - Y) < Height;
		}
	}

	bool FStageInteraction::Poll(const FPlayerInteractionInput& Player, std::span<const FInteractionNpc> Npcs,
		const FRefinedView& View, const FRefinedParameters& Parameters, FSceneInteraction& Shared,
		IStageInteractionHost& Host, Simulation::EMultiplyAdd Arithmetic)
	{
		if (!Player.CanInteract || Player.TutorialBlocksInteraction || !(Player.SceneFlags & 12)
			|| (Player.Character == EConversationPlayer::Oswald && Player.OswaldBlocked)
			|| (Player.Character == EConversationPlayer::Mercedes && Player.MercedesSelection < 0)) { return false; }

		for (auto& Group : Groups) { Group.clear(); }
		auto PlayerLap = View;
		PlayerLap.X = Player.Position[0];
		for (std::size_t I = 0; I < Npcs.size(); ++I)
		{
			const auto& Npc = Npcs[I];
			if (!Npc.Available) { continue; }
			EGroup Group;
			switch (Npc.Target.InteractionKind)
			{
			case 1:
				if (!Npc.Switch) { continue; }
				Group = Npc.Switch->HasPlayerTrack ? PlayerSwitches : AutomaticSwitches;
				break;
			case 2: Group = Speakers; break;
			case 3: Group = Vendors; break;
			case 4: Group = Cooks; break;
			default: continue;
			}
			const float X = Player.Position[0] - PlayerLap.NearerX(Npc.Target.X);
			const float Y = Player.Position[1] - Npc.Y;
			Groups[Group].push_back({I,std::sqrt(Simulation::MultiplyAdd(X,X,Y*Y,Arithmetic))});
		}
		// Cooks retain their object-manager order even when a later cook is closer.
		for (auto Index : {Vendors,Speakers,PlayerSwitches,AutomaticSwitches})
		{
			Simulation::SortAsLibrary(std::span(Groups[Index]), [](const FCandidate& A, const FCandidate& B) {
				return A.Distance < B.Distance ? -1 : (B.Distance < A.Distance ? 1 : 0);
			}, Simulation::ELibrarySort::Sequence);
		}

		const bool WasActive = Shared.InteractionActive;
		if (Player.Action == 7 || Player.Action == 8)
		{
			const float ExtraRange = Parameters.Float(6598);
			for (auto Group : {Vendors,Cooks,Speakers,PlayerSwitches})
			{
				for (const auto& Candidate : Groups[Group])
				{
					const auto& Npc = Npcs[Candidate.Index];
					if (!InReach(Npc, Player, View, ExtraRange, Group == PlayerSwitches ? 100100.f : 100.f)) { continue; }
					if (Group == Speakers && (Npc.TalkDisabled ||
						(Npc.RequiresOppositeFacing && Npc.Facing * Player.Facing == 1.f))) { continue; }
					if (Group == Cooks && Npc.Target.Action == 1) { continue; }
					if (Group == PlayerSwitches)
					{
						if (!Npc.Switch->Triggered || (Npc.Switch->Playing && Npc.Switch->InConversation)) { continue; }
						if (!Player.Pressed)
						{
							Host.HighlightSwitchCast(Npc.Actor);
							Shared.HasInteractionPrompt = true;
							Host.ShowHint(719,2);
							break;
						}
						Host.RequestNpcAction(Npc.Actor,136);
						Shared.InteractionActive = false;
						Host.BindSwitchPlayerSlot(Npc.Actor);
					}
					else
					{
						Shared.HasInteractionPrompt = true;
						Host.ShowHint(Group == Speakers && Npc.NpcType == 34 ? 752 : 719,2);
						if (!Player.Pressed)
						{
							Host.HighlightNpc(Npc.Actor);
							Shared.InteractionActive = true;
							return false;
						}
						if (Group == Vendors && Player.Character == EConversationPlayer::Cornelius) { Host.SetPlayerSkipOpening(); }
						Host.RequestNpcAction(Npc.Actor,Group == Vendors ? 96 : Group == Cooks ? 95 : 91);
						if (Group != Speakers) { Shared.InteractionActive = false; }
					}
					Host.EnterPlayerConversation();
					return true;
				}
			}
		}
		for (const auto& Candidate : Groups[AutomaticSwitches])
		{
			const auto& Npc = Npcs[Candidate.Index];
			if (!Npc.Switch->Triggered || (Npc.Switch->Playing && Npc.Switch->InConversation)) { continue; }
			if (WasActive)
			{
				Host.RequestSwitchPage(Npc.Actor);
				Shared.InteractionActive = false;
				Host.BindSwitchPlayerSlot(Npc.Actor);
			}
			break;
		}
		Shared.InteractionActive = true;
		return false;
	}
}
