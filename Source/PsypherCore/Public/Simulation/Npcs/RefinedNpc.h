#pragma once

#include "Presentation/NpcInteractionIndicator.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Simulation/NpcTalk.h"
#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	struct FCharacterFields;
	class FSceneSwitch;

	namespace NpcAction
	{
		/** In a scene, which poses it; its talk opening; leaving one. */
		constexpr uint16 InScene = 90, Opening = 91, Leaving = 92;
		/** Its talking begun and ended, as its scene commands. */
		constexpr uint16 TalkStart = 127, TalkEnd = 128;
		/** Its walks about its place, by their length and whether they turn back at their end. */
		constexpr uint16 FirstWalk = 129, LastWalk = 133;
		/** The coin of the one who shows coins as she speaks: shown, and put away. */
		constexpr uint16 CoinShown = 134, CoinAway = 135;
	}

	/**
	 * One of the stage's speakers (an arrangement's NPC): it stands or wanders about its place, its head turned to the
	 * player as she passes, and opens the scene its row names when she talks to it, its body (and for some its mouth)
	 * posed by the scene until she leaves.
	 */
	class FRefinedNpc : public FRefinedObject
	{
	public:
		/** The stage's speakers as the original's factory numbers them all: one type, their own kind apart from it. */
		static constexpr int32 ActorType = 1, ActorGroup = 4;

		PSYPHERCORE_API FRefinedNpc(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FCharacterFields& Row, const FNpcSpeechAnimations& Speech,
			const FNpcInteraction& Interaction);

		bool IsPerson() const override { return true; }
		bool CastsNoShadow() const override;
		FRefinedNpc* AsNpc() override { return this; }
		/** The residents' chatter, of the speakers that are it. */
		virtual const FSceneSwitch* AsSwitch() const { return nullptr; }
		/** It has no level: no row of the characters' is its own, and its status stays a fresh object's. */
		void Prepare(int32, EDifficulty) override { Sequence.SetStep(0, ObjectAction::Entrance); }
		void DrawPass() override;

		/** Its name in scenes (empty for none), the scene its talk plays, as its row gives them. */
		const std::string& SceneName() const { return Name; }
		const std::string& ScenePath() const { return Scene; }
		void SetScene(std::string_view Path) { Scene = Path; }
		/** Its kind and its kind's variant; how it is spoken to and from how far. */
		int32 Kind() const { return NpcKind; }
		const FNpcInteraction& Interaction() const { return Definition; }
		const FNpcSpeechAnimations& Speech() const { return *Poses; }
		/** Its row has it never spoken to, or only by one facing it. */
		bool Silent() const { return Reaction == SilentReaction; }
		bool SpeaksFaceToFace() const { return bFaceToFace; }
		/** Its talk begun or ended, as its scene last asked. */
		const FNpcTalkState& Talk() const { return Talking; }

		/** The way it holds its head (0 ahead; up, down and behind it), one of the five poses of every set. */
		int8 HeadSlot = 0;
		/** It has turned about since it last settled. */
		bool bTurned = false;
		/** The mark over it while it may be spoken to, what that mark draws, and its sprite (bound by what draws it). */
		Presentation::FNpcInteractionIndicator Mark;
		Simulation::FSprite MarkSprite;
		int32 MarkAnimation = Presentation::FNpcIndicatorFrame::Animation;
		const std::optional<Presentation::FNpcIndicatorFrame>& MarkDrawn() const { return MarkFrame; }
		/** The coin she shows, by its scene's command, and whether her hand poses one. */
		int32 Coin = 0;
		bool ShowsCoins() const;
		/** The coin in her hand, while her pose holds one. */
		const Simulation::FSprite* CarriedSprite() const override { return bCoinShown ? &CoinInHand : nullptr; }
		/** Its coin's sprite as it was last placed, shown or not. */
		const Simulation::FSprite& CoinDrawing() const { return CoinInHand; }

	protected:
		int32 MapAnimation(int32) override { return -1; }
		int32 RemapPose(int32 Index) const override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void RunOwnTasks() override;
		void ClassSetUp() override;
		FStatusRules StatusRules() const override;

		/** What it is this frame, before its action. */
		virtual void BeforeStep();
		/** What it does in an action, one step of it. */
		virtual void Dispatch(uint16 Number);
		/** Its scene cancelled by the player, or done with her gone from it: let go of, standing again. */
		void CheckScene();
		void IdleAction();
		/** A walk of a distance about its place, its head following the player for some frames before it sets out. */
		void WalkAction(float Distance, uint32 Frames, bool bTurnsBack);
		/** Its walk set out on, and how it walks on; true once it has gone its way. */
		void SetOut();
		bool WalkOn(float Distance);
		/** It stops at its walk's end; then turns, wanders on or stands. */
		void StopWalk(bool bTurnsBack);
		/** It leaves a talk: the brigand turns to the left again first; any other only stands. */
		void LeavingAction();
		/** It turns about on the spot, its turn played. */
		void TurnAbout(float NewFacing);
		bool PoseDone() const { return AnimationEnded() || BodySprite.MainTrackTurnedBack(); }
		/** It plays the animation a request maps to now. */
		bool Plays(int32 Request) const { return BodySprite.Animation == RemapPose(Request); }
		void Brake() { KeepSpeedAcross(Poses->BrakingFactor(), 0.0f); }
		/** Where the player is about its head: the slot to hold its head in. */
		int8 LookAtPlayer() const;
		/** Beyond its range the way it faces. */
		bool OutOfRange() const;
		/** One of its walks by a draw of the C library's. */
		uint16 DrawWalk() const;
		/** Its poses as it begins and ends to speak, before it is drawn; its mouth's after. */
		void UpdateTalk();
		void UpdateTransitionTalk(int32 StartPose);
		void UpdateMouth();
		/** After its mouth, the coin of one that shows coins: at the box her hand's pose holds for it, or none. */
		void PlaceCoin();

		static constexpr int32 SilentReaction = 1;
		const FNpcSpeechAnimations* Poses;
		const FNpcInteraction Definition;
		std::string Name, Scene;
		int32 NpcKind, Reaction;
		float Range;
		bool bFaceToFace, bReversed;
		std::array<float, 2> Home{};
		FNpcTalkState Talking;
		std::optional<Presentation::FNpcIndicatorFrame> MarkFrame;
		Simulation::FSprite CoinInHand;
		bool bCoinShown = false;
	};

	/** The speaker of an arrangement's row, of its kind's body; none for a row whose kind is not an ordinary speaker's. */
	PSYPHERCORE_API std::unique_ptr<FRefinedNpc> MakeRefinedNpc(const FCharacterFields& Row,
		const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random);
}
