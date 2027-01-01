#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <array>
#include <memory>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr std::array<float, 4> IconShade{0.0f, 128.0f / 255.0f, 1.0f, 1.0f};
	}

	/**
	 * A griffon: it hovers about her, swoops down, lets feathers fly, and comes down to walk, peck, sit up or lie and mend. From
	 * one posture to another it goes by way of standing.
	 */
	class FClassicGriffon final : public FClassicFlier
	{
	public:
		FClassicGriffon(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFlier(World, Flags, Griffons[0])
		{
			constexpr uint8 LayerOverGround = 4;
			ShadeIcon(IconShade);
			Press(FallsDown | SlowsDown | SlowsAloft);
			Posture = IsFlying;
			WantsToBeAt(-200.0f);
			SetLayer(LayerOverGround);
		}

	private:
		enum EPlan : uint8 { HoversAbout, KeepsOff, FliesBy, ShedsAtHer, SwoopsAtHer, JustStands, WalksAbout, Mends, PecksAtHer, ChangesPlace };
		enum EMove : uint8 { Hovers = 0xA, FliesOn, Stands, SitsUp, Lies, Walks, Turns, Pecks, Swoops, Sheds, Staggers, IsThrown };
		enum EPosture : uint8 { IsUp, IsLying, IsSitting, IsFlying };
		enum EShows : int32 { Idling, IdlingElse, TakesPeck = 0xA, TakesSwoop = 0xD, TurnsRound = 0x13, TurnsAloft = 0x14, LinkFirst, TakesOff = 0x19, LinkLast = 0x1A, TakesShed = 0x1D };

		EComes ComesBy() const override { return EComes::FromAbove; }
		bool Carry(uint8 Number) override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override
		{
			if (LinkFirst <= Animation() && Animation() <= LinkLast) { LoseLife(By, IsThrown); }
			else { Hurt(By, Staggers, IsThrown); }
		}
		void ShowsFrozen() override { Play(0x21); }

		/** Ahead for this step, or half the time back. */
		void TurnsBackAtTimes(uint8 InPart)
		{
			if (Part() == InPart && Begins()) { Press(Draw() % 2 == 0 ? WayBack() : WayAhead()); }
		}
		/** On its way to a posture; false once it is in it. */
		bool ComesTo(EPosture To);
		void IsNow(EPosture In)
		{
			Posture = In;
			EnterBeat(Beat());
		}
		/** The first beat of a move in the air: it takes off; true once it flies. */
		bool IsAloft(const FClassicFoeMotion& Motion);
		void FlapsAsShown(const FClassicFoeMotion& Motion)
		{
			constexpr int32 WingsDown = 4;
			if ((Animation() == Idling || Animation() == IdlingElse) && KeyBegins(WingsDown)) { Flaps(Motion); }
		}

		bool FlyBy();
		bool ChangePlace();
		bool Hover();
		bool FlyOn();
		bool Rest(EPosture In);
		bool Walk();
		bool Turn();
		bool Swoop();
		bool Shed();
		bool Stagger();
		bool FallsToGround();
	};

	/** A feather it sheds: it flies straight on until something meets it, or it sticks in the ground. */
	class FClassicGriffonFeather final : public FClassicFoe
	{
	public:
		FClassicGriffonFeather(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, ItsKind)
		{
			constexpr uint8 LayerOfFeathers = 6;
			bLeavesArea = bHidesLife = true;
			SetIcon({{"GRIFFON_ICON.MBS", "GRIFFON_ICON.FTX"}, 0});
			ShadeIcon(IconShade);
			SetLayer(LayerOfFeathers);
		}

	private:
		enum EPart : uint8 { Flies, Sticks, IsOver, IsStruck };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::GriffonFeather, {100, 100, 10, 60, 13, 0}, {"GRIFFON.MBS", "GRIFFON.FTX"}};

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter*) override
		{
			Enter(IsStruck);
			SetAcross(0.0f);
			Hover(1.0f, 2.0f);
			Tilt = 0.0f;
			Face((Draw() & 1) == 0 ? -1.0f : 1.0f);
		}
		void HasMet(FClassicCharacter&) override { Enter(IsOver); }
	};

	void FClassicGriffonFeather::Do()
	{
		constexpr int32 Flying = 0x1E, Sinking = 0x1F;
		constexpr int32 FliesFor = 0xB4, SticksFor = 0x1E;
		StrikeWith(FeatherBlow[0]);
		Stance.bPassesThrough = bNear = true;
		if (Part() == Flies)
		{
			if (Begins()) { Play(Flying); }
			if (bStands)
			{
				Enter(Sticks);
				SetAcross(0.0f);
				SetDown(0.0f);
			}
			else if (FliesFor < Steps()) { Enter(IsOver); }
		}
		if (Part() == Sticks)
		{
			if (Begins()) { Play(Flying); }
			Stance.bHarmless = true;
			if (SticksFor < Steps()) { Enter(IsOver); }
		}
		if (Part() == IsStruck)
		{
			Stance.bHarmless = true;
			if (Begins()) { Play(Sinking); }
			Slow(0.04f, 0.05f);
			Hover(0.03f, 2.0f);
			if (FliesFor < Steps() || bStands) { Enter(IsOver); }
		}
		if (Part() == IsOver) { bGone = true; }
	}

	bool FClassicGriffon::Carry(uint8 Number)
	{
		constexpr int32 Offset = 150;
		bNear = Posture == IsFlying;
		switch (Number)
		{
			case HoversAbout:
			{
				static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Hovers, Hovers};
				TurnsBackAtTimes(0);
				if (0 < Part() && Part() < std::size(Moves) && Begins())
				{
					WantsToBeAbout(-200.0f, Offset);
					Hold((Draw() & 3) == 0 ? WayAhead() : 0);
				}
				return Row(Moves);
			}
			case KeepsOff:
			{
				static constexpr uint8 Moves[]{Turns, FliesOn, FliesOn};
				TurnsToHer(0);
				if (0 < Part() && Part() < std::size(Moves) && Begins())
				{
					WantsToBeAbout(-200.0f, Offset);
					Hold(IsWithin(400.0f, 0.0f) ? WayBack() : IsWithin(500.0f, 0.0f) ? 0 : WayAhead());
				}
				return Row(Moves);
			}
			case FliesBy: return FlyBy();
			case ShedsAtHer:
			{
				static constexpr uint8 Moves[]{Turns, Hovers, Turns, Sheds, Hovers};
				TurnsToHer(0);
				if (Part() == 1 && Begins())
				{
					WantsToBeAbout(-250.0f, 200);
					Hold(0);
				}
				TurnsToHer(2);
				if (Part() == 3 && Begins()) { Hold(0); }
				return Row(Moves);
			}
			case SwoopsAtHer:
			{
				static constexpr uint8 Moves[]{Turns, Hovers, Hovers, Turns, Swoops};
				TurnsToHer(0);
				TurnsToHer(3);
				if (Part() == 1 && Begins())
				{
					WantsToBeAbout(-200.0f, 100);
					Hold(0);
				}
				return Row(Moves);
			}
			case JustStands:
			{
				static constexpr uint8 Moves[]{Stands};
				return Row(Moves);
			}
			case WalksAbout:
			{
				static constexpr uint8 Moves[]{Turns, Walks};
				constexpr float NotFar = 600.0f;
				constexpr int32 WalksLeast = 60, WalksMost = 300;
				if (Part() == 0 && Begins())
				{
					AimsAtHer();
					const uint32 To = WayTo(Goal[0]);
					Hold(Draw() % 3 == 0 ? To : To == GoesLeft ? GoesRight : GoesLeft);
				}
				if (Part() == 1 && WalksLeast < Steps() && (!IsWithin(NotFar, NotFar) || WalksMost < Steps())) { Hold(0); }
				return Row(Moves);
			}
			case Mends:
			{
				static constexpr uint8 Moves[]{Turns, Lies};
				if (Part() == 0)
				{
					if (Posture == IsLying) { Enter(1); }
					else { TurnsBackAtTimes(0); }
				}
				if (!Row(Moves)) { return false; }
				if (!IsWithin(400.0f, 0.0f) && Life() != MostLife() && Draw() % 3 == 0) { SetState(Mends); }
				return true;
			}
			case PecksAtHer:
			{
				static constexpr uint8 Moves[]{Turns, SitsUp, Turns, SitsUp, Pecks, Pecks, SitsUp};
				TurnsToHer(0);
				TurnsToHer(2);
				if (Part() == 5 && Begins() && !IsWithin(300.0f, 0.0f)) { Next(); }
				return Row(Moves);
			}
			case ChangesPlace: return ChangePlace();
			case Hovers: return Hover();
			case FliesOn: return FlyOn();
			case Stands: return Rest(IsUp);
			case SitsUp: return Rest(IsSitting);
			case Lies: return Rest(IsLying);
			case Walks: return Walk();
			case Turns: return Turn();
			case Pecks:
				StrikeWith(GriffonBlows[0]);
				MoveBy(GriffonPecks);
				return !ComesTo(IsSitting) && PlaysOut({TakesPeck});
			case Swoops: return Swoop();
			case Sheds: return Shed();
			case Staggers: return Stagger();
			case IsThrown: return FallsToGround();
			default: return false;
		}
	}

	void FClassicGriffon::Choose()
	{
		if (Posture == IsFlying) { NextPlan(IsWithin(300.0f, 200.0f) ? 0 : IsWithin(500.0f, 300.0f) ? 1 : IsWithin(700.0f, 400.0f) ? 2 : 3); }
		else { NextPlan(IsWithin(400.0f, 400.0f) ? 4 : IsWithin(600.0f, 600.0f) ? 5 : 6); }
	}

	bool FClassicGriffon::ComesTo(EPosture To)
	{
		// By the posture it goes to, or comes from: that one from standing, and standing from that one.
		static constexpr std::array<int32, 4> Into{Idling, 0x17, LinkFirst, TakesOff}, OutOf{Idling, 0x18, 0x16, LinkLast};
		if (Posture == To) { return false; }
		if (Posture != IsUp && To != IsUp)
		{
			Play(OutOf[Posture]);
			if (!AnimationOver()) { return true; }
			IsNow(IsUp);
		}
		Play(To == IsUp ? OutOf[Posture] : Into[To]);
		if (!AnimationOver()) { return true; }
		IsNow(To);
		return false;
	}

	bool FClassicGriffon::IsAloft(const FClassicFoeMotion& Motion)
	{
		constexpr int32 LeavesGround = 0xC;
		if (!ComesTo(IsFlying)) { return true; }
		if (Animation() == TakesOff && KeyBegins(LeavesGround)) { Flaps(Motion); }
		return false;
	}

	bool FClassicGriffon::FlyBy()
	{
		enum : uint8 { GoesUpThere, TurnsRoundToHer, GoesByHer, TurnsBackToHer, HasFlownBy };
		constexpr float UpThere = -250.0f, HighEnough = -200.0f;
		constexpr int32 FliesLongest = 299;
		if (Part() == GoesUpThere)
		{
			if (Begins())
			{
				if (Posture == IsFlying) { Enter(TurnsRoundToHer); }
				else
				{
					Hold(WayBack());
					WantsToBeAt(UpThere);
				}
			}
			if (Part() == GoesUpThere && Carry(Hovers) && Place[1] - Ground < HighEnough) { Next(); }
		}
		TurnsToHer(TurnsRoundToHer);
		TurnsToHer(TurnsBackToHer);
		if ((Part() == TurnsRoundToHer || Part() == TurnsBackToHer) && Carry(Turns)) { Next(); }
		if (Part() == GoesByHer)
		{
			if (Begins())
			{
				Hold(WayAhead());
				WantsToBeAt(UpThere);
			}
			if (Carry(FliesOn) && (!IsWithin(1500.0f, 450.0f) || FliesLongest < BeatSteps())) { Next(); }
		}
		return Part() == HasFlownBy;
	}

	bool FClassicGriffon::ChangePlace()
	{
		enum : uint8 { Looks, ComesDown, GoesUpThere };
		if (Part() == Looks) { Enter(Posture == IsFlying ? ComesDown : GoesUpThere); }
		if (Part() == ComesDown)
		{
			if (Begins()) { WantsToBeAt(0.0f); }
			Hover();
			return Posture != IsFlying;
		}
		if (Begins()) { WantsToBeAt(-100.0f); }
		Hover();
		return Posture == IsFlying;
	}

	bool FClassicGriffon::Hover()
	{
		enum : uint8 { Takes, IsHovering, ComesDown };
		constexpr int32 OtherOnceIn = 5;
		bool bOver = false;
		if (Beat() == Takes && IsAloft(GriffonHovers)) { EnterBeat(IsHovering); }
		if (Beat() == IsHovering)
		{
			if (BeatBegins()) { RestartEither(Idling, IdlingElse, OtherOnceIn); }
			FlapsAsShown(GriffonHovers);
			if (Presses(IsDown) && 0.0f <= Height) { EnterBeat(ComesDown); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == ComesDown) { bOver = !ComesTo(IsUp); }
		MoveBy(GriffonHovers);
		return bOver;
	}

	bool FClassicGriffon::FlyOn()
	{
		enum : uint8 { Takes, IsFlyingOn };
		bool bOver = false;
		if (Beat() == Takes && IsAloft(GriffonFlies)) { EnterBeat(IsFlyingOn); }
		if (Beat() == IsFlyingOn)
		{
			if (BeatBegins()) { Restart(Idling); }
			FlapsAsShown(GriffonFlies);
			bOver = AnimationOver();
		}
		MoveBy(GriffonFlies);
		return bOver;
	}

	bool FClassicGriffon::Rest(EPosture In)
	{
		constexpr int32 OtherOnceIn = 5, MendsBy = 10;
		// By its posture.
		static constexpr std::array<int32, 3> Shows{6, 2, 4};
		MoveBy(GriffonRests);
		if (Beat() == 0 && !ComesTo(In)) { EnterBeat(1); }
		if (Beat() != 1) { return false; }
		if (BeatBegins()) { RestartEither(Shows[In], Shows[In] + 1, OtherOnceIn); }
		if (!AnimationOver()) { return false; }
		if (In == IsLying) { Mend(MendsBy, false); }
		return true;
	}

	bool FClassicGriffon::Walk()
	{
		enum : uint8 { FacesThere, IsWalking, Halts };
		constexpr int32 FirstStride = 6, SecondStride = 0x11;
		bool bOver = false;
		if (Beat() == FacesThere)
		{
			if (!Presses(AnyWay)) { bOver = AnimationOver(); }
			else if (TurnsTo(Presses(GoesLeft) ? -1.0f : 1.0f, TurnsRound)) { EnterBeat(IsWalking); }
		}
		if (Beat() == IsWalking)
		{
			if (BeatBegins()) { Play(8); }
			if (Presses(AnyWay | GoesUp | GoesDown))
			{
				if (KeyBegins(FirstStride) || KeyBegins(SecondStride)) { GoBy(GriffonWalks); }
			}
			else if (TrackKey() < FirstStride) { bOver = true; }
			else { EnterBeat(Halts); }
		}
		if (Beat() == Halts)
		{
			if (BeatBegins()) { Play(9); }
			bOver = AnimationOver();
		}
		MoveBy(GriffonWalks);
		return bOver;
	}

	bool FClassicGriffon::Turn()
	{
		if (Beat() == 0)
		{
			if (BeatBegins() && !PressesBack()) { return true; }
			if (Posture != IsFlying && ComesTo(IsUp)) { return false; }
			EnterBeat(1);
		}
		if (BeatBegins()) { TurnsTo(-Side, Posture == IsFlying ? TurnsAloft : TurnsRound); }
		MoveBy(GriffonRests);
		return AnimationOver();
	}

	bool FClassicGriffon::Swoop()
	{
		enum : uint8 { GoesDownAtHer, ComesDown };
		constexpr int32 SwoopsFrom = 0xA, SwoopsTo = 0xF;
		StrikeWith(GriffonBlows[1]);
		Press(Aloft);
		bool bOver = false;
		if (Beat() == GoesDownAtHer && !ComesTo(IsFlying))
		{
			const bool bShown = PlaysOut({TakesSwoop});
			if (SwoopsFrom <= TrackKey() && TrackKey() <= SwoopsTo)
			{
				Push(4.0f, 10.0f);
				Lift(4.0f, 6.0f);
			}
			if (bShown) { EnterBeat(ComesDown); }
		}
		if (Beat() == ComesDown && !ComesTo(IsUp))
		{
			WantsToBeAt(0.0f);
			bOver = true;
		}
		MoveBy(GriffonSwoops);
		return bOver;
	}

	bool FClassicGriffon::Shed()
	{
		constexpr float Apart = 50.0f, Up = 130.0f, Fast = 7.0f;
		constexpr std::array<int32, 3> AtKeys{4, 6, 8};
		/** Downward from straight ahead: 80, 50 and 20 degrees. */
		constexpr std::array<float, 3> Angles{1.3962634f, 0.87266463f, 0.34906584f};
		StrikeWith(GriffonBlows[2]);
		Press(Aloft);
		if (ComesTo(IsFlying))
		{
			MoveBy(GriffonRests);
			return false;
		}
		const bool bOver = PlaysOut({TakesShed});
		if (const auto Reached = std::ranges::find_if(AtKeys, [this](int32 Each) { return KeyBegins(Each); }); Reached != AtKeys.end())
		{
			const auto Number = static_cast<std::size_t>(Reached - AtKeys.begin());
			const float Angle = Angles[Number], Off = static_cast<float>(Number);
			FClassicActor& Feather = World.Add(std::make_unique<FClassicGriffonFeather>(World, Flags));
			Feather.Place = {Side * Apart * Off + Place[0], Place[1] - Up};
			Feather.Face(Side);
			Feather.Tilt = Angle * Side;
			Feather.Speed = {Cosf(Angle) * Fast * Side, Sinf(Angle) * Fast};
		}
		MoveBy(GriffonSheds);
		return bOver;
	}

	bool FClassicGriffon::Stagger()
	{
		constexpr int32 AtMost = 10;
		Press(Aloft);
		if (Beat() == 0)
		{
			FaceStriker();
			EnterBeat(1);
		}
		if (BeatBegins()) { Restart(Posture == IsFlying ? 0x11 : 0x20); }
		const bool bOver = AnimationOver() || ((StandsThrough() || StrikesAsFoe()) && AtMost < BeatSteps());
		MoveBy(GriffonStaggers);
		return bOver;
	}

	bool FClassicGriffon::FallsToGround()
	{
		enum : uint8 { Falls, Settles, LiesThere, GetsUp };
		constexpr int32 LiesFor = 0x1D;
		bool bOver = false;
		if (Beat() == Falls)
		{
			Press(KeepsFlying);
			if (BeatBegins())
			{
				Play(0xE);
				if (HasStriker()) { FaceStriker(); }
				else { Face(SideOf(HerX())); }
				Stop();
				Lift(-10.0f, 10.0f);
			}
			else if (AnimationOver() && Presses(IsDown)) { EnterBeat(Settles); }
			Push(-2.5f, 3.5f);
		}
		if (Beat() == Settles)
		{
			if (BeatBegins()) { Play(0xF); }
			if (AnimationOver())
			{
				if (IsDead()) { Leave(3, 2); }
				else { EnterBeat(LiesThere); }
			}
		}
		if (Beat() == LiesThere)
		{
			if (BeatBegins()) { Play(0x10); }
			if (LiesFor < BeatSteps()) { EnterBeat(GetsUp); }
		}
		if (Beat() == GetsUp)
		{
			if (BeatBegins()) { Play(0x12); }
			bOver = AnimationOver();
			if (bOver) { Posture = IsUp; }
		}
		MoveBy(GriffonIsThrown);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicGriffon(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicGriffon>(World, Flags);
	}
}
