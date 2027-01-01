#pragma once

#include "Simulation/Classic/ClassicActor.h"

namespace Psypher::Simulation
{
	class FClassicFlags;

	/** A phozon, a scene's or let go in a fight: it wanders about until an actor that draws phozons takes it, or its life is over. */
	class FClassicPhozon final : public FClassicActor
	{
	public:
		enum class EOf : uint8 { Scene, Fight };

		/** No more than this many are about at once. */
		static constexpr int32 Most = 100;

		PSYPHERCORE_API FClassicPhozon(FClassicWorld& InWorld, const FClassicFlags& InFlags, EOf InOf);

		/** One more about, under another if it is given one, with which it goes (none, when there are so many already: null). */
		static FClassicPhozon* Come(FClassicWorld& World, const FClassicFlags& Flags, EOf Of, FClassicActor* Under = nullptr);
		/** How many are about that nobody has taken yet. */
		static int32 About(const FClassicWorld& World);

	private:
		enum EPart : uint8 { Appears, Wanders, IsTaken };

		void Act() override;
		void Prepare(bool bHeld) override;
		void Wander();
		FPoint NextGoal();
		/** The player, as soon as she draws it in a fight, and else the nearest that does. */
		FClassicActor* WhoDraws();
		/** The nearest of those that draw phozons, looked for again once in a while. */
		FClassicActor* FindWell();
		/** Its trail: where it has been, a place every other step, and where it goes now. */
		void LeaveTrail();

		const FClassicFlags& Flags;
		const EOf Of;
		FPoint Goal{};
		float Angle = 0.0f;
		const FClassicActor* Well = nullptr;
		int32 UntilSearch = 0;
		int32 UntilDrawn = 10;
		int32 SinceGoal = 0;
		uint32 Age = 0;
		bool bFar = false;
		bool bDrawn = false;
	};
}
