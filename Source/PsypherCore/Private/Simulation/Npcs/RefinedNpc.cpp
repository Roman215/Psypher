#include "Simulation/Npcs/RefinedNpc.h"

#include "Formats/ItemTree.h"
#include "NpcPoses.h"
#include "Presentation/StageConversations.h"
#include "Simulation/Npcs/ItemBox.h"
#include "Simulation/Npcs/Merchant.h"
#include "Simulation/Npcs/SceneSwitch.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr int32 Brigand = 4, CoinSpeaker = 19;
		/** The brigand's turn back to the left as a talk ends. */
		constexpr int32 BrigandTurn = 0x6E;
		/** The spirits among them: the bodiless one, the Psyphers as they speak, the merchants' ghost. */
		constexpr int32 Spirits[] = {12, 26, 27, 36};
		/** The box her hand's pose holds a coin at; the coins' first animation in the on-memory sprite, three apart. */
		constexpr uint32 CoinBox = 16;
		constexpr int32 FirstCoin = 713, CoinsApart = 3;
	}

	FRefinedNpc::FRefinedNpc(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FCharacterFields& Row, const FNpcSpeechAnimations& InSpeech,
		const FNpcInteraction& InInteraction)
		: FRefinedObject(InBody, InParameters, InRandom), Poses(&InSpeech), Definition(InInteraction), Name(Row.NpcLabel),
		  NpcKind(Row.ObjType), Reaction(Row.NpcReact), Range(Row.NpcWalkRange), bFaceToFace(0 < Row.Param0)
	{
		ObjectType = ActorType;
		Variant = Row.VariType;
		Group = ActorGroup;
		// Behind the player and most others.
		DrawRank = 3;
		// Its mouth, hidden until it speaks.
		SetSpriteCount(2);
		// One that shows coins holds the first from the start, drawn only once a pose holds it up.
		if (ShowsCoins())
		{
			CoinInHand.Animation = static_cast<int16>(FirstCoin);
		}
	}

	std::unique_ptr<FRefinedNpc> MakeRefinedNpc(const FCharacterFields& Row, const FSpriteAnimationSet& Body,
		const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random)
	{
		const FNpcInteraction* Interaction = RefinedNpcInteraction(Row);
		if (Interaction == nullptr)
		{
			return nullptr;
		}
		if (const auto Merchant = MerchantAppearance(Row))
		{
			return std::make_unique<FMerchant>(Body, Parameters, Random, Row, *Merchant, *Interaction);
		}
		if (FItemBox::Is(Row))
		{
			return std::make_unique<FItemBox>(Body, Parameters, Random, Row, *Interaction);
		}
		if (FSceneSwitch::Is(Row))
		{
			return std::make_unique<FSceneSwitch>(Body, Parameters, Random, Row, *Interaction);
		}
		const FNpcSpeechAnimations* Speech = FNpcSpeechAnimations::For(Row);
		if (Speech == nullptr)
		{
			return nullptr;
		}
		return std::make_unique<FRefinedNpc>(Body, Parameters, Random, Row, *Speech, *Interaction);
	}

	bool FRefinedNpc::ShowsCoins() const { return NpcKind == CoinSpeaker; }

	bool FRefinedNpc::CastsNoShadow() const { return std::ranges::find(Spirits, NpcKind) != std::end(Spirits); }

	FStatusRules FRefinedNpc::StatusRules() const
	{
		FStatusRules Rules;
		Rules.bAlternateGrowth = bAlternateGrowth;
		return Rules;
	}

	int32 FRefinedNpc::RemapPose(int32 Index) const
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		constexpr int32 Cornelius = 1;
		return Poses->Resolve(Index, FacingX, Player != nullptr && Player->Variant == Cornelius);
	}

	void FRefinedNpc::ClassSetUp()
	{
		if (Definition.Reversed)
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				SpriteAt(Index)->Flags |= Simulation::SpriteFlags::ReverseX;
			}
		}
		Home = Body.Motion.Position;
	}

	void FRefinedNpc::EndAction(int32)
	{
		Request(ObjectAction::Idle);
	}

	void FRefinedNpc::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				BeforeStep();
			}
			else if (Phase == ESequencePhase::Step)
			{
				// The action it ran as the step began is the one it goes through, though its scene's end asks another.
				const uint16 Number = Action();
				CheckScene();
				Dispatch(Number);
			}
			return true;
		});
	}

	void FRefinedNpc::BeforeStep()
	{
		// Nothing strikes it, pushes it or weighs on it.
		ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
		ObjectFlags[1] |= Object1::Weightless;
	}

	void FRefinedNpc::RunOwnTasks()
	{
		FRefinedObject::RunOwnTasks();
		if (Objects != nullptr && Objects->Conversations != nullptr)
		{
			Objects->Conversations->StepScene(*this);
		}
	}

	void FRefinedNpc::CheckScene()
	{
		if (Objects == nullptr || Objects->Conversations == nullptr || Sequence.Ages()[1] == 0 || Silent())
		{
			return;
		}
		Presentation::FStageConversations& Talks = *Objects->Conversations;
		if (Talks.CancelScene(*this))
		{
			return;
		}
		// A talk's scene goes once she stands again; the residents' chatter keeps its own.
		const FRefinedObject* Player = Objects->Player();
		if (AsSwitch() == nullptr && Talks.HoldsScene(*this) && Player != nullptr && Player->Action() == ObjectAction::Idle)
		{
			Objects->Camera().Sequence.ReleaseFocus();
			Request(ObjectAction::Idle);
			Talks.ReleaseScene(*this);
		}
	}

	void FRefinedNpc::Dispatch(uint16 Number)
	{
		struct FWalk { float Distance; uint32 Frames; bool bTurnsBack; };
		static constexpr FWalk Walks[] = {{600.0f, 80, false}, {487.0f, 107, false}, {323.0f, 153, false},
			{608.0f, 80, true}, {316.0f, 102, true}};
		switch (Number)
		{
		case ObjectAction::Entrance:
		{
			// Its files are the stage's own: it appears at once, through the stage's pause, and is readied.
			constexpr uint32 RunsThroughPause = 1u << 6;
			ObjectFlags[1] |= RunsThroughPause;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(ObjectAction::Readied);
			return;
		}
		case ObjectAction::Readied:
			Request(ObjectAction::Idle);
			return;
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Fall:
			if (FallToLanding(1))
			{
				EndAction(0);
			}
			return;
		case NpcAction::Opening:
			if (Objects != nullptr && Objects->Conversations != nullptr)
			{
				Objects->Conversations->StepOpening(*this, Sequence);
			}
			return;
		case NpcAction::Leaving:
			LeavingAction();
			return;
		case NpcAction::TalkStart:
		case NpcAction::TalkEnd:
			if (const auto Next = Talking.Dispatch(Number, BodySprite))
			{
				Request(*Next);
			}
			return;
		case NpcAction::CoinShown:
		case NpcAction::CoinAway:
			if (!ShowsCoins())
			{
				return;
			}
			if (Number == NpcAction::CoinShown && Objects != nullptr && Objects->Conversations != nullptr)
			{
				Coin = Objects->Conversations->CommandValue(*this);
			}
			Request(NpcAction::InScene);
			return;
		default:
			if (NpcAction::FirstWalk <= Number && Number <= NpcAction::LastWalk)
			{
				const FWalk& Walk = Walks[Number - NpcAction::FirstWalk];
				WalkAction(Walk.Distance, Walk.Frames, Walk.bTurnsBack);
			}
			return;
		}
	}

	void FRefinedNpc::IdleAction()
	{
		constexpr uint32 RestFrames = 120;
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(NpcPose::OfHead(NpcPose::HeadLeft, HeadSlot));
			HeadSlot = 0;
		}
		if (AnimationEnded())
		{
			ChangeAnimation(NpcPose::Standing);
		}
		if (0.0f < Range && RestFrames < Sequence.Ages()[1])
		{
			Request(DrawWalk());
		}
	}

	void FRefinedNpc::LeavingAction()
	{
		if (NpcKind != Brigand)
		{
			IdleAction();
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, 0.0f < FacingX ? 1 : 2);
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = -1.0f;
				ChangeAnimation(BrigandTurn);
			}
			else if (AnimationEnded())
			{
				Sequence.SetStep(1, 2);
			}
			return;
		default:
			IdleAction();
			return;
		}
	}

	void FRefinedNpc::PlaceCoin()
	{
		bCoinShown = false;
		const FSpriteAnimationSet* Items = Objects != nullptr ? Objects->ItemAnimations() : nullptr;
		const std::optional<std::array<float, 2>> Hand = ShowsCoins() && Items != nullptr ? BoxCorner(CoinBox, 0) : std::nullopt;
		if (!Hand)
		{
			return;
		}
		if (CoinInHand.Set != Items)
		{
			CoinInHand.Set = Items;
			CoinInHand.Flags = Simulation::SpriteFlags::Playing;
			SetRefinedSpritePose(CoinInHand, FirstCoin, 0.0f, nullptr);
		}
		CoinInHand.DisplayList = static_cast<int16>(ShownView());
		CoinInHand.Priority = DrawLayer + 1;
		CoinInHand.Matrix.Rows[3] = {(*Hand)[0], (*Hand)[1], 0.0f, 1.0f};
		// A coin already in hand keeps its pose; nothing steps it, so each shows its animation's first drawing.
		const int32 Animation = FirstCoin + CoinsApart * Coin;
		if (CoinInHand.Animation != Animation && !SetRefinedSpritePose(CoinInHand, Animation, 0.0f, nullptr))
		{
			return;
		}
		CoinInHand.Pose();
		bCoinShown = 0 <= CoinInHand.Animation;
	}

	void FRefinedNpc::DrawPass()
	{
		UpdateTalk();
		FRefinedObject::DrawPass();
		UpdateMouth();
		PlaceCoin();
		MarkFrame = Mark.Update(true, Action(), Body.Motion.Position, Definition, Parameters);
	}
}
