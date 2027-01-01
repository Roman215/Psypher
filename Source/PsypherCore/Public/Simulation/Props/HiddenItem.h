#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A hidden item (character type 8): unseen where it was placed until struck, when it gives up what it holds (its
	 * arrangement's item, or a roll of the stage level's table), counts its treasure found and is gone.
	 */
	class FHiddenItem final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 8;
		/** The variant that floats (every one the arrangements place). */
		static constexpr int32 Floating = 1;

		PSYPHERCORE_API FHiddenItem(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		bool Floats() const override { return Variant == Floating; }
		std::vector<FLeftThing> LeftBehind() const override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool MeetsMirrorFloors() const override { return false; }
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		/** Its table: the stage level's among the hidden items'. */
		void ClassSetUp() override;
		/** Struck, it gives up what it holds and is gone. */
		void AfterHit(FHitRecord& Hit) override;

	private:
		void Step();
	};
}
