#include "Simulation/Shots/GalonShots.h"

#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/GalonParameters.h"

namespace Psypher
{
	namespace Parameter = GalonParameter;

	bool FGalonWraith::FlightEnds(uint32 Level)
	{
		constexpr int32 StrikingPose = 0x19;
		const bool bEntered = Sequence.OnEntry(Level, true);
		if (Sequence.Steps()[Level] == 0)
		{
			if (bEntered)
			{
				LaunchShot(GalonShot::SacrificeFirst, Body.Motion.Position, {FacingX, 0.0f});
				LaunchShot(GalonShot::SacrificeSecond, Body.Motion.Position, {FacingX, 0.0f});
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::WraithWait)) <= Sequence.Ages()[Level]
				&& BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		if (bEntered)
		{
			ChangeAnimation(StrikingPose);
		}
		return AnimationEnded();
	}

	void FGalonWraith::DressShot(int32 Kind, FShotLook& Look)
	{
		constexpr int32 BeforeIt = 3;
		Look.Animations = &Animations;
		if (Kind == GalonShot::SacrificeFirst)
		{
			Look.Poses[3] = 0x1B;
			Look.EndingPose = 0x1C;
			Look.DrawRank = BeforeIt;
		}
		else if (Kind == GalonShot::SacrificeSecond)
		{
			Look.Poses[3] = 0x1D;
			Look.EndingPose = 0x1E;
		}
	}

	bool FGalonSacrifice::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0)
		{
			if (static_cast<uint32>(Parameters.Int(Parameter::SacrificeWait)) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(Look().EndingPose);
		}
		return AnimationEnded();
	}
}
