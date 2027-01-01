#include "Simulation/Enemies/Galon.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/GalonParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = GalonParameter;

	namespace
	{
		/** The pose its chest opens in, and the one it is felled for good in. */
		constexpr int32 OpenPose = 0x57, FelledPose = 0x4C;
		/** The places about it its tongue reaches, each by a pose of its own. */
		constexpr std::array<std::array<float, 4>, 9> TonguePlaces{{
			{360.0f, -230.0f, 670.0f, -70.0f}, {320.0f, -660.0f, 630.0f, -320.0f}, {240.0f, -660.0f, 510.0f, -410.0f},
			{120.0f, -660.0f, 460.0f, -420.0f}, {-30.0f, -230.0f, 280.0f, -80.0f}, {60.0f, -170.0f, 420.0f, 0.0f},
			{640.0f, -220.0f, 920.0f, -70.0f}, {580.0f, -320.0f, 880.0f, -140.0f}, {560.0f, -530.0f, 840.0f, -240.0f}}};
		/** Every track a head, its stump or its neck is drawn by, as the necks are drawn each way. */
		constexpr std::array<int32, 9> StandingTracks{3, 4, 8, 9, 11, 12, 13, 14, 15};
		constexpr std::array<int32, 12> StruckTracks{3, 4, 5, 9, 10, 11, 13, 14, 15, 16, 17, 18};
		constexpr std::array<int32, 15> DrawnInTracks{2, 3, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
	}

	FGalon::FGalon(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGalonPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		Beast = this;
		bSuppliesStageCollision = true;
		Body.Motion.ContactFlags |= Contact::MovesByPose | Contact::MovingAway;
	}

	void FGalon::Forget(const FRefinedObject& Gone)
	{
		FGalonPart::Forget(Gone);
		const auto LetGo = [&Gone](auto*& Link)
		{
			if (static_cast<const FRefinedObject*>(Link) == &Gone)
			{
				Link = nullptr;
			}
		};
		std::for_each(Heads.begin(), Heads.end(), LetGo);
		std::for_each(Rows.begin(), Rows.end(), LetGo);
		LetGo(Drill);
		LetGo(WraithOut);
	}

	int32 FGalon::HeadsLeft() const
	{
		return static_cast<int32>(std::count_if(Heads.begin(), Heads.end(),
			[](const FGalonHead* Head) { return Head != nullptr && Head->IsLeft(); }));
	}

	std::size_t FGalon::ByHeads(std::size_t First, int32 OfNone) const
	{
		const int32 Left = HeadsLeft();
		return First + static_cast<std::size_t>(Left == 0 ? OfNone : Left - 1);
	}

	std::array<FGalonHead*, FGalonPart::HeadCount> FGalon::WeakestFirst() const
	{
		std::array<FGalonHead*, HeadCount> Sorted = Heads;
		std::stable_sort(Sorted.begin(), Sorted.end(),
			[](const FGalonHead* A, const FGalonHead* B) { return A != nullptr && B != nullptr && A->HitPoints < B->HitPoints; });
		return Sorted;
	}

	void FGalon::SteadyHeads()
	{
		for (FGalonHead* Head : Heads)
		{
			if (Head != nullptr)
			{
				Head->Stagger = 0.0f;
			}
		}
	}

	// Its frame.

	void FGalon::ClassSetUp()
	{
		FGalonPart::ClassSetUp();
		for (int32 Number = 0; Number < HeadCount && Objects != nullptr; ++Number)
		{
			auto* Head = static_cast<FGalonHead*>(Objects->MakeActor(Type, HeadVariant, *this, Body.Motion.Position, FacingX));
			Heads[static_cast<std::size_t>(Number)] = Head;
			if (Head != nullptr)
			{
				Head->Beast = this;
				Head->Which = Number;
			}
		}
	}

	bool FGalon::ReadiedStep(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0)
		{
			Sequence.SetStep(Level, 1);
			return false;
		}
		if (!std::all_of(Heads.begin(), Heads.end(),
			[](const FGalonHead* Head) { return Head != nullptr && Head->Appeared(); }))
		{
			return false;
		}
		SetAnimation(10000);
		return true;
	}

	void FGalon::AnimationSet()
	{
		bShowsStump = false;
		const int32 Pose = BodySprite.Animation;
		const ENecks Necks = NecksIn(Pose);
		const auto Hide = [this](const auto& Tracks)
		{
			for (const int32 Track : Tracks)
			{
				BodySprite.ShowTrack(Track, false);
			}
		};
		switch (Necks)
		{
		case ENecks::Standing: Hide(StandingTracks); break;
		case ENecks::Struck: Hide(StruckTracks); break;
		case ENecks::DrawnIn: Hide(DrawnInTracks); break;
		default: break;
		}
		for (const FGalonHead* Head : Heads)
		{
			if (Head != nullptr)
			{
				ShowNeck(Necks, *Head);
			}
		}
		BodySprite.Update(false, &BodyEvents);
		// Its heads stand in its pose, each drawn over it.
		for (FGalonHead* Head : Heads)
		{
			if (Head != nullptr && Head->Appeared())
			{
				Head->SetAnimation(Pose);
			}
		}
	}

	void FGalon::ClassFrameFlags()
	{
		FGalonPart::ClassFrameFlags();
		ObjectFlags[0] |= Object::PassesMovingFloors;
	}

	void FGalon::AfterStep()
	{
		// It is struck itself only where its chest stands open.
		if (BodySprite.Animation != OpenPose)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
	}

	void FGalon::ThirdPass()
	{
		// A strike on any of them stops them all.
		int32 Longest = StopTimer;
		for (const FGalonHead* Head : Heads)
		{
			Longest = Head != nullptr ? std::max(Longest, Head->StopTimer) : Longest;
		}
		if (0 < Longest)
		{
			StopTimer = Longest;
			for (FGalonHead* Head : Heads)
			{
				if (Head != nullptr)
				{
					Head->StopTimer = Longest;
				}
			}
		}
		FGalonPart::ThirdPass();
	}

	void FGalon::ClassThirdPass()
	{
		if (0 < ChestShut)
		{
			--ChestShut;
		}
	}

	bool FGalon::WalkStep(uint32 Level)
	{
		const bool bStopped = FGalonPart::WalkStep(Level);
		AttackId = TreadAttack;
		RaiseWall();
		ShakeAsItSteps(TreadShake, TreadFade);
		return bStopped;
	}

	bool FGalon::TurnStep(uint32 Level)
	{
		const bool bTurned = FGalonPart::TurnStep(Level);
		MoveByPose(false);
		ShakeAsItSteps(TreadShake, TreadFade);
		return bTurned;
	}

	void FGalon::FlashBegun(bool bBlinking)
	{
		const auto Pass = [this, bBlinking](FRefinedObject* To)
		{
			if (To != nullptr)
			{
				PassFlash(*To, bBlinking, !bBlinking);
			}
		};
		std::for_each(Rows.begin(), Rows.end(), Pass);
		Pass(Drill);
	}

	// Struck.

	void FGalon::FlinchAction()
	{
		for (FGalonHead* Head : Heads)
		{
			if (Head != nullptr)
			{
				Head->ObjectFlags[0] |= Object::Sixteen;
			}
		}
		ObjectFlags[0] |= Object::Sixteen;
		FGalonPart::FlinchAction();
	}

	void FGalon::GaugeBroken()
	{
		FGalonPart::GaugeBroken();
		if (Objects != nullptr && Objects->Gauges().StandingFor(*this) != nullptr)
		{
			bChestBroken = true;
		}
	}

	bool FGalon::DeathSequence(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 1)
		{
			return FGalonPart::DeathSequence(Level + 1);
		}
		if (Sequence.OnEntry(Level, true))
		{
			constexpr int32 BossRushRound = 10;
			if (EncounterRank == EBossRank::Round && Settings().Round != BossRushRound)
			{
				SetAnimation(FelledPose);
				return false;
			}
			FellParts();
			Sequence.SetStep(Level, 1);
		}
		return false;
	}

	void FGalon::FellParts()
	{
		const auto Fell = [](FRefinedObject* Felled)
		{
			if (Felled != nullptr)
			{
				Felled->MarkToBeFelled();
			}
		};
		std::for_each(Heads.begin(), Heads.end(), Fell);
		std::for_each(Rows.begin(), Rows.end(), Fell);
		Fell(Drill);
		Fell(WraithOut);
	}

	// Its choice.

	std::array<float, 4> FGalon::Ranges() const
	{
		return {Parameters.Float(Parameter::Ranges), Parameters.Float(Parameter::Ranges + 1),
			Parameters.Float(Parameter::Ranges + 2), Parameters.Float(Parameter::Ranges + 3)};
	}

	const std::array<float, 4>* FGalon::Zone(int32 Index) const
	{
		return 0 <= Index && Index < static_cast<int32>(TonguePlaces.size())
			? &TonguePlaces[static_cast<std::size_t>(Index)] : nullptr;
	}

	bool FGalon::MayChooseAfter(uint16 Number) const
	{
		return Number == GalonAction::WalkBack || Number == GalonAction::OpenChest || Number == GalonAction::CallWraith
			|| Number == GalonAction::WalkOn || FGalonPart::MayChooseAfter(Number);
	}

	int32 FGalon::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(ByHeads(Parameter::IdleFrames, 2));
	}

	int32 FGalon::Choose(const FTargetMeasure& Measure)
	{
		using namespace GalonAction;
		constexpr int32 Alone = 0x1999;
		const int32 Left = HeadsLeft();
		const auto Draw = static_cast<int32>(Random.Next() % 100u);
		Combat::FWeightedChoices Table;
		if (Left == 0 || (ChestShut == 0 && Left < HeadCount
			&& Draw < Parameters.Int(Left == 1 ? Parameter::ChestChanceOne : Parameter::ChestChanceMore)))
		{
			Table.Add(OpenChest, Alone);
		}
		else if (Measure.bBehind)
		{
			Table.Add(ObjectAction::Turn, 0x7AE);
			Table.Add(WalkBack, 0x28F);
			Table.Add(WalkOn, 0x28F);
		}
		else if (WraithOut != nullptr)
		{
			Table.Add(ObjectAction::Idle, Alone);
		}
		else
		{
			const auto AddNecks = [this, &Table](int32 Weight)
			{
				if (0 < GaugeBreaks)
				{
					Table.Add(GalonAction::Necks, Weight);
				}
			};
			switch (Measure.Range)
			{
			case 0:
				Table.Add(WalkBack, 0x51E);
				Table.Add(WalkOn, 0x51E);
				Table.Add(Breathe, 0x7AE);
				Table.Add(Tongue, 0x7AE);
				Table.Add(CallWraith, 0x28F);
				AddNecks(0x51E);
				break;
			case 1:
				Table.Add(ObjectAction::Walk, 0x51E);
				Table.Add(Tongue, 0x7AE);
				Table.Add(CallWraith, 0x28F);
				AddNecks(0x51E);
				break;
			case 2:
				Table.Add(ObjectAction::Walk, 0x7AE);
				Table.Add(CallWraith, 0x28F);
				AddNecks(0xCCC);
				break;
			default:
				Table.Add(ObjectAction::Walk, 0x7AE);
				AddNecks(0xCCC);
				break;
			}
		}
		return Table.Pick(Random);
	}

	bool FGalon::ChooseAttacking()
	{
		bHeadStruck = false;
		const int32 Chosen = Choose(MeasureTarget(*Engaged));
		const auto DrawFrames = [this](std::size_t Least, std::size_t Most)
		{
			return static_cast<uint32>(Combat::RandomInt(Random, Parameters.Int(Least), Parameters.Int(Most) + 1));
		};
		switch (Chosen)
		{
		case ObjectAction::Walk:
		{
			FMoveOrder Order;
			Order.Target = Engaged;
			Order.RunFrom = RunFrom();
			Order.Flags |= FMoveOrder::FinishesLoop;
			return StartMove(Order);
		}
		case GalonAction::WalkBack:
			WalkFrames = DrawFrames(Parameter::BackLeast, Parameter::BackMost);
			bWalksBack = true;
			// The game asks the one for both ways.
			Request(GalonAction::WalkOn);
			return true;
		case GalonAction::WalkOn:
			WalkFrames = DrawFrames(Parameter::OnLeast, Parameter::OnMost);
			bWalksBack = false;
			Request(GalonAction::WalkOn);
			return true;
		case GalonAction::Tongue:
			return AimTongue();
		case GalonAction::Necks:
			DrillsLeft = 2;
			Request(GalonAction::Necks);
			return true;
		default:
			Request(static_cast<uint16>(Chosen));
			return true;
		}
	}

	bool FGalon::AimTongue()
	{
		constexpr int32 FirstPose = 0x1B;
		std::array<int32, TonguePlaces.size()> Reached{};
		int32 Count = 0;
		for (int32 Place = 0; Place < static_cast<int32>(TonguePlaces.size()); ++Place)
		{
			if (TargetInZone(Engaged, Place))
			{
				Reached[static_cast<std::size_t>(Count++)] = Place;
			}
		}
		if (Count == 0)
		{
			return false;
		}
		TonguePose = FirstPose + Reached[static_cast<std::size_t>(Combat::RandomInt(Random, 0, Count))];
		TongueFrames = static_cast<uint32>(Parameters.Int(ByHeads(Parameter::TongueWait, 0)));
		Request(GalonAction::Tongue);
		return true;
	}
}
