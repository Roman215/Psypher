#include "Simulation/Props/StagePiece.h"

#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** A stage piece's flags: it is gone once broken; it steers itself; it gives way only to blows of a kind. */
		namespace PieceFlag
		{
			constexpr uint32 Vanishes = 1u << 0, MovesItself = 1u << 1, ByFireOrStones = 1u << 2, ByWindOrCold = 1u << 3,
				ByBursts = 1u << 4;
			constexpr uint32 Asks = ByFireOrStones | ByWindOrCold | ByBursts;
		}
		/** The attacks of the potions they give way to: a fire, a row of stones, a whirlwind, a burst and its glow. */
		constexpr int32 Fire = 0xAA, Stones = 0xB4, Whirlwind = 0xBF, Burst = 0xB6, BurstGlow = 0xB8;
		/** The numbers of its animations: its first look, its broken one, the one once it gives way, its flinch. */
		constexpr std::size_t FirstLook = 0, BrokenLook = 1, OpenedLook = 7, FlinchLook = 8;
		/** The looks it takes as its share of hit points falls past each of these. */
		struct FWornLook
		{
			float Share;
			std::size_t Look;
		};
		constexpr FWornLook WornLooks[] = {{0.2f, 6}, {0.33f, 5}, {0.5f, 4}, {0.66f, 3}, {0.75f, 2}};

		/** What a piece's file has it hold: so many phozons, or an item. */
		struct FHeldThing
		{
			std::string_view Label;
			int32 Phozons, Item;
		};
		constexpr int32 Pomegranate = 201;
		constexpr FHeldThing HeldThings[] = {{"DP_PHOZON_S", 1, 0}, {"DP_PHOZON_M", 5, 0}, {"DP_PHOZON_L", 10, 0},
			{"DP_ZAKURO", 0, Pomegranate}};

		const FHeldThing* Held(std::string_view Label)
		{
			const auto Found = std::ranges::find(HeldThings, Label, &FHeldThing::Label);
			return Found != std::end(HeldThings) ? Found : nullptr;
		}

		/** Every body made for the stage appears at once, its files being the stage's own, and is readied. */
		constexpr uint32 ThroughPause = 1u << 6;
	}

	FStagePiece::FStagePiece(const FSpriteAnimationSet& PieceAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FStageCharacterFields& InFields, int32 InItemIndex, uint32 View, bool bBroken)
		: FRefinedObject(PieceAnimations, InParameters, InRandom), ItemIndex(InItemIndex), Fields(InFields), bBrokenBefore(bBroken)
	{
		ObjectType = Type;
		Variant = Fields.CharaParam < Variants ? Fields.CharaParam : 0;
		SceneView = View;
		DrawLayer = 0;
		bKeepsColoursFallen = true;
		if (const FHeldThing* Thing = Held(Fields.DropLabel); Thing != nullptr && Thing->Item != 0)
		{
			Body.Drops.Items.push_back({Thing->Item, 0, 1});
		}
	}

	void FStagePiece::ClassSetUp()
	{
		const FItemSprite& Placed = Fields.Sprite;
		Body.Motion.Position = Body.Motion.Previous = Placed.Pos;
		DrawScale = Placed.Scale;
		DrawTurn = Placed.RotZ * 0.017453292f;
		FacingX = Placed.ReverseX ? -1.0f : 1.0f;
		if (Placed.ReverseY)
		{
			BodySprite.Flags |= Simulation::SpriteFlags::MirrorY;
		}
		ColourBody({Placed.Color.Red, Placed.Color.Green, Placed.Color.Blue, Placed.Color.Alpha});
		StageFog = Placed.Fog;
		Look = Fields.Animes[FirstLook];
		bStaysFelled = (Fields.Flags & PieceFlag::Vanishes) == 0;
		HitPointsKept = HitPoints;
		Middle = Placed.Pos;
		if (0 <= Look && static_cast<std::size_t>(Look) < Animations.Animations.size())
		{
			const std::array<float, 4>& Bounds = Animations.Animations[static_cast<std::size_t>(Look)].Bounds;
			Middle = {(Bounds[0] + Bounds[2]) * 0.5f + Placed.Pos[0], (Bounds[1] + Bounds[3]) * 0.5f + Placed.Pos[1]};
		}
	}

	void FStagePiece::AdjustStatus(FActorStatus& Status)
	{
		if (const FHeldThing* Thing = Held(Fields.DropLabel))
		{
			Status.Phozons = static_cast<float>(Thing->Phozons);
		}
	}

	std::optional<int32> FStagePiece::Message() const
	{
		return !Broken() && !bGivesWay && 0 <= Fields.MsgID ? std::optional<int32>(Fields.MsgID) : std::nullopt;
	}

	int32 FStagePiece::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000: return Look;
		case 10001: return Fields.Animes[FlinchLook];
		case 10030: return Fields.Animes[BrokenLook];
		default: return -1;
		}
	}

	void FStagePiece::DrawPass()
	{
		if (Objects != nullptr && Objects->Fixtures != nullptr && Objects->Fixtures->Shows(ItemIndex))
		{
			FRefinedObject::DrawPass();
		}
	}

	void FStagePiece::EndAction(int32)
	{
		Request(ObjectAction::Idle);
	}

	void FStagePiece::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
				constexpr uint32 Shadowless = 1u << 14;
				ObjectFlags[0] |= Object::PassesWalls | Object::NoPush;
				ObjectFlags[1] |= Object1::NeverSeized | Object1::Unshaded | Object1::Unshaken;
				ObjectFlags[2] |= Shadowless;
				if ((Fields.Flags & PieceFlag::MovesItself) == 0)
				{
					ObjectFlags[0] |= Object::TwentyFour | Object::PassesFloors | Object::OwnMotion;
					ObjectFlags[1] |= Object1::Weightless;
				}
				if (Broken())
				{
					ObjectFlags[0] |= Object::Sixteen;
				}
				if (AsksForBlows() && !bGivesWay)
				{
					ObjectFlags[1] |= Object1::RefusesStagger;
				}
				// It hurts whoever touches it.
				constexpr int32 FirstAttack = 0x598, Attacks = 6;
				if (1 <= Fields.AtkSkill && Fields.AtkSkill <= Attacks)
				{
					AttackId = FirstAttack + Fields.AtkSkill - 1;
				}
			}
			return true;
		});
	}

	void FStagePiece::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			ObjectFlags[1] |= ThroughPause;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(ObjectAction::Readied);
			return;
		case ObjectAction::Readied:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Request(bBrokenBefore ? BrokenAction : ObjectAction::Idle);
			return;
		case BrokenAction:
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimationAtEnd(10030);
			}
			return;
		default:
			RunObjectAction();
			return;
		}
	}

	bool FStagePiece::AsksForBlows() const
	{
		return (Fields.Flags & PieceFlag::Asks) != 0;
	}

	bool FStagePiece::TakesBlow(const FHitRecord& Hit, bool bOfEveryKind) const
	{
		const int32 Attack = Hit.Attack;
		const bool bChills = Hit.Record != nullptr && Hit.Record->Element() == StatusNumber::Freeze;
		const std::pair<uint32, bool> Kinds[] = {
			{PieceFlag::ByFireOrStones, Attack == Fire || Attack == Stones},
			{PieceFlag::ByWindOrCold, Attack == Whirlwind || bChills},
			{PieceFlag::ByBursts, Attack == Burst || Attack == BurstGlow},
		};
		const auto Asked = [this](const auto& Kind) { return (Fields.Flags & Kind.first) != 0; };
		return bOfEveryKind
			? std::ranges::all_of(Kinds, [&](const auto& Kind) { return !Asked(Kind) || Kind.second; })
			: std::ranges::any_of(Kinds, [&](const auto& Kind) { return Asked(Kind) && Kind.second; });
	}

	float FStagePiece::ClassDamage(float Value, const FHitRecord& Hit)
	{
		if (bGivesWay || !AsksForBlows())
		{
			return Value;
		}
		if (!TakesBlow(Hit, true))
		{
			return 0.0f;
		}
		constexpr float None = 1.1920929e-07f;
		return std::fabs(Value) < None ? 1.0f : Value;
	}

	void FStagePiece::AfterHit(FHitRecord& Hit)
	{
		bGivesWay = bGivesWay || TakesBlow(Hit, false);
		const float Before = static_cast<float>(HitPointsKept) / static_cast<float>(MostHitPoints()), Now = HitPointShare();
		HitPointsKept = HitPoints;
		const auto Passed = std::ranges::find_if(WornLooks, [Before, Now](const FWornLook& Worn)
		{
			return Worn.Share < Before && Now <= Worn.Share;
		});
		int32 Next = Passed != std::end(WornLooks) ? Fields.Animes[Passed->Look] : -1;
		if (Next < 0 && bGivesWay && Look == Fields.Animes[FirstLook])
		{
			Next = Fields.Animes[OpenedLook];
		}
		if (0 <= Next)
		{
			Look = Next;
			SetAnimation(Look);
		}
	}

	void FStagePiece::Felled()
	{
		if (Objects != nullptr && Objects->Fixtures != nullptr)
		{
			Objects->Fixtures->RememberBroken(ItemIndex);
		}
	}

	FStageHazard::FStageHazard(const FSpriteAnimationSet& NoAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, bool bInPoisonedAir)
		: FRefinedObject(NoAnimations, InParameters, InRandom), bPoisonedAir(bInPoisonedAir)
	{
		ObjectType = Type;
	}

	void FStageHazard::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step && Action() == ObjectAction::Entrance)
			{
				ObjectFlags[1] |= ThroughPause;
				if (Sequence.Steps()[1] == 0)
				{
					Sequence.SetStep(1, 1);
					return true;
				}
				// Readied, it has nothing more to do but this.
				constexpr uint16 Lurking = 100;
				Appear();
				Request(Lurking);
			}
			return true;
		});
		ObjectFlags[0] |= Object::OutOfSight | Object::Sixteen | Object::PassesFloors | Object::OwnMotion;
		ObjectFlags[2] |= Object2::Shadowless;
		PoisonPlayer();
	}

	void FStageHazard::PoisonPlayer()
	{
		constexpr uint32 StageOpens = 60;
		constexpr int32 PoisonedFloor = 0x59E, PoisonedAir = 0x59F;
		constexpr float WholeWard = 100.0f;
		FRefinedPlayer* Player = Objects != nullptr ? static_cast<FRefinedPlayer*>(Objects->Player()) : nullptr;
		if (Player == nullptr || Player->HitPoints == 0 || Objects->bWonHere || Objects->StageTicks() < StageOpens)
		{
			return;
		}
		const bool bSpared = Player->HasEffect(EffectKind::Antidote)
			|| (Player->HasWornBonus(EquipmentBonus::StatusWard) && WholeWard <= Player->WornBonus(EquipmentBonus::StatusWard));
		if (bSpared || !Player->Grounded() || Objects->Fixtures == nullptr
			|| !Objects->Fixtures->Poisons(Player->Body.Ground.Contact))
		{
			FloorWait = 0;
		}
		else if (FloorWait != 0)
		{
			// While it waits out a floor's touch, the air waits too.
			--FloorWait;
			return;
		}
		else
		{
			Touch(*Player, PoisonedFloor, FloorWait);
		}
		if (!bPoisonedAir)
		{
			return;
		}
		if (bSpared)
		{
			AirWait = 0;
		}
		else if (AirWait != 0)
		{
			--AirWait;
		}
		else
		{
			Touch(*Player, PoisonedAir, AirWait);
		}
	}

	void FStageHazard::Touch(FRefinedPlayer& Player, int32 Attack, int32& Wait)
	{
		const FAttackRecord* Record = FindAttack(Attack);
		Wait = Record != nullptr ? Record->Interval() : 0;
		Player.TakeStatusHurt(0, Attack);
	}
}
