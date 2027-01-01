#include "Presentation/PlayerConversationEntry.h"
#include "Formats/ItemTree.h"
#include "Presentation/PlayerConversationEffects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	float ConversationBackstepDistance(std::span<const FConversationTarget> Targets, float PlayerX, float Facing,
		const FRefinedParameters& Parameters, Simulation::EMultiplyAdd Arithmetic)
	{
		for (auto I = Targets.rbegin(); I != Targets.rend(); ++I)
		{
			const bool Ordinary = I->InteractionKind == 2 && I->Action == 91;
			const bool Vendor = I->InteractionKind == 3 && I->Action == 96;
			if (!Ordinary && !Vendor) { continue; }
			const float Range = Simulation::MultiplyAdd(I->InteractionRange, 0.8f, Parameters.Float(Vendor ? 6599 : 6598), Arithmetic);
			const float X = I->X + (Range * -0.9f) * Facing;
			const float Distance = std::abs(X - PlayerX);
			return Distance >= 30.f ? Distance : 0.f;
		}
		return 0;
	}

	FPlayerConversationPoses FPlayerConversationPoses::Standard(EConversationPlayer Character, bool SkipOpening)
	{
		switch (Character)
		{
		case EConversationPlayer::Gwendolyn: return {0,266,295,-1, {266,268,272,276,276}, {266,269,273,277,277}};
		case EConversationPlayer::Cornelius:
			if (SkipOpening) { return {1,237,236,234, {237,241,-1,-1,-1}, {237,242,-1,-1,-1}}; }
			return {1,254,253,234, {254,256,-1,-1,-1}, {254,257,-1,-1,-1}};
		case EConversationPlayer::Mercedes: return {3,232,231,-1, {232,238,242,232,232}, {232,239,243,232,232}};
		case EConversationPlayer::Oswald: return {0,440,474,-1, {440,442,446,450,450}, {440,443,447,451,451}};
		case EConversationPlayer::Velvet: return {3,371,370,-1, {371,375,379,371,371}, {371,373,377,371,371}};
		case EConversationPlayer::Alice: return {2,-1,-1,-1, {-1,-1,-1,-1,-1}, {-1,-1,-1,-1,-1}};
		}
		return {-1,-1,-1,-1, {-1,-1,-1,-1,-1}, {-1,-1,-1,-1,-1}};
	}

	std::optional<FConversationPlayerAppearance> FConversationPlayerAppearance::For(const FCharacterFields& Definition,
		bool SkipOpening)
	{
		if (Definition.Npc || Definition.ObjType != 2) { return {}; }
		return ForVariant(Definition.VariType, SkipOpening);
	}

	std::optional<FConversationPlayerAppearance> FConversationPlayerAppearance::ForVariant(int32 Variant, bool SkipOpening)
	{
		switch (Variant)
		{
		case 0: case 1: case 2: case 3: case 4: case 5:
		{
			const auto Character = static_cast<EConversationPlayer>(Variant);
			return FConversationPlayerAppearance{Character, FPlayerConversationPoses::Standard(Character, SkipOpening), Variant};
		}
		case 6: return FConversationPlayerAppearance{EConversationPlayer::Gwendolyn,
			{0,60,80,-1, {60,62,66,70,70}, {60,63,67,71,71}}, 6};
		case 7: return FConversationPlayerAppearance{EConversationPlayer::Cornelius,
			{1,-1,37,-1, {38,40,38,44,44}, {38,41,38,45,45}}, 7};
		case 8: return FConversationPlayerAppearance{EConversationPlayer::Velvet,
			FPlayerConversationPoses::Standard(EConversationPlayer::Velvet, SkipOpening), 8};
		default: return {};
		}
	}

	std::optional<int32> StagePlayerVariant(EConversationPlayer Character, uint16 PlayerVariType)
	{
		if (Character < EConversationPlayer::Gwendolyn || Character > EConversationPlayer::Alice) { return {}; }
		return PlayerCharacter::FormOf(static_cast<int32>(Character), PlayerVariType != 0);
	}

	std::optional<FConversationPlayerAppearance> FConversationPlayerAppearance::ForStage(EConversationPlayer Character,
		uint16 PlayerVariType, bool SkipOpening)
	{
		const auto Variant = StagePlayerVariant(Character,PlayerVariType);
		return Variant ? ForVariant(*Variant,SkipOpening) : std::nullopt;
	}

	void FPlayerConversationEntry::Step(FTaskSequence& Sequence, FPlayerConversationActor& Player,
		FPlayerConversationInput Input, const FPlayerConversationPoses& Poses, const FRefinedParameters& Parameters)
	{
		auto* Body = Player.PrimarySprite();
		if (Player.CurrentAction != 91 || !Body) { return; }
		auto& X = Player.Motion.Velocity[0];
		if (Sequence.OnEntry(0, true))
		{
			X = 0;
			if (Input.Effects) { Input.Effects->Prepare(Player, Input.Character); }
			else { Player.PrepareConversationEffects(); }
			Body = Player.PrimarySprite();
			if (!Body) { return; }
		}
		const auto Change = [&](int32 Number) { Player.PlayAnimation(Number, 0, ESceneAnimationMethod::ChangeIfDifferent); };
		const auto Marked = [&] { return (Body->Flags & Simulation::SpriteFlags::Marked) != 0; };
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (!Input.SkipOpening && Poses.Opening >= 0)
			{
				Change(Poses.Opening);
				if (!Marked()) { return; }
			}
			Sequence.SetStep(1,1);
			break;
		case 1:
			if (Sequence.OnEntry(1,true))
			{
				const float Distance = ConversationBackstepDistance(Input.Targets, Player.Motion.Position[0],
					Player.Facing, Parameters, Input.Arithmetic);
				if (Distance <= 0) { Sequence.SetStep(1,3); break; }
				Change(Poses.Backstep);
				SpeedLimit = Distance / static_cast<float>(std::max(1, Body->MainSequenceDuration()));
				X = Player.Facing * -0.3f;
				break;
			}
			{
				const float Speed = Simulation::MinimumOf(std::abs(X) + Parameters.Float(6600), SpeedLimit);
				X = X < 0 ? -Speed : Speed;
			}
			if (Marked() || (Input.Character == EConversationPlayer::Velvet && Sequence.Ages()[1] >= 37))
			{
				Sequence.SetStep(1,2);
			}
			break;
		case 2:
			{
				const float Speed = Simulation::MaximumOf(std::abs(X) - Parameters.Float(6601), 0);
				X = X < 0 ? -Speed : Speed;
				if (Speed == 0) { Sequence.SetStep(1,3); }
			}
			break;
		case 3:
			if (Sequence.OnEntry(1,true)) { Change(Poses.Rest < 0 ? Poses.Idle : Poses.Rest); }
			Sequence.SetStep(1,4);
			break;
		case 4:
			if (Sequence.OnEntry(1,true)) { break; }
			{
				const auto Slot = Input.Slot >= 0 && Input.Slot < 5 ? Input.Slot : 0;
				if (Poses.Incoming[Slot] >= 0)
				{
					Change(Poses.Incoming[Slot]);
					if (!Marked() && !Body->MainTrackTurnedBack() && Body->Animation != Poses.Settled[0]) { break; }
					X = 0;
					Change(Poses.Settled[Slot]);
				}
				Player.RequestAction(90);
			}
			break;
		}
	}
}
