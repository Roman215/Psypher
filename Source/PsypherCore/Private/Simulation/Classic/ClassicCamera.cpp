#include "Simulation/Classic/ClassicCamera.h"

#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPlayer.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Arrived = 0.2f;
		/** What each step of speeding up leaves of the steps it still takes. */
		constexpr float Quickening = 0.9f;

		float AtLeastOne(int32 Number) { return Number < 1 ? 1.0f : static_cast<float>(Number); }
		float Quicker(float Steps) { return std::max(1.0f, Steps * Quickening); }
		float Distance(const std::array<float, 2>& From, const std::array<float, 2>& To)
		{
			const float X = From[0] - To[0], Y = From[1] - To[1];
			return std::sqrt(X * X + Y * Y);
		}
	}

	FClassicCamera::FClassicCamera(FClassicWorld& InWorld) : FClassicActor(InWorld)
	{
		Name = "camera";
		bBody = false;
		bKeepsPlace = bGoesOnHeld = true;
		Layer = InWorld.GroundLayer;
	}

	std::span<const FClassicCommand> FClassicCamera::Commands() const
	{
		static constexpr FClassicCommand All[] = {{"MOVE", Moves, false, false}, {"MOVE2", MovesEasing, false, false},
			{"SCALE2", MovesEasing, false, false}, {"FIXROT", Drifts, false, false}, {"FIXROT_SCALE2", Drifts, false, false}};
		return All;
	}

	void FClassicCamera::Rest()
	{
		MoveEase = ZoomEase = EEase::Over;
		ZoomPace = DriftWish = Drift = 0.0f;
		DriftSpeedsUp = 1.0f;
	}

	void FClassicCamera::Shake(ECameraShakeAxis Axis, const FCameraShakeWave& Wave)
	{
		(Axis == ECameraShakeAxis::Horizontal ? Shakes[0].Across : Shakes[0].Down) = Wave;
	}

	void FClassicCamera::Damp(ECameraShakeAxis Axis, float Decay, int32 Steps)
	{
		FCameraShakeWave& Wave = Axis == ECameraShakeAxis::Horizontal ? Shakes[0].Across : Shakes[0].Down;
		Wave.Decay = Decay;
		Wave.Ticks = Steps;
	}

	void FClassicCamera::ShakeToo(const FCameraShakeWave& Wave)
	{
		const auto Free = std::ranges::find_if_not(Shakes, &FShaking::Lasts);
		if (Free != Shakes.end()) { Free->Down = Wave; }
	}

	void FClassicCamera::StopShaking() { Shakes = {}; }

	void FClassicCamera::Steady()
	{
		for (FShaking& Each : Shakes) { Each.Down = {}; }
	}

	void FClassicCamera::LookTo(const FClassicLook& Look)
	{
		LooksTo = Look;
		ShareOfWay = Look.Share;
		bLooksAhead = bLooksAhead || Look.bOwnSize;
	}

	void FClassicCamera::Act()
	{
		Place[0] += std::exchange(World.CameraPushed, 0.0f);
		if (Left)
		{
			GoAside();
			Look();
			return;
		}
		switch (State())
		{
		case Idle:
			if (World.Guide != nullptr) { World.Guide->LeadsCamera(Place, Zoom); }
			else if (Leader != nullptr) { Follow(); }
			break;
		case Moves: StepMove(); break;
		case MovesEasing: StepEasing(); break;
		case Drifts: StepDrift(); break;
		case InScene:
			MoveEase = ZoomEase = EEase::Over;
			ZoomPace = 0.0f;
			Stop();
			break;
		default: break;
		}
		Look();
	}

	FClassicCamera::FFoesAbout FClassicCamera::FoesAbout(float X) const
	{
		constexpr int32 AsBoss = 10;
		FFoesAbout About;
		int32 Lives = 0;
		for (const auto& Each : World.Listed())
		{
			const FClassicCharacter* const Fights = Each->AsCharacter();
			if (Fights == nullptr || Fights == Leader || Fights->IsOfNoKind() || Fights->WhoseSide() != EClassicTeam::Foe) { continue; }
			const float Its = World.Around(Fights->Place[0]);
			const int32 Life = Fights->MostLife() * (Fights->AsFoe() != nullptr && Fights->AsFoe()->bBoss ? AsBoss : 1);
			About.Distance += std::fabs(Its - X) * static_cast<float>(Life);
			Lives += Life;
			About.bLeft = About.bLeft || Its < X;
			About.bRight = About.bRight || X < Its;
		}
		if (0 < Lives) { About.Distance = About.Distance / static_cast<float>(Lives); }
		return About;
	}

	std::array<float, 2> FClassicCamera::Ends()
	{
		constexpr std::array Any{0.1f, 1000000.0f}, Usual{1.0f, 2.0f}, WhereBossesAre{0.66f, 2.0f};
		// While the story is told an area has no ends, but for one.
		constexpr int32 HasEndsInStory = 6;
		if (World.Fight == nullptr) { return Any; }
		if (World.bTellsStory) { return World.Area == HasEndsInStory ? Usual : Any; }
		if (World.Area == ClassicArea::Quaking)
		{
			constexpr uint32 Between = 1800;
			constexpr FCameraShakeWave Quake{0.0f, 8.0f, 8.0f, 1.0f, 300};
			if (Asked++ % Between == 0) { ShakeToo(Quake); }
		}
		switch (World.Area)
		{
		case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19: return WhereBossesAre;
		case ClassicArea::Groundless: return {0.001f, 999.0f};
		case 40: return {0.8f, 0.8f};
		default: return Usual;
		}
	}

	void FClassicCamera::KeepZoom()
	{
		const auto [Least, Greatest] = Ends();
		Zoom = Least <= Zoom ? std::min(Zoom, Greatest) : Least;
	}

	void FClassicCamera::Follow()
	{
		constexpr float Ahead = 80.0f, AheadOfBow = 160.0f, Over = 120.0f, OverGround = 120.0f;
		/** The foes are to be within so much of the middle, on one side or on both, but it never shows her smaller than half. */
		constexpr float OnOneSide = 300.0f, OnBoth = 400.0f, Smallest = 0.5f;
		/** What each step takes of the way there, and the most it goes on the screen; then how far it may be from them on it. */
		constexpr float Share = 0.05f, Most = 6.0f, Closer = 0.03f;
		constexpr float MostAcross = 300.0f, MostAbove = 124.0f, MostBelow = 74.0f;

		const bool bAtHome = World.Fight != nullptr && World.Fight->IsAtHome();
		const FPoint At{World.Around(Leader->Place[0]), Leader->Place[1]};
		// Into a battle it comes right with them.
		if (Begins() && (bAtHome || (World.Fight != nullptr && World.Fight->AreDoorsOpen()))) { Off = {Place[0] - At[0], Place[1] - At[1]}; }
		const float Before = 1.0f / Zoom;
		const FClassicPlayer* const Player = World.Played != nullptr ? World.Played->AsPlayer() : nullptr;
		const bool bShoots = Player != nullptr && Player->HasShots();
		const float Beside = Before * (bShoots ? AheadOfBow : Ahead);
		FPoint Wished{At[0] + Beside * Leader->Side, Leader->JustStood() || (Leader->bStands && 0.0f <= Leader->Speed[1]) ? At[1] + Before * -Over : At[1]};
		float ZoomWished = 1.0f;
		const FFoesAbout Foes = std::exchange(bLooksAhead, false) || bAtHome ? FFoesAbout{} : FoesAbout(At[0]);
		if (Foes.bLeft || Foes.bRight)
		{
			const bool bAbout = Foes.bLeft && Foes.bRight;
			Wished[0] = bAbout ? At[0] : Foes.bLeft ? At[0] - Beside : At[0] + Beside;
			if (0.0f < Foes.Distance) { ZoomWished = std::max(Smallest, std::min(1.0f, (bAbout ? OnBoth : OnOneSide) / Foes.Distance)); }
		}
		if (LooksTo) { Wished = {World.Around(LooksTo->At[0]), LooksTo->At[1]}; }
		if (LooksAcross) { Wished[0] = World.Around(*LooksAcross); }
		ZoomWished = std::max(Ends()[0], ZoomWished);
		ZoomWished = std::min(Ends()[1], ZoomWished);
		Zoom = ZoomWished * Closer + Zoom * (1.0f - Closer);
		const float Inverse = 1.0f / Zoom;
		for (std::size_t I = 0; I < 2; ++I)
		{
			const float To = Wished[I] - At[I], Step = To * Share + Off[I] * (1.0f - Share) - Off[I];
			const bool bAtOnce = LooksTo || (I == 0 && LooksAcross);
			Off[I] = bAtOnce ? To : Off[I] + std::min(std::max(Step, -Most * Inverse), Most * Inverse);
		}
		LooksAcross.reset();
		const std::optional<FClassicLook> Look = std::exchange(LooksTo, std::nullopt);
		float X = At[0] + Off[0], Y = At[1] + Off[1];
		if (!Look || !Look->bAnywhere)
		{
			X = std::min(std::max(X, At[0] - MostAcross * Inverse), At[0] + MostAcross * Inverse);
			Y = std::min(std::max(Y, At[1] - MostAbove * Inverse), At[1] + MostBelow * Inverse);
			if (const std::optional<float> Under = GroundAt(Y)) { Y = std::min(Y, *Under - OverGround); }
		}
		if (std::exchange(bHoldsHeight, false)) { Y = Place[1]; }
		if (1.0f <= ShareOfWay)
		{
			Place = {X, Y};
			return;
		}
		constexpr float MoreEach = 0.05f;
		Place = {X * ShareOfWay + (1.0f - ShareOfWay) * Place[0], Y * ShareOfWay + (1.0f - ShareOfWay) * Place[1]};
		ShareOfWay += MoreEach;
	}

	std::optional<float> FClassicCamera::GroundAt(float Height) const
	{
		constexpr float NoFeet = -1000000.0f;
		const float X = World.Within(Place[0]);
		const std::optional<float> Floor = World.Floors.At(X);
		const auto Top = World.Solids.Beneath(X, Height, NoFeet, ClassicBox::Solid, nullptr, Floor);
		if (!Top) { return Floor; }
		// What Onyx has about him, or who is of no kind, is no ground to it, and hides the area's from it.
		const FClassicFoe* const Of = Top->Of->AsFoe();
		const bool bNone = Top->Of->IsOfNoKind() || (Of != nullptr && (Of->Kind() == ClassicFoeKinds::Onyx || Of->Kind() == ClassicFoeKinds::OnyxThing));
		return bNone ? std::nullopt : std::optional(Top->Height);
	}

	void FClassicCamera::KeepWithinBounds()
	{
		/** Half of what is seen, at its own size. */
		constexpr FPoint Half{400.0f, 224.0f};
		if (!Bounds || bFree) { return; }
		for (std::size_t I = World.bGoesRound ? 1 : 0; I < 2; ++I)
		{
			const float Reach = Half[I] / Zoom;
			if (Place[I] - Reach < (*Bounds)[I]) { Place[I] = (*Bounds)[I] + Reach; }
			if ((*Bounds)[I + 2] < Place[I] + Reach) { Place[I] = (*Bounds)[I + 2] - Reach; }
		}
	}

	FClassicSight FClassicCamera::SightOf(float Across, float Beside) const
	{
		constexpr float Usual = FClassicSight::Usual;
		const float X = World.View[0];
		if (World.bGoesRound)
		{
			// Who stands there does so no farther than half a round from the view.
			const float Shown = std::clamp(World.Width * Zoom, Usual, std::max(Usual, Across)), Most = std::max(0.0f, (World.Width - Shown / Zoom) * 0.5f);
			return {X + std::clamp(Beside, -Most, Most), Shown};
		}
		if (!Bounds || bFree) { return {X + Beside, std::max(Usual, Across)}; }
		const float There = ((*Bounds)[2] - (*Bounds)[0]) * Zoom, Shown = std::clamp(There, Usual, std::max(Usual, Across));
		if (Shown <= Usual && (Beside == 0.0f || There <= Usual)) { return {X, Usual}; }
		// Its shaking goes on at the ends as well.
		const float Reach = Shown * 0.5f / Zoom, Shaking = X - World.Camera[0];
		return {std::clamp(World.Camera[0] + Beside, (*Bounds)[0] + Reach, std::max((*Bounds)[0] + Reach, (*Bounds)[2] - Reach)) + Shaking, Shown};
	}

	void FClassicCamera::StepMove()
	{
		if (Begins())
		{
			const float Time = static_cast<float>(Key.Length + 1);
			Speed = {(World.Around(Key.Values[0]) - Place[0]) / Time, (Key.Values[1] - Place[1]) / Time};
		}
		if (Key.Length < Steps())
		{
			Stop();
			SetState(InScene);
			return;
		}
		Place[0] += Speed[0];
		Place[1] += Speed[1];
	}

	void FClassicCamera::BeginZoom()
	{
		ZoomEase = EEase::Away;
		ZoomGoal = static_cast<float>(Key.Integers[0]) / 100.0f;
		if (!(0.0f < ZoomGoal)) { ZoomGoal = 1.0f; }
		ZoomWish = ZoomGoal - Zoom;
		if (Key.Length != 0) { ZoomWish = ZoomWish / static_cast<float>(Key.Length); }
		ZoomSpeedsUp = AtLeastOne(Key.Integers[1]);
		ZoomSlowsDown = AtLeastOne(Key.Integers[2]);
	}

	void FClassicCamera::StepEasing()
	{
		if (Begins())
		{
			if (Key.Command == "MOVE2")
			{
				MoveEase = EEase::Away;
				Goal = {World.Around(Key.Values[0]), Key.Values[1]};
				Wish = {};
				if (Key.Length != 0)
				{
					const float Share = 1.0f / static_cast<float>(Key.Length);
					Wish = {(Goal[0] - Place[0]) * Share, (Goal[1] - Place[1]) * Share};
				}
				SpeedsUp = AtLeastOne(Key.Integers[0]);
				SlowsDown = AtLeastOne(Key.Integers[1]);
			}
			else { BeginZoom(); }
		}
		if (MoveEase == EEase::Away)
		{
			Goal[0] = World.Around(Goal[0]);
			if (std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]) * SlowsDown <= Distance(Place, Goal))
			{
				for (std::size_t I = 0; I < 2; ++I) { Speed[I] += (Wish[I] - Speed[I]) * (1.0f / SpeedsUp); }
				SpeedsUp = Quicker(SpeedsUp);
			}
			else { MoveEase = EEase::Near; }
		}
		if (MoveEase == EEase::Near)
		{
			Goal[0] = World.Around(Goal[0]);
			const float Share = 1.0f / SlowsDown;
			Speed = {(Goal[0] - Place[0]) * Share, (Goal[1] - Place[1]) * Share};
			if (Distance(Place, Goal) < Arrived)
			{
				Stop();
				Place = Goal;
				MoveEase = EEase::Over;
			}
		}
		Place[0] += Speed[0];
		Place[1] += Speed[1];
		StepZoom();
		if (MoveEase == EEase::Over && ZoomEase == EEase::Over) { SetState(InScene); }
	}

	void FClassicCamera::StepZoom()
	{
		if (ZoomEase == EEase::Away)
		{
			if (std::fabs(ZoomGoal - Zoom) < std::fabs(ZoomPace * ZoomSlowsDown)) { ZoomEase = EEase::Near; }
			else
			{
				ZoomPace += (ZoomWish - ZoomPace) / ZoomSpeedsUp;
				ZoomSpeedsUp = Quicker(ZoomSpeedsUp);
			}
		}
		if (ZoomEase == EEase::Near)
		{
			if (0.0f <= ZoomPace ? ZoomGoal <= Zoom : Zoom <= ZoomGoal)
			{
				Zoom = ZoomGoal;
				ZoomEase = EEase::Over;
			}
			ZoomPace = (ZoomGoal - Zoom) / ZoomSlowsDown;
		}
		Zoom += ZoomPace;
	}

	void FClassicCamera::StepDrift()
	{
		const FPoint Before = Place;
		if (Begins())
		{
			if (Key.Command == "FIXROT")
			{
				DriftWish = std::bit_cast<float>(Key.Integers[0]);
				DriftSpeedsUp = std::bit_cast<float>(Key.Integers[1]);
			}
			else { BeginZoom(); }
		}
		if (DriftSpeedsUp < 1.0f) { DriftSpeedsUp = 1.0f; }
		Drift += (DriftWish - Drift) / DriftSpeedsUp;
		Place[0] = Drift + Place[0];
		StepZoom();
		for (const auto& Other : World.Listed())
		{
			if (Other == this) { continue; }
			Other->Place[0] = Place[0] - Before[0] + Other->Place[0];
			Other->Place[1] = Place[1] - Before[1] + Other->Place[1];
		}
	}

	void FClassicCamera::LookAside(const FPoint& At, float Share)
	{
		if (!Left) { Left = Place; }
		Aside = At;
		ShareAside = Share;
		bGoesBack = false;
	}

	void FClassicCamera::LookBack()
	{
		if (!Left) { return; }
		Aside = *Left;
		bGoesBack = true;
	}

	bool FClassicCamera::LooksBack()
	{
		if (bGoesBack) { EndAside(); }
		else { LookBack(); }
		return !Left;
	}

	void FClassicCamera::GoAside()
	{
		Place = {World.Around(Place[0]) * (1.0f - ShareAside) + World.Around(Aside[0]) * ShareAside, Place[1] * (1.0f - ShareAside) + Aside[1] * ShareAside};
	}

	void FClassicCamera::StepAside()
	{
		if (!Left) { return; }
		GoAside();
		if (World.bGoesRound) { Place[0] = World.Within(Place[0]); }
		KeepZoom();
		KeepWithinBounds();
		World.Camera = Place;
		World.Zoom = Zoom;
		World.View = {Place[0] + Shaken[0], Place[1] + Shaken[1]};
	}

	void FClassicCamera::EndAside()
	{
		if (!Left) { return; }
		Place = *Left;
		Left.reset();
		bGoesBack = false;
		if (Leader != nullptr) { Off = {Place[0] - World.Around(Leader->Place[0]), Place[1] - Leader->Place[1]}; }
	}

	void FClassicCamera::Look()
	{
		const float Before = std::exchange(Place[0], World.bGoesRound ? World.Within(Place[0]) : Place[0]);
		World.CameraWentRound = Place[0] == Before ? 0.0f : std::copysign(World.Width, Place[0] - Before);
		Shaken = {};
		for (FShaking& Each : Shakes)
		{
			Each.Across.Step();
			Each.Down.Step();
			if (!Each.Lasts()) { continue; }
			if (Each.Across.Position != 0.0f) { Shaken[0] = Each.Across.Position; }
			if (Each.Down.Position != 0.0f) { Shaken[1] = Each.Down.Position; }
		}
		if (0 < TremblesFor && (TremblesFor-- & 1) == 0)
		{
			World.Random.Next();
			World.Random.Next();
		}
		KeepZoom();
		KeepWithinBounds();
		World.Camera = Place;
		World.Zoom = Zoom;
		StepJolt();
		World.View = {Place[0] + Shaken[0] + Jolted[0], Place[1] + Shaken[1] + Jolted[1]};
	}

	void FClassicCamera::StepJolt()
	{
		if (JoltStep < 0) { return; }
		/** Two steps to the left, two up, two to the right, and four down, each half of what was plus so much. */
		struct FPush
		{
			std::size_t Axis;
			float By;
		};
		constexpr FPush ToLeft{0, -3.0f}, Rise{1, -6.0f}, ToRight{0, 3.0f}, Sink{1, 6.0f};
		constexpr std::array Pushes{ToLeft, ToLeft, Rise, Rise, ToRight, ToRight, Sink, Sink, Sink, Sink};
		if (static_cast<std::size_t>(JoltStep) == Pushes.size())
		{
			JoltStep = -1;
			Jolted = {};
			return;
		}
		const FPush& Now = Pushes[static_cast<std::size_t>(JoltStep++)];
		Jolted[Now.Axis] = Jolted[Now.Axis] * 0.5f + Now.By;
	}
}
