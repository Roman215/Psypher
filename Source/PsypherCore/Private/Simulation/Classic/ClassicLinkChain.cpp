#include "Simulation/Classic/ClassicLinkChain.h"

#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicTurning.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		using ClassicTurning::Pi;
		using ClassicTurning::Turned;
		using FPoint = FClassicActor::FPoint;
		using FCorners = std::array<FPoint, 4>;

		/** From one link on to the next: as they go straight, and by its length as they turn. */
		constexpr float StraightOn = 50.0f, ShortOn = 23.0f, LongOn = 46.0f;
		/** So near the goal is reached; nearer than so a short link does. */
		constexpr float ByGoal = 50.0f, ShortWithin = 25.0f;
		constexpr int32 StraightAfterStraight = 2, StraightAfterTurn = 3, StraightBetween = 1;
		/** Where a link lies, from its place and along it; the last one, and what is seen of its shaft. */
		constexpr FCorners LinkBox{{{0.0f, -5.0f}, {53.0f, -5.0f}, {53.0f, 5.0f}, {0.0f, 5.0f}}};
		constexpr FCorners TipBox{{{-10.0f, -20.0f}, {64.0f, -37.0f}, {64.0f, 37.0f}, {-10.0f, 20.0f}}};
		constexpr FCorners ShaftBox{{{0.0f, -10.0f}, {44.0f, -10.0f}, {44.0f, 10.0f}, {0.0f, 10.0f}}};

		/** In its picture, 64 across and down: a link two ways round, long or short; the tip, and its shaft. */
		constexpr FCorners LongSeen[2]{{{{0.0f, 63.0f}, {0.0f, 12.0f}, {9.0f, 12.0f}, {9.0f, 63.0f}}},
			{{{0.0f, 12.0f}, {0.0f, 63.0f}, {9.0f, 63.0f}, {9.0f, 12.0f}}}};
		constexpr FCorners ShortSeen[2]{{{{10.0f, 63.0f}, {10.0f, 36.0f}, {19.0f, 36.0f}, {19.0f, 63.0f}}},
			{{{10.0f, 36.0f}, {10.0f, 63.0f}, {19.0f, 63.0f}, {19.0f, 36.0f}}}};
		constexpr FCorners TipSeen{{{20.0f, 30.0f}, {54.0f, 30.0f}, {54.0f, 63.0f}, {20.0f, 63.0f}}};
		constexpr FCorners ShaftSeen{{{53.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 20.0f}, {53.0f, 20.0f}}};

		constexpr std::array<uint8, 3> TrailColour{255, 0, 0};
		constexpr uint8 TrailSeen = 0x7F;
		constexpr float TrailHalfWidth = 5.0f;
		constexpr int32 TrailInterval = 3;

		FCorners Placed(const FCorners& Of, const FPoint& At, float Angle)
		{
			FCorners Out;
			std::ranges::transform(Of, Out.begin(), [&](const FPoint& Corner)
			{
				const FPoint Off = Turned(Corner, Angle);
				return FPoint{Off[0] + At[0], Off[1] + At[1]};
			});
			return Out;
		}
	}

	FClassicLinkChain::FClassicLinkChain(FClassicWorld& InWorld, FClassicCharacter& InHer, std::weak_ptr<const void> InPresence, const FClassicArt& Art)
		: FClassicActor(InWorld), Her(InHer), Presence(std::move(InPresence))
	{
		bBody = false;
		bNoShadow = true;
		Place = Her.Place;
		Strip.emplace();
		Strip->Picture = Art.Picture;
		Trail.emplace();
		Trail->Colour = TrailColour;
		Trail->Opacity = TrailSeen;
		Trail->Interval = TrailInterval;
		Trail->HalfWidth = TrailHalfWidth;
	}

	void FClassicLinkChain::MovesWith(const FPoint& Hand)
	{
		const FPoint By{Hand[0] - Place[0], Hand[1] - Place[1]};
		const auto Moves = [&By](FPoint& Each)
		{
			Each[0] += By[0];
			Each[1] += By[1];
		};
		for (FLink& Link : Links) { Moves(Link.At); }
		for (FPoint& Point : Trail->Points) { Moves(Point); }
		Place = Hand;
	}

	void FClassicLinkChain::ForgetGoals()
	{
		Goals.clear();
		Met.clear();
		Reached = 0;
	}

	bool FClassicLinkChain::IsNearGoal(const FPoint& At, const FPoint& Goal) const
	{
		const float Across = Goal[0] - At[0], Down = Goal[1] - At[1];
		return std::sqrt(Across * Across + Down * Down) < ByGoal;
	}

	bool FClassicLinkChain::GoesStraight()
	{
		if (IsFull()) { return true; }
		FLink New{Place, Side < 0.0f ? Pi : 0.0f};
		if (!Links.empty())
		{
			const FLink& Last = Links.back();
			const FPoint On = Turned({StraightOn, 0.0f}, Last.Angle);
			New = {{Last.At[0] + On[0], Last.At[1] + On[1]}, Last.Angle};
		}
		Links.push_back(New);
		return !Goals.empty() && IsNearGoal(New.At, Reached < Goals.size() ? Goals[Reached] : FPoint{});
	}

	bool FClassicLinkChain::TurnsToGoal(const FPoint& Goal)
	{
		if (IsFull()) { return true; }
		const FLink& Last = Links.back();
		const FPoint On = Turned({Last.bShort ? ShortOn : LongOn, 0.0f}, Last.Angle);
		FLink New{{Last.At[0] + On[0], Last.At[1] + On[1]}, Last.Angle};
		const FPoint Way{Goal[0] - New.At[0], Goal[1] - New.At[1]};
		New.Angle += ClassicTurning::Between(On, Way);
		New.bShort = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]) < ShortWithin;
		Links.push_back(New);
		return IsNearGoal(New.At, Goal);
	}

	void FClassicLinkChain::FindGoals()
	{
		FClassicActor* Nearest = nullptr;
		float Least = Boundless;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* const Each = Actor->AsCharacter();
			const FClassicFoe* const Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe == nullptr || Foe->bGone || !Foe->IsFoes() || Foe->IsChest()) { continue; }
			if (0.0f <= Her.Side ? Foe->Place[0] < Her.Place[0] : Her.Place[0] < Foe->Place[0]) { continue; }
			const float Across = Place[0] - World.Around(Foe->Place[0]), Down = Place[1] - Foe->Place[1];
			const float Off = std::sqrt(Across * Across + Down * Down);
			if (Off < Least && std::ranges::find(Met, Actor) == Met.end())
			{
				Nearest = Actor;
				Least = Off;
			}
		}
		if (Nearest == nullptr) { return; }
		Met.push_back(Nearest);
		FPoint Middle = Nearest->Middle();
		const auto Beside = [this] { return static_cast<float>(static_cast<int32>(World.Random.Next() & 0x1F) - 0x10); };
		Middle[0] += Beside();
		Middle[1] += Beside();
		Goals.push_back(Middle);
	}

	void FClassicLinkChain::Grows()
	{
		if (Links.size() < 2 || Goals.size() <= Reached || GoesOnFor != 0)
		{
			if (0 < GoesOnFor) { --GoesOnFor; }
			if (GoesStraight())
			{
				++Reached;
				GoesOnFor = StraightAfterStraight;
			}
		}
		else
		{
			FPoint& Goal = Goals[Reached];
			Goal[0] = World.Around(Goal[0]);
			const bool bThere = TurnsToGoal(Goal);
			if (bThere) { ++Reached; }
			GoesOnFor = bThere ? StraightAfterTurn : StraightBetween;
		}
		if (Goals.size() <= Reached) { FindGoals(); }
	}

	void FClassicLinkChain::Lays()
	{
		for (FLink& Link : Links)
		{
			const bool bLast = &Link == &Links.back();
			Link.Box = Placed(bLast ? TipBox : LinkBox, Link.At, Link.Angle);
			if (bLast) { Link.Tip = Placed(ShaftBox, Link.At, Link.Angle); }
			World.Strikes.Lay(FClassicOutline::Of(Link.Box), Her, ClassicBox::Blow);
		}
	}

	void FClassicLinkChain::Act()
	{
		if (Presence.expired())
		{
			bGone = true;
			return;
		}
		// A blow that holds her still holds it with her, though it is no body.
		if (World.IsHalted()) { return CountAnew(static_cast<uint16>(Steps() - 1)); }
		Layer = static_cast<uint8>(Her.Layer - 1);
		if (Her.State() != WhileShe)
		{
			ForgetGoals();
			Links.clear();
			if (State() != Hangs) { SetState(Hangs); }
			return;
		}
		if (State() == GoesOut) { Grows(); }
		else if (State() == ComesBack && !Links.empty())
		{
			Links.pop_back();
			if (Links.empty()) { ForgetGoals(); }
		}
		Lays();
	}

	void FClassicLinkChain::Prepare(bool)
	{
		std::vector<FClassicStrip::FQuad>& Quads = Strip->Quads;
		Quads.clear();
		// Seen by turns two ways round, the one from her hand on, the other back to it.
		const bool bOther = (Steps() & 2) != 0 && !IsFull();
		const auto Sees = [&](const FLink& Link)
		{
			if (&Link != &Links.back())
			{
				Quads.push_back({Link.Box, (Link.bShort ? ShortSeen : LongSeen)[bOther ? 1 : 0], false});
				return;
			}
			Quads.push_back({Link.Box, TipSeen, true});
			Quads.push_back({Link.Tip, ShaftSeen, false});
		};
		if (bOther) { std::ranges::for_each(Links, Sees); }
		else { std::for_each(Links.rbegin(), Links.rend(), Sees); }
		const bool bTrails = State() != Hangs && !Links.empty();
		Trail->Follow(bTrails, bTrails ? std::optional(Links.back().At) : std::nullopt, Layer);
	}
}
