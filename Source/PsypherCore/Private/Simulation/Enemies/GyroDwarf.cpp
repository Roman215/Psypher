#include "Simulation/Enemies/GyroDwarf.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GYRODWARF.*: its move, its cannon's swoop, how far short of its target and above, and its shell's pace. */
		namespace Parameter
		{
			constexpr std::size_t MoveSpeed = 0xF88, MoveAcceleration = 0xF89, MoveDeceleration = 0xF8A;
			constexpr std::size_t SwoopSpeed = 0xF8B, SwoopGain = 0xF8C, SwoopTime = 0xF8D;
			/** How far short of its target it swoops and how far above, by how high it flies. */
			constexpr std::size_t ShortOf[] = {0xF8E, 0xF90, 0xF92}, Above[] = {0xF8F, 0xF91, 0xF93};
			constexpr std::size_t ShellPace = 0xF95;
		}

		constexpr float Epsilon = 1.1920929e-07f;
		/** The pose its pilot is thrown out in. */
		constexpr int32 ThrownDown = 0x10F;
		/** The frames it swoops before its cannon fires, and winds its bombs up. */
		constexpr uint32 SwoopFrames = 90, BombWindUp = 60;
		/** Its cannon's poses (swooping, firing) and its bombs' (winding up, scattering). */
		constexpr int32 Swooping = 0xD1, Firing = 0xD2, WindingUp = 0xD3, Scattering = 0xD4;
		/** The box its cannon's mouth is; the gravity its shell falls by; how far above its aim the shell is lobbed to. */
		constexpr uint32 MouthBox = 3;
		constexpr float ShellPull = 0.7f, ShellLift = 100.0f;
		/** How near the stage's top it flies, and how far ahead it swoops with no target. */
		constexpr float UnderTop = 150.0f, Ahead = 300.0f;
		/** Where its bombs leave from, the ways they go (across its facing, and down) and how far each way varies. */
		constexpr float BombAcross = 19.0f, BombHeight = -175.0f, BombSpread = 0.2f;
		constexpr std::array<float, 2> BombWays[] = {{-1.0f, -2.0f}, {-0.6f, -4.0f}, {-0.0f, -7.0f}, {0.6f, -4.0f},
			{1.0f, -2.0f}};

		/** Its animations by request (-1: none). */
		constexpr int32 Poses[][2] = {
			{10000, 0xCA}, {10001, 0xCC}, {10002, 0xD6}, {10003, 0xD5}, {10004, 0xD7}, {10005, 0xD8}, {10007, 0xDA},
			{10008, 0xD9}, {10009, 0xDB}, {10010, 0xDC}, {10021, 0x10E}, {10022, ThrownDown}, {10023, 0x110},
			{10028, 0x110}, {10031, 0xCD}, {10032, 0xCE}, {10033, 0xCF}, {10034, 0xD0}, {10050, 0x111}, {10058, 0xDD},
			{10059, 0x113}, {10060, 0xDE}, {10061, 0x111}, {10062, 0xCB},
		};
	}

	FGyroCraft::FGyroCraft(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	FGyroDwarf::FGyroDwarf(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGyroCraft(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
	}

	int32 FGyroCraft::MapAnimation(int32 Request)
	{
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	int32 FGyroCraft::RemapPose(int32 Index) const
	{
		// Each of its poses in the air has a twin for each height it flies at.
		constexpr int32 First = 0xC8, End = 0xDF, Raised[] = {0, 0x18, 0x2F};
		return First <= Index && Index < End ? Index + Raised[Tier] : Index;
	}

	void FGyroCraft::AnimationSet()
	{
		// Thrown out of the air, its pilot falls out of it, dead, for no phozons, score or numbers.
		if (BodySprite.Animation != ThrownDown || bPilotThrown)
		{
			return;
		}
		bPilotThrown = true;
		FRefinedEnemy* Pilot = Objects != nullptr
			? Objects->MakeActor(FDwarf::Type, PilotVariant, *this, Body.Motion.Position, FacingX) : nullptr;
		if (Pilot != nullptr)
		{
			Pilot->bEntersInTheAir = true;
			Pilot->bReleasesNoPhozons = true;
			Pilot->bScoresNothing = true;
			Pilot->bShowsNoNumbers = true;
			Pilot->bFelledAtOnce = true;
			Pilot->SilenceBody();
		}
	}

	FMoveSpeeds FGyroDwarf::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAcceleration),
			Parameters.Float(Parameter::MoveDeceleration)};
	}

	void FGyroCraft::DressShell(FShotLook& Look)
	{
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[2] = 0x115;
		Look.Poses[3] = 0x116;
		Look.Poses[4] = 7;
		Look.Poses[7] = 3;
		Look.bEndsInCommonEffects = true;
	}

	void FGyroDwarf::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Own = [this, &Look]()
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
		};
		switch (Kind)
		{
		case GyroDwarfShot::Shell:
			DressShell(Look);
			break;
		case GyroDwarfShot::SecondShell:
			Own();
			Look.Poses[3] = 7;
			break;
		case GyroDwarfShot::ThirdShell:
			Own();
			Look.Poses[3] = 3;
			break;
		default:
			break;
		}
	}

	bool FGyroDwarf::ChooseAttacking()
	{
		Request(NotFacing(Engaged) ? ObjectAction::Turn : GyroDwarfAction::Cannon);
		return true;
	}

	void FGyroCraft::AfterStep()
	{
		ObjectFlags[0] |= Object::NoPush | Object::NearFallStart;
	}

	void FGyroDwarf::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case GyroDwarfAction::Cannon:
			FireCannon();
			break;
		case GyroDwarfAction::Bombs:
			ScatterBombs();
			break;
		default:
			break;
		}
	}

	void FGyroDwarf::FireCannon()
	{
		constexpr uint32 Level = 2;
		const auto& Place = Body.Motion.Position;
		// Its target, or ahead of it on the floor.
		std::array<float, 2> Aim;
		if (Engaged != nullptr)
		{
			Aim = Engaged->Body.Motion.Position;
		}
		else
		{
			Aim[0] = FacingX * Ahead + Place[0];
			Aim[1] = FloorHeightAt({Aim[0], Place[1]});
		}
		Aim[0] = NearerX(Place[0], Aim[0]);
		const float Across = Parameters.Float(Parameter::ShortOf[Elevation()]) * FacingX;
		const float Over = Parameters.Float(Parameter::Above[Elevation()]);
		if (Sequence.Steps()[1] == 1)
		{
			if (PlayToEnd(Level, Firing))
			{
				EndAction(0);
			}
			// Every frame its cannon's mouth is posed, a shell, lobbed past it as far ahead as it keeps short of its
			// target.
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0))
			{
				const float Pace = Parameters.Float(Parameter::ShellPace);
				const std::array<float, 2> Way = LeapSpeedTo(Pace, ShellPull, *Mouth,
					{Place[0] + Across, Over + -ShellLift + Place[1]});
				if (FRefinedShot* Shell = LaunchShot(GyroDwarfShot::Shell, *Mouth, Way))
				{
					Shell->SetStartSpeed(Pace);
					Shell->SetTopSpeed(Pace);
				}
			}
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.Ages()[1] < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::SwoopTime))))
		{
			// Flown toward its place short of its target and above, under the stage's top.
			const FStageCameraLayout* Stage = StageLayout();
			const float Top = Stage != nullptr ? Stage->Bounds.Top + UnderTop : Aim[1] - Over;
			const std::array<float, 2> Off{Aim[0] - Across - Place[0], std::max(Top, Aim[1] - Over) - Place[1]};
			const float Gain = Parameters.Float(Parameter::SwoopGain);
			const float Length = std::sqrt(Off[0] * Off[0] + Off[1] * Off[1]);
			std::array<float, 2> Push{};
			if (Epsilon <= Length)
			{
				const float Scale = Gain / Length;
				Push = {Off[0] * Scale, Off[1] * Scale};
			}
			SetVelocity({Push[0] + VelocityX, Push[1] + Body.Ground.VerticalVelocity});
			// No faster than its most.
			const float Most = Parameters.Float(Parameter::SwoopSpeed);
			const float Speed = std::sqrt(VelocityX * VelocityX
				+ Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
			const float Held = std::min(Most, Speed);
			std::array<float, 2> Way{};
			if (Epsilon <= Speed)
			{
				const float Inverse = 1.0f / Speed;
				Way = {Inverse * VelocityX, Inverse * Body.Ground.VerticalVelocity};
			}
			VelocityX = Held * Way[0];
			Body.Ground.VerticalVelocity = Held * Way[1];
		}
		else
		{
			DampSpeed(0.9f, 0.0f);
		}
		PlayToEnd(Level, Swooping);
		if (SwoopFrames < Sequence.Ages()[1])
		{
			Sequence.SetStep(1, 1);
		}
	}

	void FGyroDwarf::ScatterBombs()
	{
		constexpr uint32 Level = 2;
		switch (Sequence.Steps()[1])
		{
		case 0:
			PlayToEnd(Level, WindingUp);
			if (BombWindUp < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (PlayToEnd(Level, Scattering))
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				const std::array<float, 2> From{FacingX * BombAcross + Body.Motion.Position[0],
					BombHeight + Body.Motion.Position[1]};
				for (const std::array<float, 2>& Way : BombWays)
				{
					std::array<float, 2> Sent{Way[0] * FacingX, Way[1]};
					Sent[0] = Combat::RandomBetween(Random, -BombSpread, BombSpread) + Sent[0];
					Sent[1] = Combat::RandomBetween(Random, -BombSpread, BombSpread) + Sent[1];
					LaunchShot(DwarfShot::Bomb, From, Sent);
				}
			}
			break;
		default:
			break;
		}
	}
}
