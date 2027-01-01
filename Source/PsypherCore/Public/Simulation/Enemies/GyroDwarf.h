#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The gyro dwarf's actions above the common ones, by the game's own numbers. */
	namespace GyroDwarfAction
	{
		/** Its cannon, fired out of a swoop at its target; the bombs it scatters (which its own choice never asks). */
		constexpr uint16 Cannon = 100, Bombs = 101;
	}

	/** The shots a gyro dwarf looses, by the game's own numbers. */
	namespace GyroDwarfShot
	{
		/** Its cannon's shell, and two more shells its dressing gives a look (no routine of its own looses them). */
		constexpr int32 Shell = 0x16, SecondShell = 0x17, ThirdShell = 0x18;
	}

	/**
	 * What both gyro dwarves share: a dwarf in a flying machine that floats, flies at one of three heights (each of its
	 * poses in the air has a twin for each) and, knocked out of the air, throws its pilot out, who falls dead.
	 */
	class FGyroCraft : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FGyroCraft(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "character/REHD_GyroDwarf.mbs";
		/** Its pilot's variant of the dwarf. */
		static constexpr int32 PilotVariant = 2;

		/** How high it flies: level (0), a little up (1) or high (2). */
		int32 Elevation() const { return Tier; }
		void SetElevation(int32 Value) { Tier = Value; }

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 RemapPose(int32 Index) const override;
		void AnimationSet() override;
		void AfterStep() override;
		bool Floats() const override { return true; }
		/** Its cannon's shell in its own body as it sets off and flies; whatever ends it, the stage's common effects'. */
		void DressShell(FShotLook& Look);

	private:
		int32 Tier = 0;
		/** Its pilot has been thrown out. */
		bool bPilotThrown = false;
	};

	/**
	 * The gyro dwarf (type 48): it turns to its target, flies to a place short of it and above, and lobs a shell from its
	 * cannon; the battleship sends it out at one of its heights.
	 */
	class FGyroDwarf final : public FGyroCraft
	{
	public:
		PSYPHERCORE_API FGyroDwarf(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		static constexpr int32 Type = 48;

	protected:
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		/** Its cannon (100): flown toward a place short of its target and above, then slowed; after its time the shell
		 * lobbed past itself that far. */
		void FireCannon();
		/** Its bombs (101): wound up, then five scattered from under it. */
		void ScatterBombs();
	};

	/** The flown gyro dwarf's actions above the common ones, by the game's own numbers. */
	namespace FlownGyroDwarfAction
	{
		/** Its cannon, fired along the way its height gives (changing first to the height whose way lies nearest
		 * hers); three bombs lobbed up ahead of it; its leaving, up and ahead out of the view. */
		constexpr uint16 Cannon = 100, Bombs = 101, Leave = 103;
	}

	/** The flown gyro dwarf's shots: its cannon's shell (its bombs are the dwarf's, on the player's side). */
	namespace FlownGyroDwarfShot
	{
		constexpr int32 Shell = 0x1C9;
	}

	/**
	 * The flown gyro dwarf (type 102), on a stage flown through: as many times as its arrangement gives it fires its
	 * cannon (variant 0, turning to her first, or at times instead, when she is behind it) or lobs its bombs (variant
	 * 1), then flies off up and ahead, gone once out of the view or at its point.
	 */
	class FFlownGyroDwarf final : public FGyroCraft
	{
	public:
		PSYPHERCORE_API FFlownGyroDwarf(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		static constexpr int32 Type = 102;
		/** Its variant that lobs bombs. */
		static constexpr int32 BomberVariant = 1;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassSetUp() override;
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** Its cannon (100): changed to its height, then fired: true once played out. */
		bool CannonSteps();
		/** Its bombs (101): true once played out. */
		bool BombsSteps();
		/** Its leaving (103): its move played out, or out of the view above, it is gone. */
		void LeaveSteps();
		/** Its height changed: the pose from its height to the next, and that height once it ends (true then, or at
		 * once when there is no change). */
		bool ChangeHeight(uint32 Level, int32 To);

		/** The height its cannon fires from (3: the one whose way lies nearest hers, as it begins). */
		int32 CannonHeight = 3;
		/** Its attacks made, and as many as its arrangement gives it. */
		int32 Attacks = 0, MostAttacks = 0;
	};
}
