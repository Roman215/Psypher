#pragma once

#include "Presentation/SceneDialoguePage.h"
#include "Presentation/PlayerConversationEntry.h"
#include "Simulation/MerchantAnimations.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Simulation/NpcTalk.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Support/SceneSpeakerViews.h"

namespace Psypher::Tests
{
	/** The Endelphia stage cast. Isolated UI tests can leave the vendor's sprite unbound. */
	class FVendorStage final : public Presentation::ISceneDialogueStage
	{
	public:
		class FActor final : public Presentation::FPlayerConversationActor
		{
		public:
			std::vector<uint8> Actions;
			/** A merchant's look: its poses are the merchant's own numbers, and it answers its talk actions. */
			std::optional<EMerchantAppearance> Merchant;
			FNpcTalkState Talk;
			const FNpcSpeechAnimations* SpeechAnimations = nullptr;
			FRefinedSpriteEvents BodyEvents;
			bool PlayerAnimations = false;
			uint8 EffectPreparations = 0;
			void PrepareConversationEffects() override { ++EffectPreparations; }
			Simulation::FSprite* Sprite = nullptr;
			Simulation::FSprite* PrimarySprite() override { return Sprite; }
			void Turn(float NewFacing) override { Facing = NewFacing; }
			void RequestAction(uint8 Action) override
			{
				Actions.push_back(Action);
				if (Merchant || SpeechAnimations || PlayerAnimations) { CurrentAction = Action; }
			}
			void PlayAnimation(int32 Number, float Time, ESceneAnimationMethod Method) override
			{
				if (Sprite && (Merchant || SpeechAnimations || PlayerAnimations))
				{
					const int32 Mapped = Merchant ? MerchantAnimationNumber(*Merchant, Number, false)
						: SpeechAnimations ? SpeechAnimations->Resolve(Number, Facing) : Number;
					if (Method == ESceneAnimationMethod::Set || Sprite->Animation != Mapped)
					{
						SetRefinedSpritePose(*Sprite, Mapped, Time, &BodyEvents);
					}
					Animation = Sprite->Animation;
				}
				else { Animation = static_cast<int16>(Number); }
			}
			/** A merchant's talk actions answered as a speaker's talk answers them, and its body stepped. */
			void StepMerchant()
			{
				if (!Merchant || !Sprite) { return; }
				if (const auto Next = Talk.Dispatch(CurrentAction, *Sprite))
				{
					RequestAction(static_cast<uint8>(*Next));
				}
				Sprite->Step(&BodyEvents);
				Sprite->Pose();
				Animation = Sprite->Animation;
				AnimationMarked = (Sprite->Flags & Simulation::SpriteFlags::Marked) != 0;
			}
		};

		FVendorStage()
		{
			Cast[0].Commands = ESceneCommandTable::Player;
			Cast[0].Motion.Position = {-50.25f,-85};
			Cast[0].CountsForVoice = Cast[0].UsesRecoveryAction = true;
			Cast[1].Name = "vendor_pooka02";
			Cast[1].Commands = ESceneCommandTable::Npc;
			Cast[1].Motion.Position = {75.5f,-85};
			Cast[1].CountsForVoice = true;
			Cast[2].Name = "dramaman";
			Cast[2].Commands = ESceneCommandTable::Npc;
			Cast[2].Motion.Position = {980,-85};
			for (uint32 I = 0; I < Cast.size(); ++I) { Cast[I].Layer = 45 + I; }
		}

		std::array<FActor, 3> Cast;
		std::optional<uint32> FindActor(std::string_view Name) override
		{
			for (uint32 I = 0; I < Cast.size(); ++I) { if (Actor(I).Name == Name) { return I; } }
			return Player();
		}
		std::optional<uint32> Player() const override { return 0; }
		Presentation::FSceneDialogueActor& Actor(uint32 Id) override { return Cast[Id]; }
		FRefinedView StageView() const override { return {}; }
		float CameraZoom() const override { return 0.8f; }
		const Simulation::FMatrix44& SpeechPixels() const override { return Tests::SpeechPixels; }
		const Simulation::FMatrix44& InversePixels(uint32) const override { return Tests::ActorInversePixels; }
	};
}
