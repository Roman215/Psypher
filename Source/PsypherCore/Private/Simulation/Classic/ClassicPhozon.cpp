#include "Simulation/Classic/ClassicPhozon.h"

#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float NoLength = 1.1920929e-07f;
		constexpr float TrailHalfWidth = 4.0f;
		constexpr uint8 LayerAbove = 6;

		float Length(const std::array<float, 2>& Of) { return std::sqrt(Of[0] * Of[0] + Of[1] * Of[1]); }
	}

	FClassicPhozon::FClassicPhozon(FClassicWorld& InWorld, const FClassicFlags& InFlags, EOf InOf)
		: FClassicActor(InWorld), Flags(InFlags), Of(InOf)
	{
		UntilSearch = static_cast<int32>(InWorld.Random.Next() & 31u);
		// The game draws the wait before its first goal too, and then goes to one at once.
		InWorld.Random.Next();
		bHidden = bNoShadow = true;
		// It may pass the area's ends: they hold bodies, not motes.
		bLeavesArea = true;
		SetLayer(LayerAbove);
		Mote.emplace();
	}

	FClassicPhozon* FClassicPhozon::Come(FClassicWorld& World, const FClassicFlags& Flags, EOf Of, FClassicActor* Under)
	{
		if (Most <= World.CountMotes()) { return nullptr; }
		auto Made = std::make_unique<FClassicPhozon>(World, Flags, Of);
		return static_cast<FClassicPhozon*>(Under != nullptr ? &World.AddTo(*Under, std::move(Made)) : &World.Add(std::move(Made)));
	}

	int32 FClassicPhozon::About(const FClassicWorld& World)
	{
		return static_cast<int32>(std::ranges::count_if(World.Listed(), [](const auto& Actor)
		{
			return Actor->Mote.has_value() && !Actor->bGone && static_cast<const FClassicPhozon&>(*Actor).Part() != IsTaken;
		}));
	}

	void FClassicPhozon::Act()
	{
		constexpr uint32 Life = 3600, LongerWhenEasy = 10800;
		constexpr int32 Dissolving = 32;
		constexpr int32 SoundOfTaking = 0x3F;
		bHidden = bFloats = bNear = true;
		if (Part() == IsTaken)
		{
			if (Begins())
			{
				Rest();
				if (Of == EOf::Fight) { Sounds(SoundOfTaking); }
			}
			// Counted from the step it is first at rest in.
			const int32 Since = Steps() - 1;
			Mote->Opacity = static_cast<float>(Since) * -0.03125f + 1.0f;
			bGone = Dissolving <= Since;
		}
		else
		{
			if (Part() == Appears)
			{
				Mote->Points.fill(Place);
				Mote->Sides.fill({TrailHalfWidth, 0.0f});
				Next();
			}
			Wander();
			// While the lessons are given it does not age.
			if (World.Lessons == nullptr || !World.Lessons->bOn)
			{
				if (Life + (Flags.Word(ClassicWord::Difficulty) == 0 ? LongerWhenEasy : 0) < Age) { bGone = true; }
				else { ++Age; }
			}
		}
		LeaveTrail();
	}

	void FClassicPhozon::Prepare(bool bHeld)
	{
		if (std::exchange(bDrawn, !bHeld)) { ++Mote->Drawn; }
	}

	FClassicActor* FClassicPhozon::FindWell()
	{
		constexpr int32 Between = 31;
		const auto& Cast = World.Listed();
		if (0 < UntilSearch)
		{
			--UntilSearch;
			const auto Kept = std::ranges::find_if(Cast, [this](const auto& Actor) { return Actor == Well; });
			return Kept == Cast.end() ? nullptr : *Kept;
		}
		UntilSearch = Between;
		FClassicActor* Nearest = nullptr;
		float Least = 0.0f;
		for (const auto& Actor : Cast)
		{
			if (!Actor->bDrawsPhozons) { continue; }
			const float Off = Length({GoRound(Actor->Place[0], Place[0], World.Width) - Place[0], Actor->Place[1] - Place[1]});
			if (Nearest == nullptr || Off < Least)
			{
				Nearest = Actor;
				Least = Off;
			}
		}
		Well = Nearest;
		// What it found it makes for even when no longer drawn: the middle of its drawing, or the area's corner without one.
		if (Nearest != nullptr) { Goal = Nearest->Picture.Sprite.Set != nullptr ? Nearest->Middle() : FPoint{}; }
		return Nearest;
	}

	FClassicActor* FClassicPhozon::WhoDraws()
	{
		FClassicActor* Drawn = World.Played;
		if (Drawn == nullptr || !Drawn->bDrawsPhozons || 0 < UntilDrawn) { Drawn = FindWell(); }
		if (0 < UntilDrawn) { --UntilDrawn; }
		return Drawn != nullptr && Drawn->bDrawsPhozons ? Drawn : nullptr;
	}

	FClassicPhozon::FPoint FClassicPhozon::NextGoal()
	{
		constexpr float Ahead = 256.0f, Beside = 128.0f, NearGround = 50.0f, NoEnd = -300.0f;
		Angle = static_cast<float>(World.Random.Next() & 15u) * -1.5707964f / 15.0f + 0.7853982f + Angle;
		FPoint To{Cosf(Angle) * Ahead + Place[0], Place[1]};
		if (Of == EOf::Scene)
		{
			To[1] = Sinf(static_cast<float>(World.Random.Next() & 15u) * 6.2831855f / 15.0f) * Beside + Place[1];
			return To;
		}
		const float Top = World.Bounds ? (*World.Bounds)[1] : NoEnd, Bottom = World.Bounds ? (*World.Bounds)[3] : NoEnd;
		const float Floor = World.Floors.At(World.Within(Place[0])).value_or(0.0f);
		if (Bottom < Place[1] || Floor - Place[1] <= NearGround) { To[1] = Place[1] - Ahead; }
		else if (Top <= Place[1]) { To[1] = Sinf(Angle) * Ahead + Place[1]; }
		else { To[1] = Place[1] + Ahead; }
		return To;
	}

	void FClassicPhozon::Wander()
	{
		constexpr int32 Between = 60;
		constexpr float PullReach = 300.0f, TakeReach = 32.0f, FastestDrawn = 64.0f, FastestAdrift = 32.0f, Fast = 16.0f;
		if (SinceGoal == 0 || Between <= SinceGoal)
		{
			SinceGoal = 0;
			Goal = NextGoal();
		}
		++SinceGoal;

		FClassicActor* Drawn = WhoDraws();
		FPoint Towards = Goal;
		float Pull = 0.01f, Base = 1.0f, Limit = FastestAdrift;
		if (Drawn == nullptr)
		{
			const float Now = Length(Speed);
			if (Fast <= Now)
			{
				const float Slower = Now * 0.9f / Now;
				Speed = {Speed[0] * Slower, Speed[1] * Slower};
			}
		}
		else
		{
			Towards = Drawn->PhozonsGoTo();
			const float Off = Length({Place[0] - Towards[0], Place[1] - Towards[1]});
			const float Share = std::min(0.99f, std::max(0.1f, (PullReach - Off) / PullReach));
			Pull = std::max(0.01f, Share * Share);
			if (0 < UntilDrawn) { Pull *= static_cast<float>(10 - UntilDrawn) / 10.0f; }
			if (Off < TakeReach)
			{
				if (Of == EOf::Fight) { Drawn->TakePhozon(Place); }
				Towards = Place;
				Next();
			}
			Base = 8.0f;
			Limit = std::min(Off, FastestDrawn);
		}
		const FPoint Way{Towards[0] - Place[0], Towards[1] - Place[1]};
		const float Off = Length(Way);
		FPoint Wish{};
		if (NoLength <= Off)
		{
			const float Rate = (Length(Speed) + Base) / Off;
			Wish = {Way[0] * Rate, Way[1] * Rate};
		}
		Speed = {Pull * Wish[0] + (1.0f - Pull) * Speed[0], Pull * Wish[1] + (1.0f - Pull) * Speed[1]};
		const float Now = Length(Speed);
		if (Limit < Now)
		{
			const float Held = NoLength <= Now ? Limit / Now : 0.0f;
			Speed = {Speed[0] * Held, Speed[1] * Held};
		}
		if (JustStood()) { Speed[1] = -std::fabs(Speed[1]); }
	}

	void FClassicPhozon::LeaveTrail()
	{
		constexpr float Out = 600.0f;
		const bool bWasFar = bFar;
		bFar = Out <= std::fabs(Place[0] - World.Camera[0]);
		Mote->bShown = !bFar;
		if (bFar) { return; }
		if (bWasFar)
		{
			Mote->Points.fill(Place);
			Mote->Sides.fill(Speed);
		}
		const FPoint Ahead{Speed[0] + Place[0], Speed[1] + Place[1]};
		if ((Steps() & 1) == 0)
		{
			std::ranges::copy_backward(Mote->Points.begin(), Mote->Points.end() - 1, Mote->Points.end());
			std::ranges::copy_backward(Mote->Sides.begin(), Mote->Sides.end() - 1, Mote->Sides.end());
			const float Now = Length(Speed);
			const float Across = NoLength <= Now ? TrailHalfWidth / Now : 0.0f;
			Mote->Sides[0] = {-(Speed[1] * Across), Speed[0] * Across};
		}
		Mote->Points[0] = Ahead;
	}
}
