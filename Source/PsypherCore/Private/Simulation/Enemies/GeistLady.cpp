#include "Simulation/Enemies/GeistLady.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GEISTLADY.*: her idle, her closeness's rest, her height, her paces shielded and not, her fading, her slash,
		 * her shots, her ranges, her idle's drift. */
		namespace Parameter
		{
			constexpr std::size_t IdleTime = 0xCFE, NearInterval = 0xCFF, DefaultHeight = 0xD00;
			constexpr std::size_t MoveSpeed = 0xD01, MoveAccel = 0xD02, MoveDecel = 0xD03;
			constexpr std::size_t BareMoveSpeed = 0xD04, BareMoveAccel = 0xD05, BareMoveDecel = 0xD06;
			constexpr std::size_t WarpOutHide = 0xD07, SlashTime = 0xD08, SlashSpeed = 0xD09, SlashRest = 0xD0A;
			constexpr std::size_t SoulScale = 0xD0B, SoulTurn = 0xD0C, ShotSpread = 0xD0D, HeartTurn = 0xD0E;
			constexpr std::size_t HeartScale = 0xD0F, BulletSpeed = 0xD10;
			constexpr std::size_t RangeNearest = 0xD11, RangeShort = 0xD12, RangeMiddle = 0xD13, RangeLong = 0xD14;
			constexpr std::size_t IdleKeep = 0xD17;
		}

		/** Her slash's attack. */
		constexpr int32 SlashAttack = 0x20C;
		/** How close across her target stops her idle or walk. */
		constexpr float NearAcross = 200.0f;
		/** The boxes her heart's flash and the heart itself leave from. */
		constexpr uint32 HandBox = 14;

		/** Her animations by request, shielded and not (-1: none). */
		constexpr int32 Poses[][3] = {
			{10000, 0x43, 0x54}, {10001, -1, 0x63}, {10002, 0x45, 0x56}, {10003, 0x44, 0x55}, {10004, 0x46, 0x57},
			{10005, 0x47, 0x58}, {10007, 0x49, 0x5A}, {10008, 0x48, 0x59}, {10009, 0x4A, 0x5B}, {10010, 0x4B, 0x5C},
			{10021, -1, 0x66}, {10022, -1, 0x67}, {10024, -1, 0x68}, {10025, -1, 0x69}, {10026, -1, 0x6A},
			{10028, -1, 0x6A}, {10030, -1, 0x6E}, {10050, -1, 0x61}, {10058, -1, 0x6F}, {10059, -1, 0x70},
			{10060, -1, 0x71}, {10061, -1, 0x61}, {10062, 0x4C, 0x5D}, {10063, 0x3F, -1}, {20010, 0x53, 0x53},
			{20011, 0x52, 0x52},
		};

		uint32 FramesOf(float Value)
		{
			return static_cast<uint32>(static_cast<int32>(Value));
		}
	}

	FGeistLady::FGeistLady(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FShieldedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: her height within a spread of none.
		Height = Parameters.Float(Parameter::DefaultHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FGeistLady::MapAnimation(int32 Request)
	{
		const bool bShielded = ShieldRaised();
		for (const auto& [Number, Shielded, Bare] : Poses)
		{
			if (Number == Request)
			{
				return bShielded ? Shielded : Bare;
			}
		}
		return -1;
	}

	std::array<float, 4> FGeistLady::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FGeistLady::WalkSpeeds() const
	{
		if (ShieldRaised())
		{
			return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAccel),
				Parameters.Float(Parameter::MoveDecel)};
		}
		return {Parameters.Float(Parameter::BareMoveSpeed), Parameters.Float(Parameter::BareMoveAccel),
			Parameters.Float(Parameter::BareMoveDecel)};
	}

	int32 FGeistLady::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleTime));
	}

	void FGeistLady::Idle()
	{
		// She drifts to a stop as she idles.
		IdleAction();
		DampSpeed(Parameters.Float(Parameter::IdleKeep), 0.0f);
	}

	void FGeistLady::ClassBeforeStep()
	{
		const uint16 Number = Action();
		// Idling or walking within reach of her target (shielded, or her closeness's rest over), she stops to choose.
		if ((ShieldRaised() || NearRest == 0) && (Number == ObjectAction::Idle || Number == ObjectAction::Walk)
			&& Engaged != nullptr && DistanceAcrossTo(Engaged->Body.Motion.Position[0]) <= NearAcross)
		{
			NearRest = static_cast<int32>(Parameters.Float(Parameter::NearInterval));
			EndAction(0);
		}
		// Her rests run but while she flinches, lies down or slashes.
		if (Number != ObjectAction::Flinch && Number != ObjectAction::Down && Number != GeistLadyAction::Slash)
		{
			if (0 < SlashRest)
			{
				--SlashRest;
			}
			if (0 < NearRest)
			{
				--NearRest;
			}
		}
		FShieldedEnemy::ClassBeforeStep();
	}

	bool FGeistLady::DeathSequence(uint32 Level)
	{
		// Her shadow goes while she dies.
		ObjectFlags[2] |= ObjectFlags::Object2::ShadowFades;
		return FShieldedEnemy::DeathSequence(Level);
	}

	void FGeistLady::ActionChanging(uint16 Next)
	{
		// Knocked down, a burst of her own where she stands, unscaled.
		if (Next == ObjectAction::Down)
		{
			if (FStageEffect* Burst = RaiseOwnEffect(0x65))
			{
				Burst->Place = Body.Motion.Position;
				Burst->Scale = {1.0f, 1.0f};
			}
		}
	}

	void FGeistLady::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == GeistLadyShot::SoulBullet || Kind == GeistLadyShot::TurnedSoulBullet)
		{
			DressSoulBullet(Look);
			// Hers homes on her target; turned back on her, it flies straight as another kind.
			if (Kind == GeistLadyShot::SoulBullet)
			{
				Look.Homing.Target = Engaged;
				Look.Homing.Turn = Parameters.Float(Parameter::SoulTurn);
				Look.ReflectKind = GeistLadyShot::TurnedSoulBullet;
			}
			const float Scale = Parameters.Float(Parameter::SoulScale);
			Look.Scale = {Scale, Scale};
			return;
		}
		if (Kind != GeistLadyShot::Heart)
		{
			return;
		}
		// A heart of the common effects, homing on her target, at its own scale.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0xA2;
		Look.Poses[4] = 0xA3;
		Look.Poses[6] = 0xA3;
		Look.Poses[7] = 0xA3;
		Look.Homing.Target = Engaged;
		Look.Homing.Turn = Parameters.Float(Parameter::HeartTurn);
		const float Scale = Parameters.Float(Parameter::HeartScale);
		Look.Scale = {Scale, Scale};
	}

	void FGeistLady::DressSoulBullet(FShotLook& Look)
	{
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x7A;
		Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
		Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
		Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
	}

	void FGeistLady::ScriptedList(int32 Index)
	{
		constexpr uint32 Level = 1;
		switch (Index)
		{
		case 0:
		{
			// Shielded, three soul bullets one after another; bare, none.
			constexpr FScriptedCommand Bullet{GeistLadyAction::SoulBullet, false};
			if (ShieldRaised() && RunCommands(Level, {Bullet, Bullet, Bullet}) != 1)
			{
				return;
			}
			EndScriptedList();
			return;
		}
		case 1:
		{
			// Bare, in to her short range and a slash; shielded, nothing.
			constexpr uint16 ToShort = EnemyAction::ToNearest + 1;
			if (!ShieldRaised()
				&& RunCommands(Level, {{ToShort, false}, {GeistLadyAction::Slash, false}}) != 1)
			{
				return;
			}
			EndScriptedList();
			return;
		}
		default:
			return;
		}
	}

	std::array<float, 2> FGeistLady::PlaceNearerTheView(const FRefinedObject& Of) const
	{
		const auto& Place = Of.Body.Motion.Position;
		return {Objects != nullptr ? Objects->NearerTheView(Place[0]) : Place[0], Place[1]};
	}

	bool FGeistLady::GetUpStep(uint32 Level)
	{
		constexpr uint32 RiseBox = 5;
		if (Sequence.OnEntry(Level, true))
		{
			// One of three ways of getting up, by a draw.
			Combat::FWeightedChoices Rises;
			Rises.Add(0x6B, 0x4CCC);
			Rises.Add(0x6C, 0x6666);
			Rises.Add(0x6D, 0x4CCC);
			SetAnimation(Rises.Pick(Random));
		}
		if (!AnimationEnded())
		{
			return false;
		}
		// Risen, she stands where her pose's box leaves her.
		if (const std::optional<std::array<float, 2>> Risen = BoxCorner(RiseBox, 0))
		{
			Body.Motion.Position = *Risen;
		}
		return true;
	}

	int32 FGeistLady::ChooseShielded(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Long = Bounds[3];
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			Choices.Add(ObjectAction::Turn, 0x6666);
			Choices.Add(ObjectAction::Walk, 0x4CCC);
			Choices.Add(GeistLadyAction::WarpOut, 0x4CCC);
		}
		else if (Of.Gap < Short)
		{
			Choices.Add(EnemyAction::LowerShield, 0x4CCC);
			Choices.Add(GeistLadyAction::WarpOut, 0x1999);
		}
		else if (Long <= Of.Gap)
		{
			Choices.Add(GeistLadyAction::FirstList, 0x7FFF);
			Choices.Add(ObjectAction::Walk, 0x7FFF);
			Choices.Add(GeistLadyAction::WarpOut, 0x7FFF);
			Choices.Add(GeistLadyAction::HeartShot, 0x7FFF);
		}
		else
		{
			Choices.Add(GeistLadyAction::FirstList, 0x7FFF);
			Choices.Add(ObjectAction::Walk, 0x3333);
			Choices.Add(GeistLadyAction::WarpOut, 0x1999);
			Choices.Add(GeistLadyAction::HeartShot, 0x3333);
		}
		return Choices.Pick(Random);
	}

	int32 FGeistLady::ChooseUnshielded(const FTargetMeasure& Of)
	{
		constexpr uint16 ToMiddle = EnemyAction::ToNearest + 2;
		const float Short = Ranges()[1];
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (Of.Gap < Short)
			{
				Choices.Add(GeistLadyAction::Slash, 0x1999);
				Choices.Add(ObjectAction::Turn, 0x9999);
				Choices.Add(EnemyAction::ToLong, 0x6666);
				Choices.Add(EnemyAction::RaiseShield, 0x9999);
			}
			else if (ShieldMayRise())
			{
				Choices.Add(ObjectAction::Turn, 0x6666);
				Choices.Add(ObjectAction::Walk, 0x6666);
				Choices.Add(EnemyAction::RaiseShield, 0x3333);
			}
			else
			{
				Choices.Add(ObjectAction::Turn, 0x7FFF);
				Choices.Add(ObjectAction::Walk, 0x7FFF);
			}
			return Choices.Pick(Random);
		}
		// Close ahead she slashes, unless a slash is still resting.
		if (Of.Gap < Short && SlashRest == 0)
		{
			return GeistLadyAction::Slash;
		}
		Choices.Add(GeistLadyAction::Slash, 0x1999);
		Choices.Add(GeistLadyAction::SecondList, 0x3333);
		Choices.Add(ToMiddle, 0x4CCC);
		Choices.Add(EnemyAction::RaiseShield, 0x4CCC);
		// While a slash rests she keeps to her middle range: the slash, her closing in to slash and her shield are taken
		// out.
		if (SlashRest != 0)
		{
			Choices.Remove(GeistLadyAction::Slash);
			Choices.Remove(GeistLadyAction::SecondList);
			Choices.Remove(EnemyAction::RaiseShield);
		}
		if (!ShieldMayRise())
		{
			Choices.Remove(EnemyAction::RaiseShield);
		}
		return Choices.Pick(Random);
	}

	bool FGeistLady::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const bool bShielded = ShieldRaised();
		const int32 Chosen = bShielded ? ChooseShielded(Measure) : ChooseUnshielded(Measure);
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen == ObjectAction::Walk)
		{
			// Shielded she walks to her middle range from her target; without it, right up to it.
			return OrderWalk(bShielded ? Ranges()[2] : 0.0f, *Target, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FGeistLady::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case GeistLadyAction::WarpOut:
			WarpOut();
			return;
		case GeistLadyAction::WarpIn:
			WarpIn();
			return;
		case GeistLadyAction::Slash:
			if (Slash())
			{
				SlashRest = static_cast<int32>(Parameters.Float(Parameter::SlashRest));
				EndAction(0);
			}
			return;
		case GeistLadyAction::SoulBullet:
			SoulBullet();
			return;
		case GeistLadyAction::HeartShot:
			HeartShot();
			return;
		default:
			return;
		}
	}

	void FGeistLady::WarpOut()
	{
		ObjectFlags[2] |= Object2::Gaugeless;
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x40))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			ObjectFlags[2] |= Object2::Hidden;
			if (FramesOf(Parameters.Float(Parameter::WarpOutHide)) < Sequence.Ages()[Level])
			{
				Request(GeistLadyAction::WarpIn);
			}
			return;
		default:
			return;
		}
	}

	void FGeistLady::WarpIn()
	{
		ObjectFlags[2] |= Object2::Gaugeless;
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			// Behind her target (half the time), else a draw between her middle and long ranges to either side of it;
			// a draw of her height above the floor there. Without a target, where she is.
			std::array<float, 2> There = Body.Motion.Position;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const auto& Theirs = Engaged->Body.Motion.Position;
				float Offset = 0.0f;
				if (Random.Next() % 100u < 50u)
				{
					Offset = Engaged->Facing() * -100.0f;
				}
				else
				{
					const auto Bounds = Ranges();
					Offset = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
					if (Random.Next() % 100u < 50u)
					{
						Offset = -Offset;
					}
				}
				There[0] = NearerX(Body.Motion.Position[0], Theirs[0] + Offset);
				There[1] = FloorHeightAt({There[0], Theirs[1]}) - Combat::RandomBetween(Random, 0.0f, Height);
			}
			Body.Motion.Position = There;
			if (Engaged != nullptr && Engaged->CanBeTargeted() && NotFacing(Engaged))
			{
				FacingX = -FacingX;
			}
		}
		if (PlayToEnd(Level, 0x41))
		{
			EndAction(0);
		}
	}

	bool FGeistLady::Slash()
	{
		constexpr uint32 Level = 1;
		AttackId = SlashAttack;
		ObjectFlags[1] |= Object1::Weightless;
		// Drawn toward her target's place at her slash's speed, a tenth of the way a frame.
		const float Pace = Parameters.Float(Parameter::SlashSpeed);
		std::array<float, 2> Toward{0.0f, 0.0f};
		if (Engaged != nullptr)
		{
			const auto Theirs = PlaceNearerTheView(*Engaged);
			const auto Own = PlaceNearerTheView(*this);
			const float Across = Theirs[0] - Own[0], Down = Theirs[1] - Own[1];
			const float Length = std::sqrt(Across * Across + Down * Down);
			if (1.1920929e-07f <= Length)
			{
				const float Inverse = 1.0f / Length;
				Toward = {Pace * (Across * Inverse), Pace * (Down * Inverse)};
			}
		}
		SetVelocity({Toward[0] * 0.1f + VelocityX * 0.9f, Toward[1] * 0.1f + Body.Ground.VerticalVelocity * 0.9f});
		return AttackSequence(1.0f, 0.0f, 0.0f, Level, 0x5E, 0x5F, 0x60, 0,
			static_cast<int32>(Parameters.Float(Parameter::SlashTime)), false);
	}

	void FGeistLady::SoulBullet()
	{
		if (Sequence.OnEntry(0, true))
		{
			// Loosed from her centre the way she faces. A spread is drawn for it and never used.
			const float Spread = Parameters.Float(Parameter::ShotSpread);
			Combat::RandomBetween(Random, -Spread, Spread);
			LaunchShot(GeistLadyShot::SoulBullet, DamageCentre(), {FacingX, 0.0f}, 0);
		}
		// Drawn back away from her target, a tenth of the way a frame.
		const float Pace = Parameters.Float(Parameter::BulletSpeed);
		std::array<float, 2> Away{0.0f, 0.0f};
		if (Engaged != nullptr)
		{
			const auto Theirs = PlaceNearerTheView(*Engaged);
			const auto Own = PlaceNearerTheView(*this);
			const float Across = Theirs[0] - Own[0], Down = Theirs[1] - Own[1];
			const float Length = std::sqrt(Across * Across + Down * Down);
			if (1.1920929e-07f <= Length)
			{
				const float Inverse = 1.0f / Length;
				Away = {(Across * Inverse) * -Pace, (Down * Inverse) * -Pace};
			}
		}
		SetVelocity({Away[0] * 0.1f + VelocityX * 0.9f, Away[1] * 0.1f + Body.Ground.VerticalVelocity * 0.9f});
		constexpr uint32 Frames = 60;
		if (Frames < Sequence.Ages()[0])
		{
			EndAction(0);
		}
	}

	void FGeistLady::HeartShot()
	{
		constexpr uint32 Level = 1;
		constexpr int32 Flash = 0xA1;
		if (AttackSequence(1.0f, 0.0f, 0.0f, Level, 0x4E, 0x4F, 0x50, 120, -1, false))
		{
			EndAction(0);
		}
		// As her pose raises her hand's box, a flash held at it.
		if ((ContactHistory & Contact::Ten) == 0 && (Body.Motion.ContactFlags & Contact::Ten) != 0)
		{
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				if (FStageEffect* Glow = RaiseCommonEffect(Flash))
				{
					Glow->Place = *Hand;
					Glow->AttachAtCorner(*this, HandBox, 0, true, Action());
				}
			}
		}
		// As her pose raises its shot point, the heart from her centre the way she faces. A spread is drawn for it and
		// never used.
		if (ShotPointPosed())
		{
			const float Spread = Parameters.Float(Parameter::ShotSpread);
			Combat::RandomBetween(Random, -Spread, Spread);
			LaunchShot(GeistLadyShot::Heart, DamageCentre(), {FacingX, 0.0f}, 0);
		}
	}
}
