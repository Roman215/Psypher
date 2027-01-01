#include "Simulation/Enemies/Geist.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GEIST.*: its hop back, its punch, its acid, its breath, its warps, its ranges and heights, its acid into the
		 * air. */
		namespace Parameter
		{
			constexpr std::size_t BackstepSpeedX = 0xCE7, BackstepSpeedY = 0xCE8;
			constexpr std::size_t PunchRate = 0xCE9, PunchBackSpeed = 0xCEA, PunchDecel = 0xCEB;
			constexpr std::size_t AcidStart = 0xCEC, AcidGravity = 0xCED;
			constexpr std::size_t BreathStart = 0xCEE, BreathTime = 0xCEF, BreathInterval = 0xCF0;
			constexpr std::size_t WarpOutRate = 0xCF1, WarpOutHide = 0xCF2, WarpInWait = 0xCF3;
			constexpr std::size_t RangeNearest = 0xCF4, RangeShort = 0xCF5, RangeMiddle = 0xCF6, RangeLong = 0xCF7;
			constexpr std::size_t FarHeight = 0xCF8;
			constexpr std::size_t AirAcidAngle = 0xCFA, AirAcidSpread = 0xCFB, AirAcidSpeed = 0xCFC, AirAcidGravity = 0xCFD;
		}

		/** Its attacks: the punch, the sinking out, the rising again. */
		constexpr int32 PunchAttack = 0x206, WarpOutAttack = 0x207, WarpInAttack = 0x208;
		/** The box its pose carries at its hand, where its acid leaves from. */
		constexpr uint32 HandBox = 3;

		/** Its animations by request (-1: none). */
		constexpr int32 Poses[][2] = {
			{10000, 0}, {10001, 0x2B}, {10002, 5}, {10003, 4}, {10004, 6}, {10005, 7}, {10006, 8}, {10021, 0x2F},
			{10022, 0x30}, {10024, 0x31}, {10025, 0x32}, {10026, 0x33}, {10028, 0x34}, {10029, 0x36}, {10030, 0x35},
			{10050, 0x29}, {10058, 0x39}, {10059, 0x3A}, {10060, 0x3B}, {10061, 0x29}, {10062, 1}, {10063, 0x37},
			{20006, 0xA}, {20007, 0xB}, {20008, 0xB}, {20009, 0xC},
		};

		/** A parameter's frames, as the game takes a float's whole part for a count. */
		uint32 FramesOf(float Value)
		{
			return static_cast<uint32>(static_cast<int64>(Value));
		}
	}

	FGeist::FGeist(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FGeist::MapAnimation(int32 Request)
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

	std::array<float, 4> FGeist::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	std::array<float, 2> FGeist::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::BackstepSpeedX), -Parameters.Float(Parameter::BackstepSpeedY)};
	}

	bool FGeist::DeathSequence(uint32 Level)
	{
		// Its shadow goes while it dies.
		ObjectFlags[2] |= ObjectFlags::Object2::ShadowFades;
		return FRefinedEnemy::DeathSequence(Level);
	}

	void FGeist::ActionChanging(uint16 Next)
	{
		// Knocked down, a burst of its own where it stands, unscaled.
		if (Next == ObjectAction::Down)
		{
			if (FStageEffect* Burst = RaiseOwnEffect(0x2E))
			{
				Burst->Place = Body.Motion.Position;
				Burst->Scale = {1.0f, 1.0f};
			}
		}
	}

	void FGeist::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case GeistShot::Breath:
			// A puff of poison of the common effects, falling slowly.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = 0x74;
			Look.Poses[3] = 0x75;
			Look.Gravity = 0.07f;
			return;
		case GeistShot::AirAcid:
		case GeistShot::Acid:
		{
			// Its acid flies and splashes in its own body.
			const int32 First = Kind == GeistShot::Acid ? 0x1A : 0x1D;
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = First;
			Look.Poses[4] = First + 1;
			Look.Poses[5] = First + 1;
			Look.Poses[7] = First + 2;
			Look.Gravity = Parameters.Float(Parameter::AcidGravity);
			return;
		}
		default:
			return;
		}
	}

	int32 FGeist::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (Short <= Of.Gap)
			{
				Choices.Add(ObjectAction::Turn, 0x9999);
				Choices.Add(ObjectAction::Walk, 0x6666);
			}
			else
			{
				Choices.Add(ObjectAction::Turn, 0xCCCC);
				Choices.Add(GeistAction::WarpOut, 0x3333);
			}
		}
		else if (Long <= Of.Gap)
		{
			Choices.Add(ObjectAction::Walk, 0xB332);
			Choices.Add(GeistAction::WarpOut, 0x4CCC);
		}
		else if (Middle <= Of.Gap)
		{
			// Its acid goes up into the air at a target far above or below it.
			const bool bFar = Parameters.Float(Parameter::FarHeight) <= Of.Height;
			Choices.Add(bFar ? GeistAction::AirAcid : GeistAction::Acid, 0xE665);
			Choices.Add(GeistAction::WarpOut, 0x1999);
		}
		else if (Short <= Of.Gap)
		{
			Choices.Add(GeistAction::Breath, 0x6666);
			Choices.Add(EnemyAction::HopBack, 0x7FFF);
			Choices.Add(GeistAction::WarpOut, 0x1999);
		}
		else
		{
			Choices.Add(GeistAction::Punch, 0xB332);
			Choices.Add(GeistAction::Breath, 0x3333);
			Choices.Add(GeistAction::WarpOut, 0x1999);
		}
		return Choices.Pick(Random);
	}

	bool FGeist::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		if (Chosen == ObjectAction::Walk)
		{
			// In to the band of its ranges below the gap: none within its short range, else its short, middle or long.
			const auto Bounds = Ranges();
			const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
			float Distance = 0.0f;
			if (Short < Measure.Gap)
			{
				Distance = Measure.Gap <= Middle ? Short : (Measure.Gap <= Long ? Middle : Long);
			}
			return OrderWalk(Distance, *Target, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FGeist::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case GeistAction::Punch:
			AttackId = PunchAttack;
			if (AttackSequence(Parameters.Float(Parameter::PunchRate), -Parameters.Float(Parameter::PunchBackSpeed),
					Parameters.Float(Parameter::PunchDecel), Level, 0xE, 0xF, 0x10, -1, -1, false))
			{
				EndAction(0);
			}
			return;
		case GeistAction::Acid:
			SpitAcid(false);
			return;
		case GeistAction::AirAcid:
			SpitAcid(true);
			return;
		case GeistAction::Breath:
			Breathe();
			return;
		case GeistAction::WarpOut:
			// Weightless, held against the force zones and on the floor it found as it sinks.
			ObjectFlags[1] |= Object1::Weightless | Object1::Anchored;
			ObjectFlags[0] |= Object::OwnMotion | Object::KeepsToFloor;
			AttackId = WarpOutAttack;
			if (SinkOut(Level, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::WarpOutHide)))))
			{
				Request(GeistAction::WarpIn);
			}
			return;
		case GeistAction::WarpIn:
			WarpIn();
			return;
		default:
			return;
		}
	}

	void FGeist::SpitAcid(bool bIntoTheAir)
	{
		constexpr uint32 Level = 1;
		const int32 WindUpFrames = static_cast<int32>(Parameters.Float(Parameter::AcidStart));
		const bool bDone = bIntoTheAir
			? AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x17, 0x18, 0x19, WindUpFrames, -1, false)
			: AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x13, 0x14, 0x15, WindUpFrames, -1, false);
		if (bDone)
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		if (!bIntoTheAir)
		{
			// Ahead and up the way it faces, at its kind's speed.
			LaunchShot(GeistShot::Acid, *Hand, {FacingX, -1.0f}, 0);
			return;
		}
		// Steeply up the way it faces, at an angle within a spread, at its own speed and gravity.
		const float Spread = Parameters.Float(Parameter::AirAcidSpread);
		const float Degrees = Combat::RandomBetween(Random, -Spread, Spread) + Parameters.Float(Parameter::AirAcidAngle);
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
		if (FRefinedShot* Spat = LaunchShot(GeistShot::AirAcid, *Hand, {FacingX * Way[0], -Way[1]}, 0))
		{
			const float Speed = Parameters.Float(Parameter::AirAcidSpeed);
			Spat->SetTopSpeed(Speed);
			Spat->SetStartSpeed(Speed);
			Spat->SetLookGravity(Parameters.Float(Parameter::AirAcidGravity));
		}
	}

	void FGeist::Breathe()
	{
		constexpr uint32 Level = 1, PoseLevel = 2;
		constexpr int32 Mist = 0x73;
		// Its mouth: ahead of its place the way it faces, above it.
		constexpr float MouthAcross = 23.0f, MouthUp = -120.0f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(PoseLevel, 0x21))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x22);
				// The breath gathering at its mouth for its start time.
				if (FStageEffect* Gathering = RaiseCommonEffect(Mist))
				{
					Gathering->Attach(*this, true, Action());
					Gathering->Offset = {FacingX * MouthAcross, MouthUp};
					Gathering->PlayFrames = static_cast<int32>(Parameters.Float(Parameter::BreathStart));
				}
			}
			if (FramesOf(Parameters.Float(Parameter::BreathStart)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
		{
			// The poison loosed from its mouth every so often, for its time.
			const uint32 Age = Sequence.Ages()[Level];
			if (Age % static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BreathInterval))) == 0)
			{
				const auto& Place = Body.Motion.Position;
				LaunchShot(GeistShot::Breath, {Place[0] + FacingX * MouthAcross, Place[1] + MouthUp}, {FacingX, 0.0f}, 0);
			}
			if (FramesOf(Parameters.Float(Parameter::BreathTime)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return;
		}
		case 3:
			if (PlayToEnd(PoseLevel, 0x23))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FGeist::SinkOut(uint32 Level, uint32 Frames)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (AttackSequence(Parameters.Float(Parameter::WarpOutRate), 0.0f, 0.5f, Level + 1, 0x26, 0x27, 0x28, -1, -1,
					false))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::Sixteen | Object::OutOfSight;
			ObjectFlags[2] |= Object2::Hidden;
			return Frames < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FGeist::RiseAgain(uint32 Level, uint32 Frames)
	{
		constexpr int32 Puff = 3;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				Body.Motion.Position[1] = Body.Ground.Contact.Position[1];
			}
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
			ObjectFlags[2] |= Object2::Hidden;
			const uint32 Age = Sequence.Ages()[Level];
			if (Age % 10u == 0)
			{
				const float Width = ScaledWidth();
				RaiseFloorEffect(Puff, Combat::RandomBetween(Random, -Width, Width));
			}
			if (Frames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Up beside a live target, it rises facing it.
				if (Engaged != nullptr && Engaged->CanBeTargeted() && NotFacing(Engaged))
				{
					FacingX = -FacingX;
				}
				SetAnimation(0x38);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FGeist::WarpIn()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless | Object1::Anchored;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.OnEntry(0, true))
		{
			// Where a live target stands (most often somewhere within its middle range of it, the nearer way round);
			// without one, where it sank.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				float X = Engaged->Body.Motion.Position[0];
				There[1] = Engaged->Body.Motion.Position[1];
				if (Random.Next() % 100u < 60u)
				{
					const float Middle = Ranges()[2];
					X += Combat::RandomBetween(Random, -Middle, Middle);
				}
				There[0] = NearerX(Body.Motion.Position[0], X);
			}
			Body.Motion.Position = There;
		}
		AttackId = WarpInAttack;
		if (RiseAgain(Level, static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::WarpInWait)))))
		{
			EndAction(0);
		}
	}
}
