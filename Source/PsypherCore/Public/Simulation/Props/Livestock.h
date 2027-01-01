#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	class FWorldItem;

	/**
	 * A sheep or a chicken, born of a planted seed or egg: on the enemies' side, it wanders, turning and hopping by
	 * draws; felled, it leaves its meat. While the player is in a scene it walks on until 500 from her, then stands
	 * until she comes nearer; Belial's vacuum lifts it toward its mouth and eats it.
	 */
	class FLivestock : public FRefinedObject
	{
	public:
		bool IsFarmAnimal() const override { return true; }
		const FRefinedObject* OwnedBy() const override { return Maker; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;
		/** It enters the stage where its maker made it, facing a way, at its maker's level and on the enemies' side. One made
		 * again as it was left has no maker. */
		PSYPHERCORE_API void Enter(std::array<float, 2> Place, float Facing);
		std::vector<FLeftThing> LeftBehind() const override;

	protected:
		/** The scene action: walking on, then standing, while the player is in a scene. */
		static constexpr uint16 SceneAction = 103;
		/** For the first frames of a walk a wall turns it back; after them it wanders by draws. */
		static constexpr uint32 EarlyFrames = 120;

		FLivestock(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FRefinedObject* Maker, int32 Type, int32 Meat);

		void Request(uint16 Action) override { ObjectRequest(Action); }
		void RunActions() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}
		/** Its top speed across this frame; what its class does before and after the frame's action (a chicken looks
		 * for seeds after it); its actions by number. */
		virtual float TopSpeed() const = 0;
		virtual void BeforeFrame() {}
		virtual void AfterFrame() {}
		virtual void ClassActions() = 0;
		/** The common actions every animal takes as the object's (entrance, falling, felled, the down's, the scene's). */
		bool CommonActions();
		/** Fallen: its jump's pose until it stands, then its end. */
		void FallAction();
		/** Felled: its meat left where it fell, thrown up, and it is gone. */
		void FelledAction();
		/** While the player is in a scene: on (its walk) until 500 from her, then still until she is within 500 again. */
		void SceneStandOff();
		/** Its speed across gains its facing, held within its top speed. */
		void Amble();
		/** Off its floor's end or into a wall, or after a while, it turns, hops or (later) idles by a draw. */
		void WanderChoice(uint32 Frames, bool bBlocked);
		/** Its hop's speeds: across at least a least, its jump's speed up and its pull. */
		void Hop(float Least, std::size_t Up, std::size_t Pull, int32 Pose);

		const FRefinedObject* Maker;
		/** The item its meat is. */
		int32 Meat;
	};

	/** A sheep (character type 19), born at a baromett's hand. */
	class FSheep final : public FLivestock
	{
	public:
		static constexpr int32 Type = 19;

		PSYPHERCORE_API FSheep(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FRefinedObject* Maker);

	protected:
		int32 MapAnimation(int32 Request) override;
		void EndAction(int32 Reason) override;
		float TopSpeed() const override { return 6.0f; }
		void ClassActions() override;
		/** It is made where it is. */
		bool SetOnFloorAsItAppears() const override { return false; }
	};

	/**
	 * A chicken (character type 20): a chick hatched from an egg, or a hen. It pecks up the seeds lying near it on its
	 * floor; three eaten, a chick grows into a hen, and a hen lays an egg.
	 */
	class FChicken final : public FLivestock
	{
	public:
		static constexpr int32 Type = 20;

		PSYPHERCORE_API FChicken(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FRefinedObject* Maker, bool bChick);

		float ShadowDepth() const override;
		void Forget(const FRefinedObject& Gone) override;
		bool IsChick() const { return bChick; }
		std::vector<FLeftThing> LeftBehind() const override;
		void SetEaten(int32 Seeds) { Eaten = Seeds; }

	protected:
		int32 MapAnimation(int32 Request) override;
		/** A chick's poses are its own. */
		int32 RemapPose(int32 Index) const override;
		void EndAction(int32 Reason) override;
		/** Its picture faces the other way. */
		void ClassSetUp() override;
		float TopSpeed() const override { return bChick ? 2.0f : 3.0f; }
		/** A chick is lighter on its feet (its frame's flag). */
		void BeforeFrame() override;
		void AfterFrame() override { LookForSeed(); }
		void ClassActions() override;
		/** Felled, it no longer has its seed in mind. */
		void Felled() override;

	private:
		static constexpr uint16 Peck = 100, Grow = 101, Lay = 102;
		/** Without a seed in mind (and not pecking), the nearest seed lying loose on its floor that no other has in
		 * mind. */
		void LookForSeed();
		void IdleAction();
		void WalkAction();
		void TurnAction();
		/** Pecking (100): turned to its seed, walking to it, pecking it up (one more eaten); a hen or chick with
		 * three eaten grows or lays. */
		void PeckAction();
		/** A chick grows into a hen (101); a hen lays an egg behind her (102). */
		void GrowAction();
		void LayAction();

		bool bChick;
		/** The seed it has in mind, and the seeds it has eaten. */
		FWorldItem* Seed = nullptr;
		int32 Eaten = 0;
	};
}
