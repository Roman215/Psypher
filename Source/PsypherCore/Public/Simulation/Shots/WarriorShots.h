#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * The weapon a warrior throws (0x222): it flies as a shot, then lies where it lands, its landed pose held, its owner
	 * not told, until the warrior takes it up or draws another; it goes when its warrior does.
	 */
	class FWarriorWeapon final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		void LandedStep() override;
	};
}
