#pragma once

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <vector>

namespace Psypher
{
	/** Leventhan's fireball: it strikes as it sets off, and bursts where it lands (harder as its burst's pose strikes). */
	class FLeventhanFireball final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool CastsNoShadow() const override { return true; }
		void ClassStep() override;
		void LandedStep() override;
	};

	/**
	 * A length of Leventhan's laser (or its head): laid along the beam by the beam itself, drawn over the bodies, turned
	 * along the beam. Ended while its beam is still held, it plays its look's ending pose as it goes, where it has one.
	 */
	class FLeventhanLaserPiece : public FRefinedShot
	{
	public:
		FLeventhanLaserPiece(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Its beam is cut short: it goes, by its ending pose where it has one. */
		virtual void EndHeld();
		/** Its share of a full length along the beam (its scale across), as the beam stretches it. */
		float Length() const { return DrawScale[0]; }
		void SetLength(float Share) { DrawScale[0] = Share; }
		/** Its animation's time, never looped; its animation stepped to a time, or played anew from it (as its beam
		 * keeps them in step). */
		float PoseTime() const { return BodySprite.TimeUnlooped; }
		void TakeTime(float Time) { BodySprite.SetTime(Time, &BodyEvents); }
		void ReplayAt(float Time) { PlayAnimation(BodySprite.Animation, Time, false); }
		/** Laid at a place along the beam's way. */
		void LayAt(std::array<float, 2> Place, std::array<float, 2> Way)
		{
			Body.Motion.Position = Place;
			HeadAlong(Way);
		}

	private:
		bool CastsNoShadow() const override { return true; }
		void FaceAlongFlight(std::array<float, 2> Velocity) override;
		/** The animation it ends with when its beam is cut short (-1 none). */
		int32 EndingPose = -1;
	};

	/**
	 * Leventhan's laser: a beam out of its mouth along its way. Its head first, then its lengths one after another, each
	 * stretched out a share a frame, until the beam reaches its length or its head comes down to the floor (where it
	 * glows); then it is stretched. It holds its lengths and its head in line behind it each frame; they go with it.
	 */
	class FLeventhanLaser final : public FLeventhanLaserPiece
	{
	public:
		FLeventhanLaser(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Its length (from its mouth to its head's end; 0 or less: without end) and its stretch a frame. */
		int32 Reach = -1;
		int32 Stretch = 10;
		/** It has stretched out. */
		bool Stretched() const { return bStretched; }
		void EndHeld() override;
		void Forget(const FRefinedObject& Gone) override;
		void DrawPass() override;

	protected:
		bool FlightEnds(uint32 Level) override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		/** A step of its lengths' stretching; true once it reaches its length. */
		bool StretchStep(uint32 Level);
		/** The kinds of its lengths and its head. */
		int32 PieceKind() const;
		int32 HeadKind() const;
		/** Its head comes down within a length of the floor below it, where the floor's height is. */
		std::optional<float> HeadNearFloor() const;
		/** A full length along it. */
		float Unit = 100.0f;
		bool bStretched = false;
		std::vector<FLeventhanLaserPiece*> Pieces;
		FLeventhanLaserPiece* Head = nullptr;
		/** Its glow where its head meets the floor. */
		FStageEffectLink Glow;
	};

	/**
	 * Leventhan's egg, dropped as it falls: on a side every side may strike, which only Leventhan's glide and tackle
	 * ever do. Struck by them, Leventhan has caught it back and it is gone; else it lies where it lands.
	 */
	class FLeventhanEgg final : public FRefinedShot
	{
	public:
		FLeventhanEgg(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		bool TakesStrikeFrom(const FRefinedObject& Attacker) const override;
		bool AdmitsStrike(FHitRecord& Hit) override;

	protected:
		void LandedStep() override;
	};
}
