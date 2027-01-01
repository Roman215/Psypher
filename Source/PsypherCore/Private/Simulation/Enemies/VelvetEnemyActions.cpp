#include "Simulation/Enemies/VelvetEnemy.h"

#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Enemies/VelvetEnemyParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = VelvetEnemyParameter;

	namespace
	{
		/** Her pose's events: its first, its window, its second window, its strike. */
		constexpr uint32 FirstEvent = 1u << 0, WindowEvent = 1u << 1, SecondWindowEvent = 1u << 2,
			StrikeEvent = 1u << 5;
		/** The second word's bits her chain's swing and her slam raise beside its unstoppable one. */
		constexpr uint32 SwingHold = 1u << 8;
		/** Her pose's swing box (its third corner, in her own space, the way her chain carries her) and the box of her
		 * strike. */
		constexpr uint32 SwingBox = 0x1D, StrikeBox = 1;
		/** The gravities of her moves: her strikes in the air, her upper, her dash strike's start, her chant in the
		 * air, her tornado and her drill's end. */
		constexpr float AirStrikeGravity = std::bit_cast<float>(0x3CAC0831u), UpperGravity = 0.56f,
			DashGravity = 0.07f, AirChantGravity = std::bit_cast<float>(0x3D48B439u), SkillGravity = 0.35f;
		/** What her chants bring her stagger and down gauges to need. */
		constexpr float ChantStagger = 1200.0f, HeldChantStagger = 1600.0f, ChantDown = 400.0f;
	}

	void FVelvetEnemy::ClassAction(uint16 Number)
	{
		using namespace VelvetEnemyAction;
		bool bDone = false;
		// A move with a form on the ground and another in the air chooses it as it begins.
		const auto ByGround = [this]()
		{
			Sequence.SetStep(1, Grounded() ? 1 : 2);
		};
		switch (Number)
		{
		case ChainJump:
			if (Sequence.OnEntry(0, true))
			{
				ChainJumpWait = static_cast<int32>(Parameters.Float(Parameter::ChainJumpInterval));
			}
			bDone = ChainJumpSteps(1);
			break;
		case Strikes:
			switch (Sequence.Steps()[1])
			{
			case 0:
				ByGround();
				return;
			case 1:
				bDone = GroundStrikes(2);
				break;
			case 2:
				AirStrikes(2);
				return;
			default:
				return;
			}
			break;
		case Upper:
			AttackId = 0x6DC;
			bDone = UpperSteps(1);
			break;
		case DashStrike:
			if (Sequence.Steps()[1] == 0)
			{
				ByGround();
				return;
			}
			bDone = DashStrikeSteps(2, Sequence.Steps()[1] == 2);
			break;
		case Slide:
			AttackId = 0x6E1;
			bDone = SlideSteps(1);
			break;
		case HoldChain:
			AttackId = 0x6E2;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x102, 0x103, 0xF9,
				static_cast<int32>(Parameters.Float(Parameter::HoldStart)), -1, false);
			break;
		case ChargedStrike:
			ChargedStrikeSteps(1);
			return;
		case Tornado:
		case DrillChain:
		case FlamePillars:
		{
			const uint16 Step = Sequence.Steps()[1];
			if (Step == 0)
			{
				ByGround();
				return;
			}
			const bool bAir = Step == 2;
			bDone = Number == Tornado ? TornadoSteps(2, bAir)
				: Number == DrillChain ? DrillChainSteps(2, bAir) : FlamePillarSteps(2, bAir);
			break;
		}
		case FlameRoad:
			bDone = FlameRoadSteps(1);
			break;
		case SmallCircleChain:
		case LargeCircleChain:
			bDone = CircleChainSteps(1, Number == LargeCircleChain);
			break;
		case LostArts:
			bDone = LostArtsSteps(1);
			break;
		case GroundChain:
			bDone = GroundChainSteps(1);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FVelvetEnemy::ChainJumpSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// On the ground, her crouch; in the air, near the floor her leap, else her swing at once.
			if (Sequence.OnEntry(Level, true))
			{
				if (!Grounded())
				{
					constexpr float LeapAbove = 150.0f;
					Sequence.SetStep(Level, HeightAboveFloor() <= LeapAbove ? 1 : 2);
					return false;
				}
				SetAnimation(10016);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				const bool bAir = !Grounded();
				VelocityX = Parameters.Float(bAir ? Parameter::AirLeapAcross : Parameter::LeapAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(bAir ? Parameter::AirLeapUp : Parameter::LeapUp);
				SetAnimation(bAir ? 0x35 : 10017);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				return false;
			}
			Sequence.NextStep(Level);
			return false;
		case 2:
			return ChainMoveSteps(Level + 1);
		default:
			return false;
		}
	}

	bool FVelvetEnemy::ChainMoveSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		ObjectFlags[1] |= Object1::RefusesStagger | SwingHold | Object1::Unstoppable;
		AnimationRate = Parameters.Float(Parameter::ChainJumpPace);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x36);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (10 < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// Carried as her pose's swing moves from where it last stood (her speed kept without it), at first only
			// partly; unstoppable, and a guard turns her back, until her pose's second window.
			if (Sequence.OnEntry(Level, true))
			{
				ChainHold = {0.0f, 0.0f};
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			ChainHold[0] = StagePlaces::WrapX(StageLayout(), ChainHold[0]);
			std::array<float, 2> Speed = {VelocityX, Body.Ground.VerticalVelocity};
			if (const std::optional<std::array<float, 2>> Swing = LocalBoxCorner(SwingBox, 3))
			{
				const float Across = StagePlaces::WrapX(StageLayout(), (*Swing)[0]);
				Speed = {(Across - ChainHold[0]) * FacingX, (*Swing)[1] - ChainHold[1]};
				ChainHold = {Across, (*Swing)[1]};
			}
			const float Share = std::min(1.0f,
				static_cast<float>(Sequence.Ages()[Level]) / Parameters.Float(Parameter::ChainSwing));
			VelocityX = Share * Speed[0];
			Body.Ground.VerticalVelocity = Share * Speed[1];
			if (40.0f <= BodySprite.Time && BodySprite.Time <= 70.0f)
			{
				AttackId = 0x6D2;
			}
			if ((BodyEvents.Flags & SecondWindowEvent) != 0)
			{
				Sequence.NextStep(Level);
				return false;
			}
			ObjectFlags[0] |= Object::Repellable;
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::ChainEndAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::ChainEndUp);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::GroundStrikes(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			AttackId = 0x6D3;
			if (AttackSequence(1.0f, 0.0f, 0.0f, Level + 1, 0x5D, 0x5E, -1, -1, -1, true))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			AttackId = 0x6D4;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::SecondSpeed),
				Parameters.Float(Parameter::SecondSlowing), Level + 1, -1, 0x52, -1, -1, -1, true))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			AttackId = 0x6D5;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::ThirdSpeed), Parameters.Float(Parameter::ThirdSlowing),
				Level + 1, -1, 0x53, -1, -1, -1, true))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			AttackId = 0x6D6;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x54, -1, -1, -1, false);
		default:
			return false;
		}
	}

	void FVelvetEnemy::AirStrikes(uint32 Level)
	{
		// Four strikes while aloft, each sent off along her facing; landed, or her last played (stopped), her fall.
		Gravity = AirStrikeGravity;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Grounded())
		{
			Request(ObjectAction::Fall);
			return;
		}
		const uint16 Step = Sequence.Steps()[Level];
		constexpr int32 Poses[] = {0x6C, 0x6D, 0x6E, 0x6F};
		if (3u < Step)
		{
			return;
		}
		if (Step == 0 && Sequence.OnEntry(Level, true))
		{
			Body.Ground.VerticalVelocity = 0.0f;
		}
		AttackId = 0x6D8 + Step;
		const std::size_t Speed = Parameter::AirStrikes + 2u * Step;
		if (!AttackSequence(1.0f, Parameters.Float(Speed), Parameters.Float(Speed + 1), Level + 1, -1, Poses[Step], -1,
			-1, -1, true))
		{
			return;
		}
		if (Step < 3)
		{
			Sequence.NextStep(Level);
			return;
		}
		VelocityX = 0.0f;
		Request(ObjectAction::Fall);
	}

	bool FVelvetEnemy::UpperSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x66);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x67);
			}
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::UpperAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::UpperUp);
			}
			Gravity = UpperGravity;
			ObjectFlags[0] |= Object::OwnMotion;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::DashStrikeSteps(uint32 Level, bool bAir)
	{
		const int32 Form = bAir ? 4 : 0;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Her start, slowing: on to her wait as its window opens, or straight to her strike as it ends.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x88 + Form);
			}
			AttackId = 0x6DD;
			Gravity = DashGravity;
			EaseSpeeds(Parameters.Float(Parameter::DashStartSlowing));
			if (bAir)
			{
				ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			}
			if (CommandWindowOpen())
			{
				Sequence.NextStep(Level);
			}
			else if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ObjectFlags[0] |= Object::OwnMotion;
			Gravity = 0.0f;
			Drag = 0.0f;
			if (AnimationEnded()
				|| static_cast<uint32>(Parameters.Float(Parameter::DashWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::DashStrikeSpeed) * FacingX;
				SetAnimation(0x89 + Form);
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			Gravity = 0.0f;
			Drag = 0.0f;
			AttackId = 0x6DE;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::DashStrikeSlowing));
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation((Grounded() ? 0x8A : 0x8B) + Form);
				VelocityX = Parameters.Float(Parameter::DashEndAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::DashEndUp);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (!Grounded())
			{
				VelocityX = Ease(VelocityX, Parameters.Float(Parameter::DashEndSlowing));
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::SlideSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC);
			}
			if (CommandWindowOpen())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::NoPush;
			return AttackSequence(1.0f, Parameters.Float(Parameter::SlideSpeed),
				Parameters.Float(Parameter::SlideSlowing), Level + 1, -1, 0x76, 0x79, -1, -1, false);
		default:
			return false;
		}
	}

	void FVelvetEnemy::ChargedStrikeSteps(uint32 Level)
	{
		// Charged a while; her strike while its box is posed and its follow-through; then her strikes asked as her
		// last pose's first event comes.
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x75);
			}
			if (static_cast<uint32>(Parameters.Float(Parameter::ChargeFrames)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7C);
			}
			if (LocalBoxCorner(StrikeBox, 0).has_value())
			{
				Sequence.NextStep(Level);
			}
			return;
		case 2:
			AttackId = 0x6DF;
			if (!LocalBoxCorner(StrikeBox, 0).has_value())
			{
				Sequence.NextStep(Level);
			}
			return;
		case 3:
			AttackId = 0x6E0;
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7F);
			}
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Request(VelvetEnemyAction::Strikes);
			}
			return;
		default:
			return;
		}
	}

	void FVelvetEnemy::SkillSpent()
	{
		using namespace VelvetEnemyAction;
		const uint16 Skill = Action();
		int32 Wait = 0;
		if (static_cast<uint32>(Skill - LargeCircleChain) < 3u)
		{
			Wait = static_cast<int32>(Parameters.Float(Parameter::SkillIntervalLong));
		}
		else if (static_cast<uint32>(Skill - Tornado) < 5u)
		{
			Wait = static_cast<int32>(Parameters.Float(Parameter::SkillIntervalShort));
		}
		SkillWait = Wait;
		constexpr std::size_t Costs[] = {Parameter::TornadoCost, Parameter::DrillCost, Parameter::RoadCost,
			Parameter::PillarCost, Parameter::CircleSmallCost, Parameter::CircleLargeCost, Parameter::LostArtsCost,
			Parameter::GroundChainCost};
		const uint32 Index = static_cast<uint32>(Skill - Tornado);
		SpendPhozons(Index < 8u ? static_cast<int32>(Parameters.Float(Costs[Index])) : -1);
	}

	bool FVelvetEnemy::Chant(uint32 Level, bool bAir)
	{
		// Harder to stagger or knock down while she chants.
		StaggerRate = ChantStagger / (StaggerThreshold == 0.0f ? 1.0f : StaggerThreshold);
		DownRate = ChantDown / (DownThreshold == 0.0f ? 1.0f : DownThreshold);
		if (Sequence.OnEntry(Level, true))
		{
			if (bAir)
			{
				Body.Ground.VerticalVelocity = 0.0f;
			}
			else
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			SetAnimation(bAir ? 0xCF : 0xCE);
		}
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		if (bAir)
		{
			ObjectFlags[0] |= Object::OwnMotion;
			Gravity = AirChantGravity;
		}
		if (!AnimationEnded() && (BodyEvents.Flags & WindowEvent) == 0)
		{
			return false;
		}
		SkillSpent();
		return true;
	}

	bool FVelvetEnemy::HeldChant(uint32 Level, uint32 Frames)
	{
		StaggerRate = HeldChantStagger / (StaggerThreshold == 0.0f ? 1.0f : StaggerThreshold);
		DownRate = ChantDown / (DownThreshold == 0.0f ? 1.0f : DownThreshold);
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD0);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD1);
			}
			if (!AnimationEnded() && (BodyEvents.Flags & WindowEvent) == 0)
			{
				return false;
			}
			SkillSpent();
			return true;
		default:
			return false;
		}
	}

	bool FVelvetEnemy::TornadoSteps(uint32 Level, bool bAir)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		if (bAir)
		{
			ObjectFlags[0] |= Object::OwnMotion;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Chant(Level + 1, bAir))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// In the air she rises back along her facing as she casts it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD9 + (bAir ? 1 : 0));
				if (bAir)
				{
					const float Rise = Parameters.Float(Parameter::TornadoRise);
					const float Length = std::sqrt(FacingX * FacingX + 1.0f);
					if (std::numeric_limits<float>::epsilon() <= Length)
					{
						const float Share = Rise / Length;
						VelocityX = FacingX * Share;
						Body.Ground.VerticalVelocity = -Share;
					}
					else
					{
						VelocityX = 0.0f;
						Body.Ground.VerticalVelocity = 0.0f;
					}
				}
			}
			AttackId = 0x6E5;
			if (bAir)
			{
				Gravity = SkillGravity;
			}
			if (AnimationEnded())
			{
				if (bAir && !Grounded())
				{
					Request(ObjectAction::Fall);
					return false;
				}
				return true;
			}
			// Her tornadoes, one either way, as her hand is posed.
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					const int32 Kind = bAir ? VelvetEnemyShot::AirTornado : VelvetEnemyShot::Tornado;
					LaunchShot(Kind, *Hand, {FacingX, 0.0f});
					LaunchShot(Kind + 1, *Hand, {-FacingX, 0.0f});
				}
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FVelvetEnemy::DrillChainSteps(uint32 Level, bool bAir)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		Drag = 0.0f;
		if (bAir)
		{
			ObjectFlags[0] |= Object::OwnMotion;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Chant(Level + 1, bAir))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Her wind-up at half pace, held level.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x146 + (bAir ? 3 : 0));
				Body.Ground.VerticalVelocity = 0.0f;
			}
			Gravity = 0.0f;
			AnimationRate = 0.5f;
			if (18.0f <= BodySprite.Time)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::DrillPreSpeed) * FacingX;
			}
			Gravity = 0.0f;
			if ((bAir ? 26.0f : 28.0f) <= BodySprite.Time)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			// Her drive; once its frames are out, a pause when it struck, else straight to her end.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::DrillSpeed) * FacingX;
			}
			AttackId = 0x6E7;
			Gravity = 0.0f;
			if (static_cast<uint32>(Parameters.Float(Parameter::DrillFrames)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, (Body.Motion.ContactFlags & Contact::Struck) != 0 ? 4 : 5);
			}
			return false;
		case 4:
			AttackId = 0x6E8;
			if (6u <= Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bAir ? (Grounded() ? 0x14A : 0x14B) : (Grounded() ? 0x147 : 0x148));
			}
			EaseSpeeds(Parameters.Float(Parameter::DrillSlowing));
			Gravity = SkillGravity;
			if (!AnimationEnded())
			{
				return false;
			}
			if (bAir && !Grounded())
			{
				Request(ObjectAction::Fall);
				return false;
			}
			return true;
		default:
			return false;
		}
	}

	bool FVelvetEnemy::FlameRoadSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Chant(Level + 1, false))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Her cast, its first frames at half pace; as her hand is posed, a row of flames either way along the
			// ground from under it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xDD);
			}
			AttackId = 0x6E9;
			if (BodySprite.TimeUnlooped <= 12.0f)
			{
				AnimationRate = 0.5f;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					const std::array<float, 2> Start = {(*Hand)[0], Body.Motion.Position[1]};
					const float Apart = Parameters.Float(Parameter::RoadApart);
					const float Step = Parameters.Float(Parameter::RoadStep);
					const int32 Count = static_cast<int32>(Parameters.Float(Parameter::RoadHalf));
					const int32 Every = static_cast<int32>(Parameters.Float(Parameter::RoadEvery));
					LaunchGroundRow(VelvetEnemyShot::FlameRoad, Start, Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
					LaunchGroundRow(VelvetEnemyShot::FlameRoad, Start, -Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
				}
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			AttackId = 0x6E9;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::FlamePillarSteps(uint32 Level, bool bAir)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		if (bAir)
		{
			ObjectFlags[0] |= Object::OwnMotion;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Chant(Level + 1, bAir))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xE3 + (bAir ? 1 : 0));
			}
			AttackId = 0x6EB;
			if (BodySprite.TimeUnlooped <= 9.0f)
			{
				AnimationRate = 0.5f;
			}
			if (bAir)
			{
				Gravity = AirChantGravity;
			}
			if (AnimationEnded())
			{
				Body.Ground.VerticalVelocity = 0.0f;
				if (bAir && !Grounded())
				{
					Request(ObjectAction::Fall);
					return false;
				}
				return true;
			}
			if (!ShotPointPosed())
			{
				return false;
			}
			// As her hand is posed, a pillar on the ground under it; from it, on the ground a row of them ahead, in the
			// air (rising as she casts) rows of them either way. The original asks the air's rows with their measures
			// out of order: the frames between pillars as the distance between them, that distance as the step a floor
			// may lie apart, the step as their scale, and no frames between them; the fix asks them as they mean.
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
			{
				std::array<float, 2> Start = {(*Hand)[0], Body.Motion.Position[1]};
				float Floor = Body.Motion.Position[1];
				if (LaunchGroundShot(VelvetEnemyShot::FlamePillar, Start, {FacingX, 0.0f}, 0, 1.0f, Start[1],
					Parameters.Float(Parameter::PillarBaseStep), &Floor) != nullptr)
				{
					Start[1] = Floor;
					const float Apart = Parameters.Float(Parameter::PillarApart);
					const float Step = Parameters.Float(Parameter::PillarStep);
					if (!bAir)
					{
						LaunchGroundRow(VelvetEnemyShot::FlamePillar, Start, Apart * FacingX, Step, 1.0f, 0.0f,
							static_cast<int32>(Parameters.Float(Parameter::PillarCount)), 0,
							static_cast<int32>(Parameters.Float(Parameter::PillarEvery)), 1);
						return false;
					}
					const float Every = Parameters.Float(Parameter::PillarAirEvery);
					const int32 Count = static_cast<int32>(Parameters.Float(Parameter::PillarAirHalf));
					if (Settings().Balance.VelvetAirPillars == EVelvetAirPillars::AsMeant)
					{
						const int32 Frames = static_cast<int32>(Every);
						LaunchGroundRow(VelvetEnemyShot::FlamePillar, Start, Apart, Step, 1.0f, 0.0f, Count, 0, Frames,
							1);
						LaunchGroundRow(VelvetEnemyShot::FlamePillar, Start, -Apart, Step, 1.0f, 0.0f, Count, 0, Frames,
							1);
					}
					else
					{
						LaunchGroundRow(VelvetEnemyShot::FlamePillar, Start, Every, Apart, Step, 0.0f, Count, 0, 0, 1);
						LaunchGroundRow(VelvetEnemyShot::FlamePillar, Start, -Every, Apart, Step, 0.0f, Count, 0, 0, 1);
					}
				}
			}
			if (bAir)
			{
				const float Rise = Parameters.Float(Parameter::PillarAirRise);
				VelocityX = Rise * 0.0f;
				Body.Ground.VerticalVelocity = -Rise;
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FVelvetEnemy::CircleChainSteps(uint32 Level, bool bLarge)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const bool bChanted = bLarge
				? HeldChant(Level + 1, static_cast<uint32>(Parameters.Float(Parameter::CircleLargeChant)))
				: Chant(Level + 1, false);
			if (bChanted)
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bLarge ? 0x142 : 0x140);
			}
			AttackId = 0x6ED;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::LostArtsSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xE6);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Her chant's loop held its frames, without the chants' harder gauges.
			if (static_cast<uint32>(Parameters.Float(Parameter::LostArtsChant)) < Sequence.Ages()[Level])
			{
				SkillSpent();
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xE7);
			}
			if (AnimationEnded())
			{
				return true;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					LaunchShot(VelvetEnemyShot::LostArts, *Hand, {FacingX, 0.0f});
				}
			}
			return false;
		default:
			return false;
		}
	}

	bool FVelvetEnemy::GroundChainSteps(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (HeldChant(Level + 1, static_cast<uint32>(Parameters.Float(Parameter::GroundChainChant))))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x14C);
			}
			AttackId = 0x6EF;
			if (46.0f < BodySprite.Time)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			// Rows of chains either way along the ground from a little ahead of her, while they last.
			if (Sequence.OnEntry(Level, true))
			{
				constexpr float Ahead = 80.0f;
				const std::array<float, 2> Start = {Body.Motion.Position[0] + FacingX * Ahead, Body.Motion.Position[1]};
				const float Apart = Parameters.Float(Parameter::GroundChainApart);
				const float Step = Parameters.Float(Parameter::GroundChainStep);
				const int32 Count = static_cast<int32>(Parameters.Float(Parameter::GroundChainHalf));
				const int32 Every = static_cast<int32>(Parameters.Float(Parameter::GroundChainEvery));
				LaunchGroundRow(VelvetEnemyShot::GroundChain, Start, Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
				LaunchGroundRow(VelvetEnemyShot::GroundChain, Start, -Apart, Step, 1.0f, 0.0f, Count, 0, Every, 1);
			}
			if (static_cast<uint32>(Parameters.Float(Parameter::GroundChainFrames)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x14D);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FVelvetEnemy::HoldStep(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Anchored | Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Her cast's pose played out first, unless the hold began from another.
			if ((Sequence.OnEntry(Level, true) && (BodySprite.Animation | 2) != 0x103) || AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// One slam (three in five), else a run of them.
			constexpr uint32 OneSlam = 60;
			Sequence.SetStep(Level, Random.Next() % 100u < OneSlam ? 2 : 3);
			return false;
		}
		case 2:
			if (HoldSlam(Level + 1, nullptr))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 3:
		{
			// Each slam's burst begins the next, up to her count of them.
			const int32 Slams = static_cast<int32>(Parameters.Float(Parameter::HoldStrikes));
			bool bSlammed = false;
			const bool bPlayed = HoldSlam(Level + 2, &bSlammed);
			if (bSlammed || bPlayed)
			{
				if (Slams - 1 <= static_cast<int32>(Sequence.Steps()[Level + 1]))
				{
					Sequence.SetStep(Level, 4);
				}
				else
				{
					Sequence.NextStep(Level + 1);
				}
			}
			return false;
		}
		case 4:
			// The camera let go and the body flung down; her pose played out.
			if (Sequence.OnEntry(Level, true))
			{
				if (FocusTask && Objects != nullptr)
				{
					Objects->EndFocusTask(*FocusTask);
				}
				FocusTask.reset();
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, 5));
			}
			return PlayToEnd(Level, 0xFE);
		default:
			return false;
		}
	}

	bool FVelvetEnemy::HoldSlam(uint32 Level, bool* bSlammed)
	{
		ObjectFlags[1] |= SwingHold | Object1::Unstoppable;
		const float Pace = Parameters.Float(Parameter::HoldPace);
		AnimationRate = Pace;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// The camera brought to her (a player held), she turns about and swings the body over her, her chain
			// shown; as her window comes, the stage stops a moment and shakes, and a burst rises from the ground under
			// the body.
			FRefinedObject* Held = HeldBody();
			if (Sequence.OnEntry(Level, true))
			{
				if (Held != nullptr && Held->IsPlayer() && Objects != nullptr)
				{
					constexpr float Behind = -140.0f;
					constexpr int32 MoveFrames = 40;
					FocusTask = Objects->RequestActionFocus(*this, {FacingX * Behind, 0.0f}, -1.0f, Action(),
						MoveFrames, false);
				}
				FacingX = -FacingX;
				SetAnimation(0xFC);
				LaunchShot(VelvetEnemyShot::HeldChain, Body.Motion.Position, {FacingX, 0.0f});
			}
			if ((BodyEvents.Flags & WindowEvent) != 0)
			{
				if (Held != nullptr && Objects != nullptr)
				{
					Objects->RequestHitStop(static_cast<int32>(Parameters.Float(Parameter::HoldPause)));
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
					constexpr float BurstStep = 60.0f;
					LaunchGroundShot(VelvetEnemyShot::SlamBurst, Held->DamageCentre(), {FacingX, 0.0f}, 0, 1.0f,
						Body.Motion.Position[1], BurstStep);
					constexpr int32 Dust = 3;
					Held->RaiseFloorEffect(Dust, 0.0f);
				}
			}
			else if (!AnimationEnded())
			{
				return false;
			}
			Sequence.NextStep(Level);
			return false;
		}
		case 1:
			if (bSlammed != nullptr)
			{
				*bSlammed = true;
			}
			return AnimationEnded() || (BodyEvents.Flags & WindowEvent) != 0;
		default:
			return false;
		}
	}

	bool FVelvetEnemy::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Sequence.SetStep(Level, Grounded() ? 1 : 2);
			return false;
		case 1:
			AttackId = 0x6D7;
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x5A, 0x5B, -1, -1, -1, false);
		case 2:
		{
			ObjectFlags[0] |= Object::OwnMotion;
			Gravity = 0.0f;
			AttackId = 0x6DB;
			constexpr std::size_t LastAirStrike = Parameter::AirStrikes + 6;
			if (AttackSequence(1.0f, Parameters.Float(LastAirStrike), Parameters.Float(LastAirStrike + 1), Level + 1, 0x71,
				0x72, -1, -1, -1, true))
			{
				VelocityX = 0.0f;
				Request(ObjectAction::Fall);
			}
			return false;
		}
		default:
			return false;
		}
	}
}
