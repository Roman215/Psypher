#include "Simulation/Enemies/Galon.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/GalonParameters.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/Haunt.h"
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
		constexpr int32 OpenPose = 0x57;
		constexpr int32 TongueAttack = 0x1F5;
		/** The chain's attack, and the two screws'. */
		constexpr int32 ChainAttack = 0x1FA, FirstScrewAttack = 0x1FB, SecondScrewAttack = 0x1FC;
	}

	void FGalon::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case GalonAction::CallDead: CallDeadStep(Level); break;
		case GalonAction::WalkBack:
		case GalonAction::WalkOn:
			if (WalkAsideStep(Level))
			{
				EndAction(0);
			}
			break;
		case GalonAction::OpenChest: ChestStep(Level); break;
		case GalonAction::Breathe: BreatheStep(Level); break;
		case GalonAction::Tongue: TongueStep(Level); break;
		case GalonAction::Necks: NecksStep(Level); break;
		case GalonAction::CallWraith: CallWraithStep(Level); break;
		default: break;
		}
	}

	void FGalon::ShakeView(float Size, float Decay)
	{
		constexpr int32 Frames = 0x78;
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, Size, Size, Decay, Frames});
		}
	}

	void FGalon::ShakeAsItSteps(float Size, float Decay)
	{
		constexpr uint32 FootFalls = 1u << 6;
		if ((BodyEvents.Flags & FootFalls) != 0)
		{
			BodyEvents.Flags &= ~FootFalls;
			ShakeView(Size, Decay);
		}
	}

	// The walls its steps raise.

	FGalonWall* FGalon::MakeWall(std::array<float, 2> Place)
	{
		auto* Wall = Objects != nullptr ? static_cast<FGalonWall*>(Objects->MakeActor(Type, WallVariant, *this, Place, FacingX))
			: nullptr;
		if (Wall != nullptr)
		{
			Wall->Beast = this;
		}
		return Wall;
	}

	void FGalon::RaiseWall()
	{
		constexpr uint32 FootBox = 3;
		const std::optional<std::array<float, 2>> Place = BoxCorner(FootBox, 0);
		if (!Place || (BodySprite.Flags & Simulation::SpriteFlags::KeyEnded) == 0)
		{
			return;
		}
		FGalonWall* Wall = MakeWall(*Place);
		if (Wall == nullptr || (GaugeBreaks == 0 && Random.Next() % 100u < 50u))
		{
			return;
		}
		FActorQuery Near;
		Near.Source = Wall;
		Near.Radius = Parameters.Float(Parameter::WallsApart);
		Near.Side = EQuerySide::Friendly;
		Near.Type = Type;
		Near.Variant = WallVariant;
		Near.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Near, &Found);
		if (std::none_of(Found.begin(), Found.end(), [](const FRefinedObject* Other)
			{ return static_cast<const FGalonWall*>(Other)->Kind != FGalonWall::EKind::Dust; }))
		{
			Wall->Stand(false, static_cast<uint32>(Parameters.Int(Parameter::WallShows)));
		}
	}

	// Those it calls.

	void FGalon::CallIn(int32 CalledType, float Side)
	{
		constexpr float Beyond = 300.0f, Above = 500.0f;
		const float Edge = Side < 0.0f ? Objects->Camera().Left() : Objects->Camera().Right();
		Objects->MakeActor(CalledType, 0, *this, {Edge + Side * Beyond, Body.Motion.Position[1] - Above}, -Side);
	}

	void FGalon::CallGhouls(int32 Count, int32 Most)
	{
		if (Objects == nullptr)
		{
			return;
		}
		// The game counts the dogs twice, and never the birds.
		const int32 About = 2 * Objects->Count(FGhoul::DogType, 0) + Objects->Count(FGhoul::FishType, 0);
		const int32 Room = (Most < 0 ? Parameters.Int(Parameter::MostGhouls) : Most) - About;
		for (int32 Left = std::min(Count, Room); 0 < Left; --Left)
		{
			constexpr std::array<int32, 3> Kinds{FGhoul::DogType, FGhoul::FishType, FGhoul::BirdType};
			const float Side = (Random.Next() & 1u) == 0 ? -1.0f : 1.0f;
			CallIn(Kinds[Random.Next() % 3u], Side);
		}
	}

	void FGalon::CallHaunts(int32 Count, int32 Most)
	{
		if (Objects == nullptr)
		{
			return;
		}
		const int32 Room = (Most < 0 ? Parameters.Int(Parameter::MostHaunts) : Most) - Objects->Count(FHaunt::Type, 0);
		for (int32 Left = std::min(Count, Room); 0 < Left; --Left)
		{
			CallIn(FHaunt::Type, (Random.Next() & 1u) == 0 ? -1.0f : 1.0f);
		}
	}

	void FGalon::SummonWraith()
	{
		if (WraithOut != nullptr || Engaged == nullptr)
		{
			return;
		}
		const std::array<float, 2>& Theirs = Engaged->Body.Motion.Position;
		const float X = Parameters.Float(Parameter::WraithAhead) * Engaged->Facing() + Theirs[0];
		WraithOut = LaunchShot(GalonShot::Wraith, {X, FloorHeightAt({X, Theirs[1]})}, {-Engaged->Facing(), 0.0f});
	}

	// Its actions.

	void FGalon::CallDeadStep(uint32 Level)
	{
		constexpr int32 FromOpenPose = 0x50, MourningPose = 0x4F, RisingPose = 0x4B;
		constexpr float WideOpen = 60.0f;
		const bool bEntered = Sequence.OnEntry(Level, true);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (bEntered)
			{
				constexpr int32 MostAtOnce = 2;
				CallGhouls(std::min(GaugeBreaks, MostAtOnce));
				CallHaunts(std::min(GaugeBreaks / 2, MostAtOnce));
				SetAnimation(BodySprite.Animation == OpenPose && WideOpen < BodySprite.TimeUnlooped ? FromOpenPose : MourningPose);
				for (FGalonHead* Head : Heads)
				{
					if (Head != nullptr && Head->bLost)
					{
						Head->HitPoints = 0;
					}
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (bEntered)
			{
				SetAnimation(RisingPose);
			}
			if (AnimationEnded())
			{
				for (FGalonHead* Head : Heads)
				{
					if (Head != nullptr && Head->HitPoints == 0
						&& (Head->Action() == ObjectAction::Down || Head->Action() == ObjectAction::GetUp))
					{
						Head->StandUp();
					}
				}
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	bool FGalon::WalkAsideStep(uint32 Level)
	{
		AttackId = TreadAttack;
		const auto Play = [this, Level](int32 Back, int32 On)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(bWalksBack ? Back : On);
			}
		};
		bool bStill = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Play(0x12, 0xB);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			Play(0x13, 0xC);
			RaiseWall();
			if (!bHeadStruck)
			{
				// Every frame anew, so that it is soon over.
				WalkFrames /= 2;
			}
			if (WalkFrames <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			RaiseWall();
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			Play(0x14, 0xD);
			if (AnimationEnded())
			{
				return true;
			}
			bStill = true;
			break;
		default:
			break;
		}
		ShakeAsItSteps(TreadShake, TreadFade);
		MoveByPose(bStill);
		return false;
	}

	void FGalon::ChestStep(uint32 Level)
	{
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		const bool bEntered = Sequence.OnEntry(Level, true);
		if (Sequence.Steps()[Level] == 1)
		{
			if (bEntered)
			{
				constexpr int32 RoarPose = 0x58;
				constexpr float RoarShake = 10.0f, RoarFade = 0.88f;
				SetAnimation(RoarPose);
				ShakeView(RoarShake, RoarFade);
				// The breath of each head that comes back.
				for (int32 Number = 0; Number < HeadCount; ++Number)
				{
					if (const FGalonHead* Back = Head(Number); Back != nullptr && Back->IsLost())
					{
						LaunchShot(GalonShot::LostBreath + Number, Body.Motion.Position, {FacingX, 0.0f});
					}
				}
			}
			if (AnimationEnded())
			{
				SummonWraith();
				for (FGalonHead* Back : Heads)
				{
					if (Back != nullptr && Back->bLost)
					{
						Back->Restore();
						Back->bLost = false;
						Back->StandUp();
					}
				}
				EndAction(0);
			}
			return;
		}
		if (bEntered)
		{
			SetAnimation(OpenPose);
			bChestBroken = false;
			const std::size_t ByGauge = Objects == nullptr || Objects->Gauges().StandingFor(*this) == nullptr ? 2
				: GaugeBreaks < 2 ? 0 : 1;
			CallGhouls(Parameters.Int(Parameter::ChestGhouls + ByGauge));
			CallHaunts(Parameters.Int(Parameter::ChestHaunts + ByGauge));
		}
		const int32 Left = HeadsLeft(), Age = static_cast<int32>(Sequence.Ages()[Level]);
		constexpr int32 WallsAt = 0x3C;
		if (Left == 0 && Age == WallsAt && 1 < GaugeBreaks)
		{
			for (const float Ahead : {20.0f, 440.0f})
			{
				const std::array<float, 2>& Own = Body.Motion.Position;
				if (FGalonWall* Wall = MakeWall({FacingX * Ahead + Own[0], Own[1]}))
				{
					Wall->Stand(true, static_cast<uint32>(Parameters.Int(Parameter::WallShowsByChest)));
				}
			}
		}
		if (!bChestBroken)
		{
			constexpr int32 HealsAfter = 0x1E;
			const int32 Frames = Left < HeadCount ? Parameters.Int(Parameter::ChestFrames + static_cast<std::size_t>(Left)) : 0;
			if (0 < Frames && HealsAfter < Age)
			{
				HealLostHeads(Frames - Age);
			}
			if (Age < Frames)
			{
				return;
			}
		}
		if (BodySprite.MainTrackTurnedBack())
		{
			Sequence.SetStep(Level, 1);
		}
	}

	void FGalon::HealLostHeads(int32 FramesLeft)
	{
		for (FGalonHead* Back : Heads)
		{
			if (Back == nullptr || !Back->bLost)
			{
				continue;
			}
			const int32 Most = Back->MostHitPoints();
			if (FramesLeft < 1)
			{
				Back->HitPoints = Most;
			}
			else
			{
				Back->Heal((Most - Back->HitPoints) / FramesLeft, false, true);
			}
		}
	}

	void FGalon::BreatheStep(uint32 Level)
	{
		constexpr int32 DrawsBreath = 3;
		const uint16 Step = Sequence.Steps()[Level];
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(DrawsBreath + Step);
			if (Step == 1)
			{
				LaunchShot(GalonShot::Breath, Body.Motion.Position, {FacingX, 0.0f});
				LaunchShot(GalonShot::BreathBehind, Body.Motion.Position, {FacingX, 0.0f});
			}
		}
		if (!AnimationEnded())
		{
			return;
		}
		if (Step < 2)
		{
			Sequence.NextStep(Level);
		}
		else
		{
			EndAction(0);
		}
	}

	void FGalon::TongueStep(uint32 Level)
	{
		constexpr int32 WaitingPose = 0x1A;
		const bool bEntered = Sequence.OnEntry(Level, true);
		if (Sequence.Steps()[Level] == 0)
		{
			if (bEntered)
			{
				SetAnimation(WaitingPose);
			}
			if (TongueFrames <= Sequence.Ages()[Level] && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		if (bEntered)
		{
			SetAnimation(TonguePose);
		}
		AttackId = TongueAttack;
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FGalon::CallWraithStep(uint32 Level)
	{
		constexpr int32 CallingPose = 0x15, CalledPose = 0x16;
		const bool bEntered = Sequence.OnEntry(Level, true);
		if (Sequence.Steps()[Level] == 0)
		{
			if (bEntered)
			{
				ChangeAnimation(CallingPose);
			}
			const auto Age = static_cast<int32>(Sequence.Ages()[Level]);
			if (Parameters.Float(Parameter::CallAt) == static_cast<float>(Age))
			{
				SummonWraith();
			}
			if (Parameters.Int(Parameter::CallFrames) <= Age && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		if (bEntered)
		{
			ChangeAnimation(CalledPose);
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	// Its necks underground.

	void FGalon::NecksStep(uint32 Level)
	{
		constexpr int32 DownPose = 0x26, UpPose = 0x27;
		constexpr float NecksShake = 14.0f, NecksFade = 0.94f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(DownPose);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::NecksWait)) <= Sequence.Ages()[Level])
			{
				const int32 Left = HeadsLeft();
				const std::array<FGalonHead*, HeadCount> Weakest = WeakestFirst();
				if (Weakest[0] != nullptr && Weakest[1] != nullptr)
				{
					if (Left == HeadCount)
					{
						RaiseRow(SecondScrewVariant, Parameter::ScrewsFollow, SecondScrewAttack, *Weakest[0]);
					}
					if (1 < Left)
					{
						RaiseRow(ChainVariant, Parameter::ChainsFollow, ChainAttack, *Weakest[1]);
					}
					if (Left == HeadCount)
					{
						RaiseRow(FirstScrewVariant, Parameter::ScrewsFollow, FirstScrewAttack, *Weakest[0]);
					}
				}
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (NecksUnderground(Level + 1))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(UpPose);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
		ShakeAsItSteps(NecksShake, NecksFade);
	}

	void FGalon::RaiseRow(int32 RowVariant, std::size_t First, int32 Attack, const FGalonHead& Of)
	{
		const std::array<float, 2>& Own = Body.Motion.Position;
		const std::array<float, 2> Place{Parameters.Float(First + 2) * FacingX + Own[0], Own[1]};
		auto* Row = Objects != nullptr ? static_cast<FGalonChain*>(Objects->MakeActor(Type, RowVariant, *this, Place, FacingX))
			: nullptr;
		Rows[static_cast<std::size_t>(RowVariant - ChainVariant)] = Row;
		if (Row != nullptr)
		{
			Row->Beast = this;
			Row->HeadNumber = Of.Number();
			Row->Row = {Parameters.Int(First), static_cast<uint32>(Parameters.Int(First + 1)), Parameters.Float(First + 3),
				static_cast<uint32>(Parameters.Int(First + 4)), Attack};
		}
	}

	void FGalon::RaiseDrill()
	{
		// The fewer heads, the larger.
		const int32 Left = HeadsLeft();
		const int32 DrillVariant = Left == 0 ? LargeDrillVariant : LargeDrillVariant + 1 - Left;
		const FRefinedObject& Under = Engaged != nullptr ? *Engaged : *this;
		constexpr float OnTheFloor = 100000.0f;
		const std::array<float, 2> Place{Under.Body.Motion.Position[0] - Parameters.Float(Parameter::DrillBehind) * FacingX,
			OnTheFloor};
		Drill = Objects != nullptr ? static_cast<FGalonDrill*>(Objects->MakeActor(Type, DrillVariant, *this, Place, FacingX))
			: nullptr;
		const FGalonHead* Strongest = WeakestFirst().back();
		if (Drill != nullptr)
		{
			Drill->Beast = this;
			Drill->HeadNumber = Strongest != nullptr ? Strongest->Number() : -1;
		}
	}

	void FGalon::TellRows(FGalonChain::ETold Told)
	{
		for (FGalonChain* Row : Rows)
		{
			if (Row != nullptr)
			{
				Row->Told = Told;
			}
		}
	}

	bool FGalon::NecksUnderground(uint32 Level)
	{
		using ETold = FGalonChain::ETold;
		constexpr uint16 Spread = 0, Brake = 1, Strike = 2, SpreadAgain = 3, Gather = 5, DrawIn = 6;
		const bool bEntered = Sequence.OnEntry(Level, true);
		const auto Over = [this, Level](std::size_t Frames)
		{
			return static_cast<uint32>(Parameters.Int(Frames)) <= Sequence.Ages()[Level];
		};
		switch (Sequence.Steps()[Level])
		{
		case Brake:
			if (bEntered)
			{
				TellRows(ETold::Hold);
				CallGhouls(1, 1);
				CallHaunts(1, 1);
			}
			if (Over(Parameter::NecksBrake))
			{
				Sequence.SetStep(Level, Strike);
			}
			break;
		case Strike:
			if (bEntered)
			{
				RaiseDrill();
			}
			if (Over(Parameter::NecksDrill))
			{
				Sequence.SetStep(Level, DrillsLeft < 1 ? Gather : SpreadAgain);
				if (0 < DrillsLeft)
				{
					--DrillsLeft;
				}
			}
			break;
		case SpreadAgain:
			if (bEntered)
			{
				TellRows(ETold::Turn);
			}
			[[fallthrough]];
		case Spread:
			if (Over(Parameter::NecksSpread))
			{
				Sequence.SetStep(Level, Brake);
			}
			break;
		case Gather:
			if (bEntered)
			{
				TellRows(ETold::Ready);
			}
			if (Over(Parameter::NecksDrawIn))
			{
				Sequence.SetStep(Level, DrawIn);
			}
			break;
		case DrawIn:
			if (bEntered)
			{
				TellRows(ETold::Sink);
			}
			if (Drill == nullptr && std::all_of(Rows.begin(), Rows.end(),
				[](const FGalonChain* Row) { return Row == nullptr || Row->bDone; }))
			{
				return true;
			}
			break;
		default:
			break;
		}
		// One of them all but broken has them all drawn in.
		const auto Breaks = [](const FGalonLimb* Limb)
		{
			return Limb != nullptr && Limb->Appeared() && Limb->HitPoints < 2;
		};
		const uint16 Step = Sequence.Steps()[Level];
		if (Step != Gather && Step != DrawIn && (std::any_of(Rows.begin(), Rows.end(), Breaks) || Breaks(Drill)))
		{
			Sequence.SetStep(Level, Gather);
		}
		return false;
	}
}
