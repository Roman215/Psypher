#pragma once

#include "Simulation/Enemies/MageBase.h"

namespace Psypher
{
	/** The shots Skulldy looses of its own, by the game's own numbers. */
	namespace SkulldyShot
	{
		/** Its homing spark, and the first of the four bursts it ends in (by how long it flew, a quarter each). */
		constexpr int32 Spark = 0x1CB, FirstBurst = 0x1CC, LastBurst = 0x1CF;
		/** A tornado of the pair it sends either way; a wall it raises from the ground. */
		constexpr int32 Tornado = 0x1D0, Wall = 0x1D1;
	}

	/**
	 * Skulldy (type 28) and Valdo (type 31, of its class in a body of his own), the mages who lead: on the ground they
	 * choose among their teleports (beside their target, or into the air) and every spell of the family; in the air
	 * they float, keep their distance, teleport or come back down, and cast their bolts, sparks, tornadoes and sword
	 * circles. Theirs alone: homing sparks that burst as they end, a pair of tornadoes either way, a circle of swords
	 * about them, and walls raised either side that bar the way until struck down.
	 */
	class FSkulldy final : public FMageBase
	{
	public:
		PSYPHERCORE_API FSkulldy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Type = 28);

		static constexpr std::string_view BodyFile = "Character/REHD_Skulldy.mbs";
		static constexpr std::string_view ValdoBodyFile = "Character/REHD_Verdo.mbs";
		static constexpr int32 Type = 28, ValdoType = 31;

	protected:
		bool CastSpell(uint32 Level, int32 Spell) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ClassBeforeStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		float RunFrom() const override;
		int32 ChooseOnGround(const FTargetMeasure& Of, uint16 Ended) override;
		int32 ChooseFlying(const FTargetMeasure& Of) override;
		int32 ChantFrames(int32 Spell) const override;

	private:
		/** Its sparks: within the first of its frames, every so often one from its hand, up and about by a draw. True
		 * once its frames are out. */
		bool Sparks(uint32 Level, int32 Frames);
		/** Its tornadoes: within the first of its frames, every so often a pair from beyond its hand, either way: the one
		 * ahead from its floor, the one behind from its hand's height. True once its frames are out. */
		bool Tornadoes(uint32 Level, int32 Frames);
		/** Its walls: within the first of its frames, every so often a pair raised either side of its hand on its floor.
		 * True once its frames are out. */
		bool Walls(uint32 Level, int32 Frames);
		/** A wall raised on the ground below a place, moved on past any of its walls standing near it. */
		void RaiseWall(std::array<float, 2> Place);
	};
}
