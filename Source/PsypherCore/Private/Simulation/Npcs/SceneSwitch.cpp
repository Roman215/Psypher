#include "Simulation/Npcs/SceneSwitch.h"

#include "Formats/ItemTree.h"
#include "Presentation/StageConversations.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace SwitchAction
		{
			/** Its scene is made; it waits for her; she listens. */
			constexpr uint16 Making = 134, Waiting = 135, Listening = 136;
		}

		constexpr int32 SwitchMark = 320;

		/** Its mark floats where the spot is, not above a head. */
		FNpcInteraction AtTheSpot(FNpcInteraction Interaction)
		{
			Interaction.IndicatorHeight = 0;
			return Interaction;
		}
	}

	bool FSceneSwitch::Is(const FCharacterFields& Character) { return Character.Npc && Character.ObjType == NpcNumber; }

	FSceneSwitch::FSceneSwitch(const FSpriteAnimationSet& Animations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FCharacterFields& Row, const FNpcInteraction& InInteraction)
		: FRefinedNpc(Animations, InParameters, InRandom, Row, FNpcSpeechAnimations::Plain(), AtTheSpot(InInteraction))
	{
		MarkAnimation = SwitchMark;
	}

	void FSceneSwitch::BeforeStep()
	{
		ObjectFlags[0] |= Object::Floating | Object::Rising;
	}

	void FSceneSwitch::Dispatch(uint16 Number)
	{
		Presentation::FStageConversations* Talks = Objects != nullptr ? Objects->Conversations : nullptr;
		switch (Number)
		{
		case ObjectAction::Idle:
			Request(SwitchAction::Making);
			break;
		case SwitchAction::Making:
			if (Talks != nullptr)
			{
				Talks->HoldSwitch(*this);
			}
			Request(SwitchAction::Waiting);
			break;
		case SwitchAction::Waiting: Watch(); break;
		case SwitchAction::Listening: BeginListening(); break;
		default: FRefinedNpc::Dispatch(Number); break;
		}
	}

	void FSceneSwitch::Watch()
	{
		constexpr float Near = 180.0f;
		bTriggered = false;
		const Presentation::FStageConversations* Talks = Objects != nullptr ? Objects->Conversations : nullptr;
		const bool bBeginsByItself = Talks != nullptr && Talks->BeginsByItself(*this);
		if (!bBeginsByItself)
		{
			bSetOff = false;
		}
		FRefinedObject* Found = Objects != nullptr ? Objects->Player() : nullptr;
		const FRefinedPlayer* Player = Found != nullptr ? Found->AsPlayer() : nullptr;
		if (Player == nullptr)
		{
			return;
		}
		const float X = Body.Motion.Position[0];
		if (Near <= std::fabs(X - NearerX(X, Player->Body.Motion.Position[0])))
		{
			bSetOff = false;
		}
		else if (!bSetOff)
		{
			bTriggered = true;
			bSetOff = Player->Grounded();
		}
		if (bBeginsByItself && !Talks->ScenePlays(*this) && !Player->InScene() && !Player->InFrogForm()
			&& !Player->PoweredUp())
		{
			Mark.Highlight();
		}
	}

	void FSceneSwitch::BeginListening()
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr || Objects->Conversations == nullptr)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			// At her height: the spot itself floats.
			Objects->FrameWithPlayer({Body.Motion.Position[0], Player->Body.Motion.Position[1]});
		}
		if (Player->Action() == NpcAction::InScene && Objects->Camera().Sequence.HoldingFocus())
		{
			Objects->Conversations->RequestPage(*this);
			Request(SwitchAction::Waiting);
		}
	}
}
