#include "Simulation/Shots/DwarfShots.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include "../Combat/DownKinds.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The common effects' sparks a bomb carries: a dwarf's, and the one a bomb turned the player's carries. */
		constexpr int32 FuseSpark = 0x22C, TurnedSpark = 0x22D;
		/** The frames before it bursts through which a bomb or a mine flashes, and its colour. */
		constexpr int32 FuseFlashes = 60;
		constexpr FFlashColour FuseColour{0xFF, 0x00, 0x00, 0xFF};
		/** The flash as a bomb is turned the player's. */
		constexpr int32 TurnedFlash = 0x1AD;
		/** A dwarf's bomb's blast on the ground, and the blasts of a bomb turned the player's. */
		constexpr int32 DwarfGroundBlast = 0x4A, TurnedGroundBlast = 0x4D, TurnedAirBlast = 0x4E;
		/** Low enough over the floor, a bomb bursts on the ground. */
		constexpr float GroundBlastHeight = 60.0f;
		/** A shot's flag: out of play. */
		constexpr uint32 ShotOutOfPlay = 0x20u;
		/** Its own flags: kept from stepping down; out of play. */
		constexpr uint32 NoStepDown = 1u << 1, OutOfPlay = 1u << 16, Nine = 1u << 9;
		/** Its contact: touching the ground (beside the grounded bit). */
		constexpr uint32 TouchesGround = 1u << 4;
		/** The groups: the player's side, every side. */
		constexpr int32 PlayerSide = 1, EverySide = 3;
	}

	FDwarfBomb::FDwarfBomb(int32 InKind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(InKind, InOwner, InLook, Place, Direction, InDelay)
	{
		// Dressed: its blasts its look's; hostile to every side, but on a stage flown through; a spark on its fuse.
		Blasts = InLook.Blasts;
		if (Objects == nullptr || !Objects->Flown())
		{
			Group = EverySide;
		}
		Carry(RaiseCommonEffect(FuseSpark));
	}

	void FDwarfBomb::Carry(FStageEffect* Effect)
	{
		if (const std::shared_ptr<FStageEffect> Carried = Spark.lock())
		{
			Carried->End();
		}
		Spark.reset();
		if (Effect == nullptr || Objects == nullptr)
		{
			return;
		}
		for (const std::shared_ptr<FStageEffect>& Made : Objects->Effects().All())
		{
			if (Made.get() == Effect)
			{
				Spark = Made;
			}
		}
		Effect->Scale = {0.5f, 0.5f};
		Effect->AttachAtCentre(*this, true, -1);
		Effect->Colour = 0x78FFFFFFu;
		Effect->bSoundsPlaced = false;
		// Just behind the shots.
		constexpr int32 ShotsRank = 7;
		Effect->Layer = 3;
		Effect->Depth = RankSortKey(ShotsRank) - 1;
	}

	void FDwarfBomb::ClassStep()
	{
		// It strikes nothing; kept from stepping down; out of play as it sets off.
		AttackId = -1;
		ObjectFlags[0] |= NoStepDown;
		ObjectFlags[2] &= ~Nine;
		if (0 < Unready)
		{
			--Unready;
		}
		if (Unready != 0)
		{
			ObjectFlags[0] |= OutOfPlay;
		}
		BurnFuse();
		// It flashes faster than the eye counts as its fuse runs out.
		if (Fuse < FuseFlashes && (Sequence.Ages()[0] & 3) == 0)
		{
			Flash(2, FuseColour);
		}
	}

	void FDwarfBomb::BurnFuse()
	{
		// Flying or lying (as the step began), its fuse burns; burnt out, it bursts.
		const uint16 Number = StepAction;
		if (Number != ShotAction::Flight && Number != ShotAction::Landed)
		{
			return;
		}
		if (0 < Fuse)
		{
			--Fuse;
		}
		if (Fuse != 0)
		{
			return;
		}
		const float Above = HeightAboveFloor();
		if (Above <= GroundBlastHeight)
		{
			LaunchGroundShot(Blasts[0], Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f);
		}
		else
		{
			LaunchShot(Blasts[1], Body.Motion.Position, {FacingX, 0.0f}, 0);
		}
		bTaskEnded = true;
	}

	bool FDwarfBomb::FlightEnds(uint32)
	{
		// Dragged a little; meeting a wall or the ground fast enough, it bounces up off it, slowed across.
		Drag = 0.1f;
		if ((Body.Motion.ContactFlags & TouchesGround) != 0 || Grounded())
		{
			const float Landing = Body.Ground.LandingSpeed;
			if (1.0f < Landing)
			{
				VelocityX = VelocityX * 0.6f;
				Body.Ground.VerticalVelocity = Landing * -0.8f;
				Request(ShotAction::Flight);
			}
		}
		// Fallen out of the view of a stage flown through, it is gone.
		if (Objects != nullptr && Objects->Flown() && (Body.Motion.ContactFlags & Contact::BelowView) != 0)
		{
			EndTask();
		}
		return false;
	}

	bool FDwarfBomb::AdmitsStrike(FHitRecord& Hit)
	{
		FRefinedObject* Attacker = Hit.Attacker;
		// A dwarf's bomb struck by the player's side is hers: her blasts, out of play, a flash and a spark of hers.
		if (Kind() == DwarfShot::Bomb && Blasts[0] == DwarfGroundBlast && Group != PlayerSide && Attacker != nullptr
			&& Attacker->Group == PlayerSide)
		{
			Group = PlayerSide;
			Blasts = {TurnedGroundBlast, TurnedAirBlast};
			ShotFlags() |= ShotOutOfPlay;
			if (FStageEffect* Flash = RaiseCommonEffect(TurnedFlash))
			{
				Flash->Scale = {0.75f, 0.75f};
				Flash->bSoundsPlaced = false;
			}
			PlayStruckSound(Hit);
			StopTimer = 10;
			ShakeFor(10);
			Carry(RaiseCommonEffect(TurnedSpark));
		}
		// Knocked away by the strike's down, the way the strike sends it; the striker holds it as struck.
		if (Attacker != nullptr && Hit.Record != nullptr)
		{
			const float Facing = StrikeFacing(Hit);
			std::array<float, 2> Launch = DownKinds::Launch(Parameters, Hit.Record->DownKind());
			Launch[0] = Facing * Launch[0];
			VelocityX = Launch[0];
			Body.Ground.VerticalVelocity = Launch[1];
			Attacker->HoldStruck(*this);
		}
		return false;
	}

	void FDwarfMine::ClassStep()
	{
		FRefinedShot::ClassStep();
		if (FramesToGo() < FuseFlashes && (Sequence.Ages()[0] & 3) == 0)
		{
			Flash(1, FuseColour);
		}
	}

	void FDwarfMine::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == DwarfShot::MineBlast)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 5;
		}
	}

	void FDwarfMine::AfterStrike(FHitRecord&)
	{
		// Striking a body, it bursts.
		LaunchShot(DwarfShot::MineBlast, Body.Motion.Position, {FacingX, 0.0f}, 0);
		bTaskEnded = true;
	}

	bool FDwarfMine::AdmitsStrike(FHitRecord& Hit)
	{
		// Struck, it is knocked away as a bomb, sent off by the strike's down.
		if (Hit.Attacker != nullptr && Hit.Record != nullptr)
		{
			const float Facing = StrikeFacing(Hit);
			std::array<float, 2> Launch = DownKinds::Launch(Parameters, Hit.Record->DownKind());
			Launch[0] = Facing * Launch[0];
			const std::array<float, 2> From = {Body.Motion.Position[0], Body.Motion.Position[1] - 30.0f};
			if (FRefinedShot* Bomb = LaunchShot(DwarfShot::Bomb, From, Launch, 0))
			{
				Bomb->SetStartSpeed(std::sqrt(Launch[0] * Launch[0] + Launch[1] * Launch[1]));
			}
		}
		bTaskEnded = true;
		return false;
	}

	void FDwarfMine::VanishStep()
	{
		// Its frames out, it bursts.
		if (!bTaskEnded)
		{
			LaunchShot(DwarfShot::MineBlast, Body.Motion.Position, {FacingX, 0.0f}, 0);
			bTaskEnded = true;
		}
		FRefinedShot::VanishStep();
	}
}
