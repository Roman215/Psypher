#include "Simulation/Enemies/Battleship.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BattleshipParameters.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Sprites/PosedBox.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BattleshipParameter;

	namespace
	{
		/** Its sprites: its gyro dwarves' launcher, its dwarves' hatches (behind and ahead), its missile's hatch, its
		 * balloons, its cannon; two that show a track of its own body's animation each. */
		constexpr int32 SpriteCount = 15, MissileHatch = 3, GyroLauncher = 4, RearHatchSprite = 5, RearBalloonSprite = 9,
			FrontBalloonSprite = 10, CannonSprite = 11, FrontHatchSprite = 12;
		/** Those placed by its crew's places, which its crew take in their sprites' stead. */
		constexpr int32 FlamethrowerPlace = 6, CaptainPlace = 13, CaptainStep = 7;
		/** The sprite drawn at each of the first three places (each of the others its own). */
		constexpr int32 SpriteOfPlace[] = {1, 2, 0};
		constexpr int32 BodyPlace = 2;
		/** The track of its body's animation that carries each place (-1: none of its own), its lightning's and its
		 * trail's. */
		constexpr int32 PlaceTracks[SpriteCount] = {0, 1, -1, 3, 4, 5, 6, 6, -1, 8, 9, 10, 11, 12, -1};
		constexpr int32 LightningTrack = 14, TrailTrack = 15;
		/** The tracks its body shows: always, and while its balloons are whole; those two sprites show of its own. */
		constexpr int32 BodyTrack = 2, RearBalloonTrack = 8, FrontBalloonTrack = 9;
		struct FShownTrack
		{
			int32 Sprite, Track;
		};
		constexpr FShownTrack OwnTracks[] = {{8, 7}, {14, 13}};
		/** The box a track carries its place in; its cannon's line's. */
		constexpr uint32 PlaceBox = 5, LineBox = 9;
		/** Its last sprite's depth, and how far below one another they are drawn. */
		constexpr int32 LastDepth = 300, DepthBase = -30;

		/** Its poses: at rest, turning (with no balloon burst, the one ahead, the one behind), falling and fallen (struck
		 * more from behind, or ahead). */
		constexpr int32 Resting = 2, Turning = 4, TurningFrontBurst = 5, TurningRearBurst = 6;
		constexpr int32 FallingRear = 8, FallenRear = 9, FallingFront = 0xB, FallenFront = 0xC;

		constexpr int32 Turn = ObjectAction::Turn;
	}

	FBattleship::FBattleship(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant, int32 AsType)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = AsType;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
		SetSpriteCount(SpriteCount);
		bSuppliesStageCollision = true;
		bKeepsColoursFallen = true;
		DrawRank = 0;
	}

	void FBattleship::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Captain) == &Gone)
		{
			Captain = nullptr;
		}
		if (static_cast<const FRefinedObject*>(Flamethrower) == &Gone)
		{
			Flamethrower = nullptr;
		}
		if (static_cast<const FRefinedObject*>(Shield) == &Gone)
		{
			Shield = nullptr;
		}
		for (FRefinedShot*& Bolt : Bolts)
		{
			if (static_cast<const FRefinedObject*>(Bolt) == &Gone)
			{
				Bolt = nullptr;
			}
		}
	}

	bool FBattleship::CaptainGone() const
	{
		return Captain == nullptr || Captain->Action() == BattleshipCaptainAction::Gone;
	}

	void FBattleship::OpenHatch()
	{
		RearHatch.Count = 0;
		RearHatch.Set(3);
	}

	bool FBattleship::HatchStill() const
	{
		return RearHatch.State() == 0;
	}

	int32 FBattleship::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000:
			return Resting;
		case 10062:
			return FrontBalloon.Count == 1 ? TurningFrontBurst : (RearBalloon.Count == 1 ? TurningRearBurst : Turning);
		default:
			return -1;
		}
	}

	void FBattleship::SetSprite(int32 Index, int32 Animation, float Time)
	{
		SetRefinedSpritePose(*SpriteAt(Index), Animation, Time, &ExtraEvents[static_cast<std::size_t>(Index - 1)]);
	}

	void FBattleship::ChangeSprite(int32 Index, int32 Animation)
	{
		if (SpriteAt(Index)->Animation != Animation)
		{
			SetSprite(Index, Animation);
		}
	}

	void FBattleship::ShowAll(Simulation::FSprite& Sprite, bool bShown)
	{
		for (std::size_t Track = 0; Track < Sprite.Tracks.size(); ++Track)
		{
			Sprite.ShowTrack(static_cast<int32>(Track), bShown);
		}
	}

	void FBattleship::ShowOnly(Simulation::FSprite& Sprite, int32 Track)
	{
		ShowAll(Sprite, false);
		Sprite.ShowTrack(Track, true);
	}

	std::optional<std::array<float, 2>> FBattleship::SpriteCorner(int32 Index, uint32 Kind, uint32 Corner) const
	{
		const Simulation::FSprite& Sprite = Index == 0 ? BodySprite : ExtraSprites[static_cast<std::size_t>(Index - 1)];
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(Sprite, Kind,
			Simulation::ESpriteSpace::World, 0);
		if (!Box)
		{
			return std::nullopt;
		}
		return Box->Corner(Corner, Simulation::EMultiplyAdd::Rounded);
	}

	void FBattleship::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		if (Objects != nullptr)
		{
			// Its crew, whom it places aboard each frame it is drawn; flown, a flamethrower of its own that may come up
			// at once.
			Captain = static_cast<FBattleshipCaptain*>(
				Objects->MakeActor(Type, FBattleshipCaptain::ShipVariant, *this, {0.0f, 0.0f}, 1.0f));
			Flamethrower = static_cast<FBattleshipFlamethrower*>(Objects->MakeActor(ObjectType,
				Flown() ? FBattleshipFlamethrower::FlownVariant : FBattleshipFlamethrower::ShipVariant, *this,
				{0.0f, 0.0f}, 1.0f));
			if (Captain != nullptr)
			{
				Captain->Board(*this);
			}
			if (Flamethrower != nullptr)
			{
				Flamethrower->Mount(*this);
				if (Flown())
				{
					Flamethrower->LetUp(0);
				}
			}
		}
		// Its fittings' poses.
		ChangeSprite(1, 0xF);
		ChangeSprite(2, 0x15);
		ChangeSprite(MissileHatch, 0x1B);
		ChangeSprite(GyroLauncher, 0x22);
		ChangeSprite(RearBalloonSprite, 0x41);
		ChangeSprite(FrontBalloonSprite, 0x4C);
		ChangeSprite(CannonSprite, 0x6B);
		ChangeSprite(FrontHatchSprite, 0x8A);
		ShowOnly(BodySprite, BodyTrack);
		for (const FShownTrack& Own : OwnTracks)
		{
			ShowOnly(*SpriteAt(Own.Sprite), Own.Track);
		}
		GyroHatch.Sprite = GyroLauncher;
		RearHatch.Sprite = RearHatchSprite;
		RearHatch.Pose = 0x28;
		RearHatch.Side = -1.0f;
		FrontHatch.Sprite = FrontHatchSprite;
		FrontHatch.Pose = 0x8D;
		FrontHatch.OtherPose = 0x8E;
		RearBalloon.Sprite = RearBalloonSprite;
		FrontBalloon.Sprite = FrontBalloonSprite;
		Cannon.Sprite = CannonSprite;
		bFitted = true;
		ChangeAnimation(Resting);
	}

	void FBattleship::AnimationSet()
	{
		// The two sprites that show a track of its body's animation play what its body plays.
		if (ExtraSprites.empty())
		{
			return;
		}
		ShowOnly(BodySprite, BodyTrack);
		for (const FShownTrack& Own : OwnTracks)
		{
			if (BodySprite.Animation == Resting)
			{
				ChangeSprite(Own.Sprite, Resting);
			}
			else
			{
				SetSprite(Own.Sprite, BodySprite.Animation);
			}
			ShowOnly(*SpriteAt(Own.Sprite), Own.Track);
		}
		if (Action() == ObjectAction::Death)
		{
			// Felled, its body shows whole.
			ShowAll(BodySprite, true);
			for (const FShownTrack& Own : OwnTracks)
			{
				SetSprite(Own.Sprite, -1);
			}
			bFelledWhole = true;
		}
	}

	void FBattleship::Request(uint16 Next)
	{
		FRefinedEnemy::Request(Next);
		if (Next == Turn)
		{
			// As it turns its crew fall overboard, and its cannon holds still until it has.
			if (Captain != nullptr)
			{
				Captain->FallOverboard();
			}
			if (Flamethrower != nullptr)
			{
				Flamethrower->Drop();
			}
			Cannon.KeptState = Cannon.State();
			Cannon.Set(1);
		}
		Bounds = 0;
		bFromWhereItIs = false;
	}

	bool FBattleship::TurnStep(uint32 Level)
	{
		if (!FRefinedEnemy::TurnStep(Level))
		{
			return false;
		}
		ChangeAnimation(10000);
		return true;
	}

	std::array<float, 2> FBattleship::DamageCentre() const
	{
		const std::optional<std::array<float, 2>>& Balloon =
			Points[static_cast<std::size_t>(RearBalloon.Count == 1 ? FrontBalloonSprite : RearBalloonSprite)];
		return Balloon ? *Balloon : FRefinedEnemy::DamageCentre();
	}

	// Its frame.

	void FBattleship::ClassFrameFlags()
	{
		if (!bAppeared)
		{
			return;
		}
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | Object::PassesCeilings | Object::PassesMovingFloors;
		ObjectFlags[2] |= 1u << 8;
		if (Flown())
		{
			FlownFrame();
			return;
		}
		bFlyingAway = false;
		if (Action() != BattleshipAction::Press && Action() != BattleshipAction::SlowPress)
		{
			DrawTurn = 0.0f;
		}
		if (HitPoints == 0)
		{
			return;
		}
		TrailTackle();
		KeepHeight();
		if (Phase == EPhase::CallBerserker)
		{
			IdleFrames = 0;
		}
		if (Action() == Turn)
		{
			ObjectFlags[2] |= 1u << 11;
		}
		BreakShield();
		// Its shield shows another pose while it turns.
		if (Shield != nullptr)
		{
			constexpr int32 ShieldFirst = 0xB6, ShieldSecond = 0xB7, ShieldTurning = 0xB8;
			const int32 Shown = Shield->Sprite().Animation;
			if (Action() == Turn)
			{
				if (Shown == ShieldFirst || Shown == ShieldSecond)
				{
					Shield->Show(ShieldTurning);
				}
			}
			else if (Shown == ShieldTurning)
			{
				Shield->Show(ShieldSecond);
			}
		}
		// How long it has not faced the player, and how long she has been near above it.
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (!NotFacing(Player))
		{
			UnfacedFrames = 0;
		}
		else if (UnfacedFrames < 0xFFFF)
		{
			++UnfacedFrames;
		}
		constexpr float Near = 800.0f;
		const bool bNear = Player != nullptr && DistanceTo(*Player) < Near
			&& Player->Body.Motion.Position[1] < Body.Motion.Position[1];
		NearFrames = bNear ? NearFrames + 1 : 0;
		CallWarriors();
	}

	void FBattleship::FlownFrame()
	{
		ObjectFlags[1] |= Object1::NeverLeftBehind;
		ObjectFlags[0] |= Object::NearFallStart;
		if (HitPoints == 0)
		{
			return;
		}
		// Kept toward the view's far side, a little higher while its flamethrower is up; that down, it goes its own ways.
		const bool bDown = Flamethrower != nullptr && Flamethrower->Down();
		if (!bOwnWays)
		{
			FlyToward(0.75f, bDown ? 0.5f : 0.4f);
		}
		if (bDown)
		{
			bOwnWays = true;
		}
	}

	void FBattleship::AfterStep()
	{
		FRefinedEnemy::AfterStep();
		if (Flown())
		{
			ObjectFlags[1] |= Object1::NeverFallenAway;
		}
	}

	void FBattleship::TrailTackle()
	{
		// Faster than this across it trails its tackle's effect, until slower than that.
		const float Speed = std::fabs(VelocityX);
		const float From = Parameters.Float(Parameter::TrailFrom), Until = Parameters.Float(Parameter::TrailUntil);
		if (From <= LastSpeed || Speed < From)
		{
			if (Speed < Until)
			{
				if (const std::shared_ptr<FStageEffect> Effect = Trail.lock())
				{
					Effect->Fade(30);
				}
			}
		}
		else if (FStageEffect* Effect = RaiseOwnEffect(0xBC))
		{
			Trail = Effect->weak_from_this();
			Effect->Attach(*this, true, -1);
		}
		LastSpeed = Speed;
	}

	void FBattleship::KeepHeight()
	{
		// But in its bomb run and its presses, it keeps its height above the floor.
		const uint16 Number = Action();
		if (Number == BattleshipAction::BombRun || Number == BattleshipAction::Press
			|| Number == BattleshipAction::SlowPress)
		{
			return;
		}
		const bool bShielded = Phase == EPhase::Shielded && Shield != nullptr;
		const float Kept = Parameters.Float(bShielded ? Parameter::ShieldedHeight : Parameter::FlyHeight);
		const float Off = (Body.Ground.Contact.Position[1] - Kept) - Body.Motion.Position[1];
		float& Down = Body.Ground.VerticalVelocity;
		if (std::fabs(Off) <= 50.0f)
		{
			if (Down != 0.0f)
			{
				Down = Down * 0.9f;
			}
			return;
		}
		const float Gain = Parameters.Float(Parameter::HeightGain), Most = Parameters.Float(Parameter::HeightSpeed);
		Down = (Off < 0.0f ? -Gain : Gain) + Down;
		const float Held = std::min(Most, std::fabs(Down));
		Down = Down < 0.0f ? -Held : Held;
	}

	void FBattleship::BreakShield()
	{
		if (Phase != EPhase::Shielded || Objects == nullptr
			|| (Objects->Count(FBerserker::Type, -1) != 0 && !bShieldToBreak))
		{
			return;
		}
		// Its berserker felled, or a bar of its gauge broken, its shield goes out, and what it called falls dead.
		if (Shield != nullptr)
		{
			Shield->ExpireIn(20);
		}
		Phase = EPhase::Unshielded;
		Objects->RequestObjectFocus(*this, {0.0f, -300.0f}, 0.8f, 20, 45, false);
		constexpr int32 Sheltered = 150;
		if (FRefinedObject* Player = Objects->Player())
		{
			if (FRefinedPlayer* Her = Player->AsPlayer())
			{
				Her->Shelter(Sheltered);
			}
		}
		Objects->ForEach([](FRefinedObject& Other)
		{
			if (Other.ObjectType == FBerserker::Type || Other.ObjectType == FDwarf::Type
				|| Other.ObjectType == FWarrior::Type)
			{
				Other.MarkToBeFelled();
			}
		});
	}

	void FBattleship::CallWarriors()
	{
		if (Phase != EPhase::Shielded || CallFrames == 0 || Objects == nullptr || 1 < Objects->Count(FWarrior::Type, -1))
		{
			return;
		}
		--CallFrames;
		if (CallFrames != 0)
		{
			return;
		}
		CallFrames = static_cast<int32>(Parameters.Float(Parameter::CallSeconds) * 60.0f);
		// Warriors leap in from behind it, each a little further back; one of them holds a material, the first times.
		const float Y = Body.Motion.Position[1];
		float X = Body.Motion.Position[0];
		const int32 Number = static_cast<int32>(Parameters.Float(Parameter::Warriors));
		int32 Holder = 100;
		if (Calls < 3)
		{
			Holder = Combat::RandomBelow(Random, Number);
		}
		constexpr int32 Material = 0xF4;
		const int32 Grade = std::min(8, Settings().StageLevel + 1);
		for (int32 Left = Number; Left != 0; --Left)
		{
			X = X + FacingX * -100.0f;
			if (FRefinedEnemy* Called = Objects->MakeActor(FWarrior::Type, 0, *this,
				{X + FacingX * -200.0f, Y + 400.0f}, FacingX))
			{
				constexpr int32 LeapsIn = 3;
				Called->SetEntrance({LeapsIn, {X, Y}});
				if (Holder == 0)
				{
					Called->Body.Drops.Items.push_back({Material, Grade, 1});
				}
			}
			--Holder;
		}
		++Calls;
	}

	void FBattleship::TallyDamage(float X, int32 Damage)
	{
		const bool bAhead = Body.Motion.Position[0] <= X ? 0.0f < FacingX : FacingX <= 0.0f;
		(bAhead ? FrontDamage : RearDamage) += Damage;
		if (HitPointShare() < 0.5f && RearBalloon.Count == 0 && FrontBalloon.Count == 0)
		{
			PlaySound(BattleshipSound::BalloonBursts);
			FFitting& Burst = FrontDamage < RearDamage ? RearBalloon : FrontBalloon;
			++Burst.Count;
			if (Burst.State() != 3)
			{
				Burst.Set(3);
			}
		}
	}

	float FBattleship::ClassDamage(float Value, const FHitRecord& /*Hit*/)
	{
		return EPhase::CallBerserker <= Phase && Phase <= EPhase::Shielded ? Value * 0.2f : Value;
	}

	void FBattleship::HitFlashColour(FFlashColour& Colour) const
	{
		if (EPhase::CallBerserker <= Phase && Phase <= EPhase::Shielded)
		{
			Colour = FlashColour::Armoured;
		}
	}

	void FBattleship::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		// A bar of its gauge broken takes it on: to its berserker, or out of its shield.
		if ((Hit.Flags & HitFlag::GaugeBroken) != 0)
		{
			if (Phase == EPhase::CallBerserker || Phase == EPhase::Called || Phase == EPhase::Shielded)
			{
				bShieldToBreak = true;
			}
			else if (Phase == EPhase::Afield)
			{
				Phase = EPhase::CallBerserker;
			}
			Choices = 0;
		}
		TallyDamage((Hit.Box.X0 + Hit.Box.X1) * 0.5f, Hit.Damage);
		// Its balloons on the sides struck shake.
		if (!bFitted)
		{
			return;
		}
		const float X = Body.Motion.Position[0];
		FFitting& Left = 0.0f < FacingX ? RearBalloon : FrontBalloon;
		FFitting& Right = 0.0f < FacingX ? FrontBalloon : RearBalloon;
		if (Hit.Box.X0 < X && Left.State() != 3)
		{
			Left.Set(3);
		}
		if (X < Hit.Box.X1 && Right.State() != 3)
		{
			Right.Set(3);
		}
	}

	void FBattleship::OnDeath()
	{
		FRefinedEnemy::OnDeath();
		if (Shield != nullptr)
		{
			Shield->ExpireIn(20);
		}
		const auto FadeOut = [](const std::weak_ptr<FStageEffect>& Link)
		{
			if (const std::shared_ptr<FStageEffect> Effect = Link.lock())
			{
				Effect->Fade(30);
			}
		};
		FadeOut(Sign);
		for (FRefinedShot* Bolt : Bolts)
		{
			if (Bolt != nullptr)
			{
				Bolt->GoUnlessGoing();
			}
		}
		if (Shield != nullptr)
		{
			Shield->GoUnlessGoing();
		}
		FadeOut(CannonLine);
		FadeOut(Trail);
		if (Flamethrower != nullptr)
		{
			Flamethrower->Drop();
			Flamethrower->KeepDown();
		}
		if (Captain != nullptr)
		{
			Captain->FallOverboard();
		}
	}

	bool FBattleship::DeathSequence(uint32 Level)
	{
		// In the sky over Nebulapolis, or flown, it falls out of the view, bursting; elsewhere onto the ground.
		constexpr int32 NebulapolisRound = 4;
		const bool bOverCity = Settings().Round == NebulapolisRound;
		const bool bFallsAway = bOverCity || Flown();
		ObjectFlags[0] &= ~Object::Floating;
		Gravity = 0.0125f;
		if (bFallsAway)
		{
			ObjectFlags[2] |= 1u << 8;
			ObjectFlags[0] |= Object::PassesFloors;
		}
		const bool bRear = FrontDamage <= RearDamage;
		// Over the city its bursts are drawn behind the stage, as it is.
		const auto DrawBehind = [bOverCity](FStageEffect* Effect)
		{
			if (Effect != nullptr && bOverCity)
			{
				Effect->Layer = 0;
				Effect->Depth = -1;
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				PlaySound(BattleshipSound::GoesDown);
				if (!Flown())
				{
					VelocityX = Random.Next() % 100u < 50u ? -2.0f : 2.0f;
				}
				if (bOverCity)
				{
					ViewsBehind = 1;
					DrawLayer = 0;
					DrawRank = UnrankedDrawing;
					SortOffset = -1;
				}
			}
			PlayToEnd(Level + 1, bRear ? FallingRear : FallingFront);
			const uint32 Age = Sequence.Ages()[1];
			const uint32 Every = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::DeathBurstEvery)));
			if (Age % Every == 0)
			{
				constexpr int32 Burst = 7;
				constexpr float Across = 300.0f, Up = -300.0f;
				FStageEffect* Effect = RaiseCommonEffect(Burst);
				DrawBehind(Effect);
				const float Spread = Parameters.Float(Parameter::DeathBurstSpread);
				const float X = Combat::RandomBetween(Random, -Across, Across);
				const float Y = Combat::RandomBetween(Random, -Across, Across);
				const float Size = Combat::RandomBetween(Random, -Spread, Spread) + 1.0f;
				if (Effect != nullptr)
				{
					Effect->Place = {X + Body.Motion.Position[0], Y + Up + Body.Motion.Position[1]};
					Effect->Scale = {Size, Size};
				}
			}
			if (bFallsAway)
			{
				if (Body.Motion.Position[1] <= FloorHeightAt(Body.Motion.Position) + 200.0f)
				{
					return false;
				}
			}
			else if (!Grounded() || Age < 0x65)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
		{
			if (!bFallsAway)
			{
				return PlayToEnd(Level + 1, bRear ? FallenRear : FallenFront);
			}
			if (!Flown())
			{
				ChangeAnimation(bRear ? FallenRear : FallenFront);
			}
			const float Floor = FloorHeightAt(Body.Motion.Position);
			switch (Sequence.Steps()[Level + 1])
			{
			case 0:
				// Deep enough under the city, a great blast; flown, at once.
				if (!Flown() && -Parameters.Float(Parameter::DeathFallDepth) <= Floor - Body.Motion.Position[1])
				{
					return false;
				}
				if (FStageEffect* Effect = RaiseCommonEffect(0x220))
				{
					DrawBehind(Effect);
					Effect->bSoundsPlaced = false;
					Effect->Place = {Body.Motion.Position[0], Body.Motion.Position[1] + -200.0f};
					Effect->Scale = {1.5f, 1.5f};
				}
				Sequence.SetStep(Level + 1, 1);
				return false;
			case 1:
				if (Sequence.Ages()[Level + 1] < 15)
				{
					return false;
				}
				// The blast whitens the stage; its glare, and the clouds it raises, each pair further out and smaller.
				if (Objects != nullptr)
				{
					constexpr int32 WhiteFrames = 90;
					constexpr uint32 OverTheStage = 40;
					(void)Objects->Screens.Fade.Flash(255, 0, WhiteFrames, OverTheStage);
				}
				if (FStageEffect* Glare = RaiseCommonEffect(0x20B))
				{
					Glare->Place = {};
					Glare->View = 40;
					Glare->PlayFrames = 100;
					Glare->FadeFrames = 80;
				}
				{
					float Size = 2.0f, Out = 0.0f;
					for (int32 Index = 0; Index < 4; ++Index)
					{
						const float Across = Out * (Index != 0 ? 1.0f : -1.0f);
						for (int32 Each = Index != 0 ? 2 : 1; 0 < Each; --Each)
						{
							if (FStageEffect* Cloud = RaiseCommonEffect(5))
							{
								DrawBehind(Cloud);
								Cloud->Place = {Across + Body.Motion.Position[0], Body.Motion.Position[1] + -150.0f};
								Cloud->Scale = {Size, Size};
							}
						}
						Size = Size + -0.3f;
						Out = Out + 60.0f;
					}
				}
				return true;
			default:
				return false;
			}
		}
		default:
			return false;
		}
	}

	// Its sprites.

	void FBattleship::PlaceSprite(int32 Index, std::array<float, 2> Place, bool bMirrored)
	{
		PlaceExtraSprite(*SpriteAt(Index), Place, DrawTurn, bMirrored);
		SpritePlaces[static_cast<std::size_t>(Index)] = Place;
	}

	void FBattleship::SyncSprites()
	{
		FRefinedObject::SyncSprites();
		if (BodySprite.Animation < 0 || !bFitted)
		{
			return;
		}
		constexpr uint32 Hidden = Simulation::SpriteFlags::Hidden;
		BodySprite.Flags &= ~Hidden;
		// Turning, its places lie the other way until its turn is half played.
		constexpr float TurnHalf = 100.0f;
		const bool bTurning = Action() == Turn && BodySprite.Time < TurnHalf;
		const uint32 Corner = bTurning ? 3 : 0;
		const float Faced = bTurning ? -FacingX : FacingX;
		// Placed without its shake.
		std::array<float, 2> Place = DrawnPlace();
		Place[0] = Place[0] - ShakeOffset;
		PlaceSprite(0, Place, FacingX < 0.0f);
		// Each place where the track that carries it puts it.
		const auto TrackCorner = [this, Corner](int32 Track) -> std::optional<std::array<float, 2>>
		{
			ShowOnly(BodySprite, Track);
			BodySprite.Pose();
			return BoxCorner(PlaceBox, Corner);
		};
		for (int32 Index = 0; Index < SpriteCount; ++Index)
		{
			std::optional<std::array<float, 2>>& Spot = Points[static_cast<std::size_t>(Index)];
			Spot.reset();
			if (PlaceTracks[Index] < 0 || (Index == CannonSprite && Action() == ObjectAction::Death
				&& !Points[FlamethrowerPlace]))
			{
				continue;
			}
			Spot = TrackCorner(PlaceTracks[Index]);
			if (Spot && Index == CaptainStep)
			{
				*Spot = {(*Spot)[0] - Faced * 90.0f, (*Spot)[1] + 5.0f};
			}
		}
		// Its lightning's, which its bolts, their sign and its shield keep to.
		LightningPoint = TrackCorner(LightningTrack).value_or(std::array<float, 2>{});
		for (FRefinedShot* Bolt : Bolts)
		{
			if (Bolt != nullptr)
			{
				Bolt->Body.Motion.Position = LightningPoint;
				Bolt->Face(FacingX);
			}
		}
		if (const std::shared_ptr<FStageEffect> Effect = Sign.lock())
		{
			Effect->Place = LightningPoint;
			Effect->Direction[0] = FacingX;
		}
		if (Shield != nullptr)
		{
			Shield->Body.Motion.Position = Action() == Turn ? Body.Motion.Position : LightningPoint;
			Shield->Face(FacingX);
		}
		if (const std::shared_ptr<FStageEffect> Effect = Trail.lock())
		{
			if (const std::optional<std::array<float, 2>> At = TrackCorner(TrailTrack))
			{
				Effect->Place = *At;
			}
			else
			{
				Effect->Fade(30);
			}
		}
		if (const std::shared_ptr<FStageEffect> Effect = CannonLine.lock())
		{
			Effect->Place = SpriteCorner(CannonSprite, LineBox, 0).value_or(std::array<float, 2>{});
			Effect->Direction[0] = FacingX;
		}
		// Its own body shows one track, and while its balloons are whole theirs, which take its blows.
		const bool bRearWhole = RearBalloon.Count != 1, bFrontWhole = FrontBalloon.Count != 1;
		if (bFelledWhole)
		{
			ShowAll(BodySprite, true);
		}
		else
		{
			ShowOnly(BodySprite, BodyTrack);
		}
		if (bRearWhole)
		{
			BodySprite.ShowTrack(RearBalloonTrack, true);
		}
		if (bFrontWhole)
		{
			BodySprite.ShowTrack(FrontBalloonTrack, true);
		}
		// Each sprite at its place (hidden without one), its crew at theirs, each a little below the one before it.
		for (int32 Index = 0; Index < SpriteCount; ++Index)
		{
			const int32 Depth = DepthBase + Index;
			if (Index == BodyPlace)
			{
				BodySprite.Depth += Depth;
				continue;
			}
			const std::optional<std::array<float, 2>>& Spot = Points[static_cast<std::size_t>(Index)];
			const bool bHasPlace = PlaceTracks[Index] >= 0 && Index != 8;
			const bool bShown = bHasPlace ? Spot.has_value() : !bFelledWhole;
			if (Index == CaptainPlace && Captain != nullptr)
			{
				if (bShown)
				{
					Captain->PlaceAboard(*Spot, DrawTurn, Depth);
				}
				else
				{
					Captain->Hide();
				}
				continue;
			}
			if (Index == FlamethrowerPlace && Flamethrower != nullptr)
			{
				if (bShown)
				{
					Flamethrower->PlaceAboard(*Spot, DrawTurn, Depth, Faced);
				}
				else
				{
					Flamethrower->Hide();
				}
				continue;
			}
			const int32 Number = Index < 3 ? SpriteOfPlace[Index] : Index;
			Simulation::FSprite& Sprite = *SpriteAt(Number);
			CopySpriteState(Sprite, BodySprite, SpritePart::All);
			SpritePlaces[static_cast<std::size_t>(Number)] = Place;
			if (!bShown)
			{
				Sprite.Flags |= Hidden;
			}
			else
			{
				Sprite.Flags &= ~Hidden;
				if (bHasPlace)
				{
					std::array<float, 2> At = *Spot;
					if ((Index == RearBalloonSprite && bRearWhole) || (Index == FrontBalloonSprite && bFrontWhole))
					{
						At[0] = At[0] + ShakeOffset;
					}
					PlaceSprite(Number, At, Faced < 0.0f);
				}
			}
			Sprite.Depth = (Number == SpriteCount - 1 && !Flown() ? LastDepth : Sprite.Depth) + Depth;
		}
		SpriteAt(RearBalloonSprite)->ShowTrack(0, false);
		SpriteAt(FrontBalloonSprite)->ShowTrack(0, false);
		// Its cannon's pose stands still unless it plays of itself.
		SpriteAt(CannonSprite)->Speed = Cannon.bStepsItself ? BodySprite.Speed : 0;
		Cannon.bStepsItself = false;
		BodySprite.Pose();
	}
}
