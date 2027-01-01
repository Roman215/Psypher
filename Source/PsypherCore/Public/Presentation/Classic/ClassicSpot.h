#pragma once

#include "Presentation/Classic/ClassicStage.h"
#include "Simulation/Classic/ClassicActor.h"

namespace Psypher::Presentation
{
	/** The light a scene puts on one of its actors, the area dark about them. It is no actor of the area's. */
	class FClassicSpot final : public Simulation::FClassicActor
	{
	public:
		static constexpr Simulation::FClassicArtFiles Art{"DRAMAMAN.MBP", "DRAMAMAN.FTP"};

		FClassicSpot(Simulation::FClassicWorld& InWorld, FClassicStage& InStage) : FClassicActor(InWorld), Stage(InStage)
		{
			bBody = false;
			bHidden = true;
		}

		/** The area goes dark and the light comes up on them after a wait; in all it takes so many steps and its going. */
		void Darken(FClassicActor* InOn, int32 InLength, int32 InWait, bool bInStrong);
		/** The light falls on them before an area only dimmed. */
		void Dim(FClassicActor* InOn, int32 InLength);
		/** A step, once the actors are in their places. */
		void Follow(bool bHeld);
		/** All is as it was before, at once. */
		void PutRight();

	private:
		enum EDoing : uint8 { Darkens = 1, Dims = 2 };
		using FTint = std::array<uint8, 4>;

		void Act() override;
		void StepDarken();
		void StepDim();
		/** Its own drawing over the ground by so much, or none any more. */
		void Light(uint8 Above, int32 Index);
		void PutOut();
		void TintAll(const FColour& Goal, int32 Steps) const;
		/** The bluish cover over every actor: kept on, or taken off. */
		void CoverAll(bool bOn) const;
		void ClearAll(int32 Steps) const;

		FClassicStage& Stage;
		FClassicActor* On = nullptr;
		int32 Length = 0;
		int32 Wait = 0;
		bool bStrong = false;
	};
}
