#include "Simulation/Shots/CauldronShots.h"

#include "Simulation/Enemies/CauldronParameters.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	namespace Parameter = CauldronDroneParameter;

	void FCauldronBeam::AfterSteps()
	{
		ObjectFlags[0] |= ObjectFlags::Object::NearFallStart;
	}

	bool FCauldronMissile::WaitFrame(uint32 Level)
	{
		EaseSpeeds(Parameters.Float(Parameter::MissileSlowing));
		if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::MissileStraight))) < Sequence.Ages()[Level])
		{
			SteerAt(HomingPoint(), Parameters.Float(Parameter::MissileSlowTurn));
		}
		return Speed() < Parameters.Float(Parameter::MissileSlowest);
	}

	void FCauldronMissile::SteerFrame(uint32 /*Level*/)
	{
		GainSpeeds(Parameters.Float(Parameter::MissileGain), Parameters.Float(Parameter::MissileSpeed));
		SteerAt(HomingPoint(), Parameters.Float(Parameter::MissileTurn));
	}
}
