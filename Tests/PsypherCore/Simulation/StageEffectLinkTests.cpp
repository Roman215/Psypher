#include "Simulation/Effects/StageEffects.h"

#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/StageCamera.h"

#include <catch_amalgamated.hpp>

#include <optional>
#include <vector>

using namespace Psypher;

TEST_CASE("A link to an effect lets go whichever of the two goes first", "[Simulation][Effects]")
{
	const FStageCameraLayout Stage;
	FStageEffectSerials Serials;
	Simulation::FMersenneTwister Random;
	std::optional<FStageEffects> Effects(std::in_place, Serials, Stage, Random);

	// Held by one link at a time, and no more once let go.
	FStageEffectLink First, Second;
	FStageEffect& Effect = Effects->Make(StageEffectKind::Plain);
	First.Hold(Effect);
	CHECK(First == &Effect);
	Second.Hold(Effect);
	CHECK(First == nullptr);
	CHECK(Second == &Effect);
	Second.LetGo();
	CHECK(Second == nullptr);

	// A link that moves takes its hold along.
	std::vector<FStageEffectLink> Moved(1);
	Moved[0].Hold(Effect);
	Moved.resize(8);
	CHECK(Moved[0] == &Effect);
	Moved.clear();
	First.Hold(Effect);

	// The holder gone, the effect goes on and goes by itself; the effect gone, the link is empty.
	{
		FStageEffectLink Holder;
		Holder.Hold(Effects->Make(StageEffectKind::Plain));
		CHECK(Holder != nullptr);
	}
	Effects.reset();
	CHECK(First == nullptr);
}
