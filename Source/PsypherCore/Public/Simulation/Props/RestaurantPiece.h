#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/** A piece of the travelling restaurant (character type 17), which unfolds as its cook arrives and then stands. */
	class FRestaurantPiece final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 17, Variants = 3;
		/** The seat, in the colours of whoever sits in it; the table before it; the kitchen. */
		static constexpr int32 Seat = 0, Table = 1, Kitchen = 2;

		PSYPHERCORE_API FRestaurantPiece(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

	protected:
		bool CastsNoShadow() const override { return true; }
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;

	private:
		void Step();
	};
}
