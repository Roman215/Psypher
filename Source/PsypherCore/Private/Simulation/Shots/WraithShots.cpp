#include "Simulation/Shots/WraithShots.h"

#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The side no other is friendly to: every side may strike it. */
		constexpr int32 EverySidesFoe = 3;
		/** The player crouching (her action 16) ducks an insect. */
		constexpr uint16 Crouching = 16;
		/** The frames a wall of insects holds off growing back after a strike, and what it grows back a frame. */
		constexpr int32 HeldBackFrames = 60;
		constexpr float Regrowth = 0.1f;

		/** Its wraith is felled, or gone. */
		bool OwnerFelled(const FRefinedObject* Owner)
		{
			return Owner == nullptr || Owner->HitPoints == 0;
		}
	}

	FFanatic::FFanatic(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, Look, Place, Direction, InDelay)
	{
		Group = EverySidesFoe;
	}

	bool FFanatic::TakesStrikeFrom(const FRefinedObject& Attacker) const
	{
		// Its wraith's strikes, and (for a line's) another line's fanatic's.
		if (&Attacker == Owner())
		{
			return true;
		}
		const auto InLine = [](int32 Kind)
		{
			return static_cast<uint32>(Kind - WraithShot::FanaticFar) < 2u;
		};
		const FRefinedShot* Other = Attacker.AsShot();
		return Other != nullptr && InLine(Kind()) && InLine(Other->Kind());
	}

	bool FFanatic::AdmitsStrike(FHitRecord&)
	{
		// Struck, it goes off itself; the strike does nothing more.
		Request(ShotAction::Struck);
		return false;
	}

	void FFanatic::Fly()
	{
		FRefinedShot::Fly();
		// It stays while its wraith slashes; without its wraith it goes off.
		const FRefinedObject* Wraith = Owner();
		if (Wraith == nullptr)
		{
			Request(ShotAction::Struck);
			return;
		}
		if ((Wraith->Action() & 0xFFFEu) != WraithAction::SlashAround)
		{
			Request(ShotAction::Vanish);
		}
	}

	void FFanatic::StruckStep()
	{
		// Going off, it takes its wraith's side and strikes with its kind's attack.
		Group = Owner() != nullptr ? Owner()->Group : 0;
		AttackId = Record().Attack();
		FRefinedShot::StruckStep();
	}

	void FWraithInsect::Fly()
	{
		FRefinedShot::Fly();
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player != nullptr && Player->Action() == Crouching)
		{
			AttackId = -1;
		}
		if (OwnerFelled(Owner()))
		{
			Request(ShotAction::Vanish);
		}
	}

	FInsectWall::FInsectWall(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, Look, Place, Direction, InDelay)
	{
		bSuppliesStageCollision = true;
	}

	void FInsectWall::BeforeSteps()
	{
		ObjectFlags[0] |= Object::NoPush;
		// Drawn at its wear's share of its full strength (a third at the least), eased a tenth of the way a frame.
		const auto Full = static_cast<float>(Record().Durability());
		constexpr float Epsilon = 1.1920929e-07f;
		const float Share = Epsilon <= std::fabs(Full) ? DurabilityLeft() / Full * 0.7f + 0.3f : 0.3f;
		WornScale = WornScale + (Share - WornScale) * 0.1f;
		DrawScale = {WornScale, WornScale};
		if (HeldBack < 1)
		{
			const float Grown = DurabilityLeft() + Regrowth;
			SetDurability(Full < Grown ? Full : Grown);
		}
		else
		{
			--HeldBack;
		}
		if (OwnerFelled(Owner()))
		{
			Request(ShotAction::Vanish);
		}
	}

	void FInsectWall::AfterHit(FHitRecord& Hit)
	{
		FRefinedShot::AfterHit(Hit);
		HeldBack = HeldBackFrames;
	}
}
