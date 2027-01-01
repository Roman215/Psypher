#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The last dragon's actions above the common ones, by the game's own numbers. */
	namespace LastDragonAction
	{
		constexpr uint16 Bite = 100, Gust = 101, GroundLightning = 102, Thunder = 103, Bullets = 104;
		/** It backs out of the view, and comes into it again from the other side. */
		constexpr uint16 Retreat = 125;
	}

	/** The shots the last dragon looses, by the game's own numbers. */
	namespace LastDragonShot
	{
		constexpr int32 Thunder = 0xFC, GroundBolt = 0xFD, Bullet = 0xFE, Tail = 0xFF;
	}

	/**
	 * The last dragon (type 40, the foe of Armageddon's fifth battle): larger than the view, it hangs in the air beside
	 * the player wherever she climbs, its own body ground she may stand on. Each of its gauges broken takes a part of its
	 * body and of the stage with it, the first two driving it out of the view to come back higher up from the other side;
	 * it fights by how much of it is gone: bullets that gather about her, then thunder, then its bite, lightning along the
	 * ground she stands on, the gust of its wings, and its tail through the view by its own clock.
	 */
	class FLastDragon final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FLastDragon(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_Leavanthan.mbs";
		static constexpr int32 Type = 40;
		/** How much of it is gone: none of it as it begins, up to this once it is nearly beaten. */
		static constexpr int32 LastPhase = 5;
		int32 Phase() const { return Gone; }

		PSYPHERCORE_API void DrawPass() override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool MayChooseAfter(uint16 Action) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		void ClassAfterSequence() override;
		void RunOwnTasks() override;
		void ActionChanging(uint16 Next) override;
		void GaugeBroken() override;
		void AfterHit(FHitRecord& Hit) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool VanishesAtOnce() const override { return true; }

	private:
		/** The ground its lightning runs along: the height its floor is sought from, how far it reaches across, and the
		 * numbers its floors go by. */
		struct FLitGround
		{
			float SoughtFrom = 0.0f;
			float Least = 0.0f, Most = 0.0f;
			std::array<int32, 5> Floors{};
		};

		/** A gauge broken breaks off the next part of it. */
		void BreakPart();
		/** A part of its body bursts off it at the box that marks it, the view turned to it; its phase is on once it has. */
		void ShedPart(int32 Animation, uint32 Box);
		/** Its tail whips through the view by its own clock. */
		void WhipTail();
		/** It is drawn to its place by the player. */
		void Follow();
		/** It roars over the whole view, from either side. */
		void Roar();
		/** An effect of its own over the whole view. */
		FStageEffect* RaiseOverView(int32 Animation, bool bUnheld);
		/** The ground under the player. */
		FLitGround GroundUnder(const FRefinedObject& Player) const;

		void RetreatStep(uint32 Level);
		void BiteStep(uint32 Level);
		void GustStep(uint32 Level);
		void GroundLightningStep(uint32 Level);
		void ThunderStep(uint32 Level);
		void BulletsStep(uint32 Level);

		/** How much of it is gone (0 to 5), and the frames since the part that takes it on was shed (none waits: -1). */
		int32 Gone = 0, ShedFrames = -1;
		/** A gauge has broken since its last frame; it owes the view its retreat. */
		bool bBroken = false, bRetreats = false;
		/** This frame it is drawn to its place, and keeps off the stage's height for its gust. */
		bool bFollows = true, bGusts = false;
		uint32 TailFrames = 0;
		/** The choices it has made, which go by threes and fives. */
		uint32 Choices = 0;
	};
}
