#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/** A burning: a flame that rises until she is near, then flies about her to touch her; whatever it touches, or touches it, ends it. */
	class FClassicBurning final : public FClassicFoe
	{
	public:
		FClassicBurning(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant) : FClassicFoe(World, Flags, Burnings[0]), Variant(InVariant)
		{
			constexpr uint8 LayerOverAll = 5;
			// Its art looks left.
			bOtherWay = bHidesLife = true;
			ShadeIcon({1.0f, 32.0f / 255.0f, 32.0f / 255.0f, 1.0f});
			SetLayer(LayerOverAll);
			SetMeets(PlayersBody, FoesBody);
		}

	private:
		enum EPart : uint8 { Comes, Rises, GoesForHer, Turns, IsStruck = 5, IsSpent };
		enum EShows : int32 { Rising = 0x5E, SetsOff, Flying, SlowsAgain, Turning, GoesOut, Appears, IsFrozen };
		/** It goes for her once she is so near, and rises again when she is farther. */
		static constexpr float NoticesWithin = 500.0f, Slows = 0.1f;

		EComes ComesBy() const override { return EComes::FromAbove; }
		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter*) override { Enter(IsStruck); }
		void HasMet(FClassicCharacter&) override { Enter(IsSpent); }
		void ShowsFrozen() override { Play(IsFrozen); }
		bool TellsResisting() const override { return false; }

		void Rise();
		void GoForHer();
		/** Its goal now and then: her middle, or by chance a place beside and over it. */
		void PicksGoal();
		void TurnsIfPast() { if (SideOf(Goal[0]) != Side) { Enter(Turns); } }

		int32 Variant;
	};

	void FClassicBurning::Do()
	{
		Stance.bPassesThrough = bNear = true;
		StrikeWith(BurningTouch[0]);
		if (Part() == Comes)
		{
			Slow(Slows);
			Hover(Slows);
			if (Begins())
			{
				AimsAtHer();
				Play(Appears);
			}
			if (AnimationOver()) { Enter(Rises); }
		}
		else if (Part() == Turns)
		{
			if (Begins()) { TurnsTo(-Side, Turning); }
			else if (AnimationOver()) { Enter(Rises); }
		}
		if (Part() == Rises) { Rise(); }
		if (Part() == GoesForHer) { GoForHer(); }
		if (Part() != IsStruck && Part() != IsSpent) { return; }
		bFloats = true;
		if (Begins()) { Play(GoesOut); }
		if (AnimationOver()) { LeaveAtOnce(Part() == IsStruck && Variant == 0 ? 1 : 0, 0); }
	}

	void FClassicBurning::Rise()
	{
		constexpr float Up = 0.25f, MostUp = 1.0f, TooHigh = 400.0f;
		constexpr int32 RisesFor = 600;
		Slow(Slows);
		Hover(Slows);
		if (Begins()) { Play(Animation() == Flying ? SlowsAgain : Rising); }
		else if (AnimationOver()) { Play(Rising); }
		if (OffHer() <= NoticesWithin) { Enter(GoesForHer); }
		else
		{
			Lift(-Up, MostUp);
			if ((TooHigh < Ground - Place[1] || IsOutOfSight()) && RisesFor <= Steps()) { Enter(IsSpent); }
		}
		TurnsIfPast();
	}

	void FClassicBurning::PicksGoal()
	{
		constexpr float Near = 150.0f, Beside = 150.0f;
		constexpr int32 AtHerOnceIn = 5, Strewn = 301;
		FPoint Off{};
		if (!IsWithin(Near, Near) || Draw() % AtHerOnceIn != 0)
		{
			Off[0] = static_cast<float>(Draw() % Strewn) - Beside;
			Off[1] = -static_cast<float>(Draw() % Strewn);
		}
		AimsAtHer();
		Goal = {Goal[0] + Off[0], Goal[1] + Off[1]};
	}

	void FClassicBurning::GoForHer()
	{
		constexpr int32 PicksEvery = 30, PushesFor = 300, KeepsAtItFor = 601, AnewOnceIn = 5;
		constexpr float Pushed = 0.2f, Most = 6.0f, OverGround = 30.0f, Up = 0.5f;
		bool bOver = false;
		if (Begins()) { Play(Animation() == Rising ? SetsOff : Flying); }
		else if (AnimationOver())
		{
			bOver = true;
			Play(Flying);
		}
		if (Steps() % PicksEvery == 0) { PicksGoal(); }
		if (Steps() < PushesFor) { FliesToGoal(Pushed, Most); }
		else if (Steps() < KeepsAtItFor)
		{
			FliesToGoal(0.0f, Most);
			if (bOver)
			{
				if (Hover(Slows) && NoticesWithin < OffHer()) { Enter(Rises); }
				if (Draw() % AnewOnceIn == 0) { Enter(GoesForHer); }
			}
		}
		else { Enter(GoesForHer); }
		if (-OverGround < Place[1] - Ground) { Lift(-Up); }
		TurnsIfPast();
	}

	std::unique_ptr<FClassicFoe> MakeClassicBurning(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicBurning>(World, Flags, Variant);
	}
}
