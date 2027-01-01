#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/** A ball of fire of the Beast's: it flies the way its head faced until it meets the ground, then burns on along it. */
	class FBeastFireball final : public FRefinedShot
	{
	public:
		FBeastFireball(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

	protected:
		void OnLaunch() override;
		bool FlightEnds(uint32 Level) override;

	private:
		/** The side its head faced as it was loosed. */
		float Side;
	};

	/** A ring of fire: through everything, drawn toward its head's target, and turned as it goes. */
	class FBeastFireRing final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void VanishStep() override;
		bool PlayOut(uint32 Level, int32 Animation, bool bUpright) override;

	private:
		void FaceAlongFlight(std::array<float, 2> Velocity) override;
		void Drift();
	};

	/** A block of ice: it breaks in two where it meets the ground. */
	class FBeastIceBlock final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void BeforeSteps() override;
		void OnGrounded() override { Break(); }
		void OnLanding() override { Break(); }
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;

	private:
		void Break();
	};

	/** One of the two it breaks in: thrown up, it goes as it meets the ground coming down. */
	class FBeastIceShard final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void BeforeSteps() override;
		bool FlightEnds(uint32 Level) override;
	};

	/** The ice its great blow leaves on the ground, on which the player slides. */
	class FBeastIceFloor final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		/** Her speed across as it last left it. */
		float Kept = 0.0f;
	};

	/** The mist its great blow leaves: it hangs in the middle of the view. */
	class FBeastMist final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
		void VanishStep() override;

	private:
		void StayInView();
	};
}
