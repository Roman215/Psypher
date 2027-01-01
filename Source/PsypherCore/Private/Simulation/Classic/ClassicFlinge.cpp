#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <array>
#include <cmath>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/** A flinge: it sinks, swaying, until she is near, then after her to touch her; whatever it touches, or touches it, ends it. */
	class FClassicFlinge final : public FClassicFoe
	{
	public:
		FClassicFlinge(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant)
			: FClassicFoe(World, Flags, Flinges[0]), Variant(InVariant)
		{
			constexpr uint8 LayerOverAll = 5;
			ShadeIcon({1.0f, 64.0f / 255.0f, 64.0f / 255.0f, 1.0f});
			Play(Floats);
			SwaysFrom[0] = Draw() % 360 + 90;
			SwaysFrom[1] = Draw() % 360;
			SetLayer(LayerOverAll);
			SetMeets(PlayersBody, FoesBody);
			// It throws no shadow but a light.
			ShadowOf = {{0x00, 0xA0, 0xFB}, 0x20, true};
		}

	private:
		enum EPart : uint8 { Comes, Sways, GoesForHer, IsStruck = 4, IsSpent };
		enum EShows : int32 { Floats = 0x59, Moves, Bursts, Appears, IsFrozen };
		static constexpr float Radian = 0.017453292f;
		/** It goes for her once she is so near, and lets her be once she is farther. */
		static constexpr float NoticesWithin = 400.0f;

		EComes ComesBy() const override { return EComes::FromAbove; }
		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter*) override { Enter(IsStruck); }
		void HasMet(FClassicCharacter&) override { Enter(IsSpent); }
		void ShowsFrozen() override { Play(IsFrozen); }
		bool TellsResisting() const override { return false; }

		void Sway();
		void GoForHer();
		/** Beside her, or one time in five, when she is near, right at her. */
		void PicksSpot();

		int32 Variant = 0;
		/** Where in its swaying it began, across and down (degrees). */
		std::array<int32, 2> SwaysFrom{};
		/** The spot it goes for, from her middle. */
		FPoint Beside{};
	};

	void FClassicFlinge::Do()
	{
		constexpr float Slows = 0.1f, Fast = 1.5f;
		Stance.bPassesThrough = bNear = true;
		StrikeWith(FlingeTouch[0]);
		if (Part() == Sways || Part() == GoesForHer)
		{
			Play(std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]) <= Fast ? Floats : Moves);
		}
		if (bStands && Part() != IsSpent) { Enter(IsSpent); }
		Face(Speed[0]);
		if (Part() == Comes)
		{
			Slow(Slows);
			Hover(Slows);
			if (Begins()) { Play(Appears); }
			if (AnimationOver()) { Enter(Sways); }
		}
		if (Part() == Sways) { Sway(); }
		if (Part() == GoesForHer) { GoForHer(); }
		if (Part() == IsStruck || Part() == IsSpent)
		{
			if (Begins()) { Play(Bursts); }
			if (!AnimationOver()) { return; }
			if (Part() == IsStruck && Variant == 0) { LetPhozonsGo(1, 0, Place); }
			bGone = true;
		}
	}

	void FClassicFlinge::Sway()
	{
		constexpr int32 FasterDown = 3;
		if (Begins()) { Play(Floats); }
		if (OffHer() <= NoticesWithin) { return Enter(GoesForHer); }
		Speed[0] = Sinf(static_cast<float>(SwaysFrom[0] + Steps()) * Radian);
		// Never up: left alone it sinks to the ground, and its end.
		Speed[1] = std::fabs(Sinf(static_cast<float>(SwaysFrom[1] + Steps() * FasterDown) * Radian));
	}

	void FClassicFlinge::PicksSpot()
	{
		constexpr float Near = 150.0f;
		constexpr int32 AtHerOnceIn = 5, HalfRound = 180, Nearest = 100, Span = 100;
		if (IsWithin(Near, Near) && Draw() % AtHerOnceIn == 0)
		{
			Beside = {};
			return;
		}
		const float Way = static_cast<float>(Draw() % HalfRound - HalfRound) * Radian;
		const float Off = static_cast<float>(Draw() % Span + Nearest);
		Beside = {Cosf(Way) * Off, Sinf(Way) * Off};
	}

	void FClassicFlinge::GoForHer()
	{
		constexpr int32 PushesFor = 0x78, KeepsAtItFor = 0xF1, AnewOnceIn = 5;
		constexpr float Pushed = 0.1f, Most = 3.0f, Slows = 0.1f, OverGround = 30.0f, Rises = -0.5f;
		if (Begins()) { PicksSpot(); }
		AimsAtHer();
		Goal = {Goal[0] + Beside[0], Goal[1] + Beside[1]};
		if (Steps() < PushesFor) { FliesToGoal(Pushed, Most); }
		else if (Steps() < KeepsAtItFor)
		{
			FliesToGoal(0.0f, Most);
			if (Slow(Slows))
			{
				if (Hover(Slows) && NoticesWithin < OffHer()) { Enter(Sways); }
				if (Draw() % AnewOnceIn == 0) { Enter(GoesForHer); }
			}
		}
		else { Enter(GoesForHer); }
		if (-OverGround < Place[1] - Ground) { Lift(Rises); }
	}

	std::unique_ptr<FClassicFoe> MakeClassicFlinge(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicFlinge>(World, Flags, Variant);
	}
}
