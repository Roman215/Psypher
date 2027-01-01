#pragma once

#include "Simulation/Npcs/RefinedNpc.h"

namespace Psypher
{
	/**
	 * The residents' chatter: an unseen spot before some of a stage's people that sets a scene of theirs off. One she has
	 * no part in begins by itself as the player comes near, a mark over the spot until then, and goes on while she does as
	 * she likes; one she listens to is asked for as a talk is.
	 */
	class FSceneSwitch final : public FRefinedNpc
	{
	public:
		/** Its number among the stage's speakers. */
		static constexpr int32 NpcNumber = 1;
		static PSYPHERCORE_API bool Is(const FCharacterFields& Character);

		PSYPHERCORE_API FSceneSwitch(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FCharacterFields& Row, const FNpcInteraction& Interaction);

		bool CastsNoShadow() const override { return true; }
		const FSceneSwitch* AsSwitch() const override { return this; }
		bool Floats() const override { return true; }
		/** She stands near enough for its scene this frame; one that begins by itself says so once each time she comes. */
		bool Triggered() const { return bTriggered; }

	protected:
		void BeforeStep() override;
		void Dispatch(uint16 Number) override;

	private:
		/** It looks for the player, and shows its mark while its scene would begin by itself. */
		void Watch();
		/** The view is drawn over her and the spot, and once she is settled its scene begins. */
		void BeginListening();

		bool bTriggered = false;
		/** She set it off standing on the ground: not again until she has gone and come back. */
		bool bSetOff = false;
	};
}
