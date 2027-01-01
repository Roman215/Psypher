#include "Simulation/Player/Alice.h"
#include "Simulation/Player/Mercedes.h"
#include "Simulation/Player/Oswald.h"
#include "Simulation/Player/PlainForms.h"

namespace Psypher
{
	std::unique_ptr<FRefinedPlayer> MakeRefinedPlayer(int32 Form, const FSpriteAnimationSet& Body,
		const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random)
	{
		switch (Form)
		{
		case PlayerCharacter::Gwendolyn: return std::make_unique<FGwendolyn>(Body, Parameters, Random);
		case PlayerCharacter::Cornelius: return std::make_unique<FCornelius>(Body, Parameters, Random);
		case PlayerCharacter::Mercedes: return std::make_unique<FMercedes>(Body, Parameters, Random);
		case PlayerCharacter::Oswald: return std::make_unique<FOswald>(Body, Parameters, Random);
		case PlayerCharacter::Velvet: return std::make_unique<FVelvet>(Body, Parameters, Random);
		case PlayerCharacter::Alice: return std::make_unique<FAlice>(Body, Parameters, Random);
		case PlayerCharacter::GwendolynInDress: return std::make_unique<FGwendolynInDress>(Body, Parameters, Random);
		case PlayerCharacter::CorneliusUnarmed: return std::make_unique<FCorneliusUnarmed>(Body, Parameters, Random);
		case PlayerCharacter::VelvetUnarmed: return std::make_unique<FVelvetUnarmed>(Body, Parameters, Random);
		default: return nullptr;
		}
	}
}
