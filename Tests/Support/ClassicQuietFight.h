#pragma once

#include "Simulation/Classic/ClassicWorld.h"

#include <array>

namespace Psypher::Tests
{
	using namespace Simulation;

	/** A fight nobody hears of: a test hears what it asks for by its own. */
	struct FQuietFight : IClassicFight
	{
		void Harmed(const FClassicCharacter&, int32) override {}
		void Mended(const FClassicCharacter&, int32) override {}
		void Ailed(const FClassicCharacter&, EClassicAilment, int32, int32) override {}
		void Resisted(const FClassicCharacter&, EClassicAilment) override {}
		void ShakeView() override {}
		void ShakeView(const FCameraShakeWave&) override {}
		void SteadyView() override {}
		void TrembleView(int32) override {}
		void LookTo(const FClassicLook&) override {}
		void HoldViewsHeight() override {}
		void LetViewBack() override {}
		void Said(int32) override {}
		void Read(uint16) override {}
		bool Tells() const override { return false; }
		void ClockBack() override {}
		void Grew(const FClassicPlayer&, bool) override {}
		void Met(const FClassicCharacter&) override {}
		void WasStruck() override {}
		int32 Chain() const override { return 0; }
		bool GroundWears() const override { return true; }
	};
}
