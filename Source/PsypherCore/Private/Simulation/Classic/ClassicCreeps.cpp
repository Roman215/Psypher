#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <algorithm>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * Creeps, one or three of them grown out of the ground: they stay there, and lash about once she is near. One blow is the end
	 * of them, or has those that somebody raised lie low for a while.
	 */
	class FClassicCreeps final : public FClassicFoe
	{
	public:
		/** They lie in wait; lash about all the time; have come out of one that died; or were raised, in one of five ways. */
		enum EVariant : int32 { Lurking, Lashing, OfTheDead, Raised };

		FClassicCreeps(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant)
			: FClassicFoe(World, Flags, ItsKind), Variant(Lashing <= InVariant && InVariant <= Raised ? InVariant : Lurking)
		{
			constexpr uint8 LayerOfThem = 3;
			constexpr int32 OfTheDeadLast = 600;
			SetLayer(LayerOfThem);
			SetMeets(PlayersBody, FoesBody);
			bNoShadow = true;
			if (Variant == OfTheDead)
			{
				bLiesLow = false;
				Lasts = OfTheDeadLast;
				return;
			}
			if (Variant == Raised)
			{
				IsRaised();
				return;
			}
			Sort = static_cast<ESort>(Draw() % HowMany);
			const bool bLeft = Draw() % 2 == 1;
			Face(bLeft ? -1.0f : 1.0f);
		}

		/** Raised, of any sort and either way round. */
		void IsRaised()
		{
			LowFor = 0;
			Sort = static_cast<ESort>(Draw() % HowMany);
			const bool bLeft = Draw() % 2 == 1;
			bLiesLow = true;
			Lasts = RaisedLast;
			SetState(Comes);
			Face(bLeft ? -1.0f : 1.0f);
		}

	private:
		static constexpr int32 RaisedLast = 1800;
		enum EPlan : uint8 { Comes, RisesUp, IsAbout, FallsDown, LiesInWait };
		/** One of three ways, or three at once in one of two. */
		enum ESort : uint8 { First, Second, Third, ThreeSo, ThreeElse, HowMany };
		enum EShows : int16 { Coming = 0x24, Waiting = 0x25, Falling = 0x2E, FallingElse = 0x2F, ThreeComing = 0x32, ThreeWaiting = 0x33, ThreeFalling = 0x38, IsFrozen = 0x3D };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Creeps, {100, 100, 10, 60, 13, 0}, {"GHOULS.MBS", "GHOULS.FTX"}};

		EComes ComesBy() const override { return EComes::FromAbove; }
		void Reflect() override
		{
			StrikeWith(CreepsBlow[0]);
			bGrips = Stance.bHeavy = Stance.bPassesThrough = true;
			Lasts = std::max(Lasts - 1, 0);
			LowFor = std::max(LowFor - 1, 0);
		}
		bool Carry(uint8 Number) override;
		void Choose() override { SetState(LiesInWait); }
		void Struck(FClassicCharacter*) override { SetState(FallsDown); }
		void ShowsFrozen() override { Play(IsFrozen); }

		bool AreThree() const { return ThreeSo <= Sort; }
		/** They are nobody's, and leave a phozon. */
		bool AreWild() const { return Variant <= Lashing; }
		bool WaitsForHer();

		int32 Variant;
		ESort Sort = First;
		/** Low on the ground until she is near. */
		bool bLiesLow = true;
		/** For how long they are there, and until they may rise again. */
		int32 Lasts = 0;
		int32 LowFor = 0;
	};

	bool FClassicCreeps::Carry(uint8 Number)
	{
		static constexpr int16 Rising[HowMany]{0x26, 0x29, 0x2B, 0x34, 0x36}, AreAbout[HowMany]{0x2C, 0x2A, 0x2D, 0x35, 0x37};
		if (Number == LiesInWait) { return WaitsForHer(); }
		if (Number != IsAbout && Beat() != 0) { return false; }
		switch (Number)
		{
			case Comes:
				if (BeatBegins()) { Restart(AreThree() ? ThreeComing : Coming); }
				return AnimationOver();
			case RisesUp:
				if (BeatBegins()) { Restart(Rising[Sort]); }
				if (!AnimationOver()) { return false; }
				bLiesLow = false;
				return true;
			case IsAbout:
			{
				bool bOver = false;
				if (BeatBegins()) { Play(!bLiesLow ? AreAbout[Sort] : AreThree() ? ThreeWaiting : Waiting); }
				else { bOver = AnimationOver(); }
				if (!AreWild() && IsOutOfSight() && Lasts == 0) { LeaveAtOnce(0, 0); }
				return bOver;
			}
			case FallsDown:
			{
				constexpr int32 Costs = 10, LowAtLeast = 300, More = 30, Times = 11;
				if (BeatBegins())
				{
					if (AreThree()) { Play(ThreeFalling); }
					else { RestartEither(Falling, FallingElse, 2); }
				}
				if (!AnimationOver()) { return false; }
				bLiesLow = true;
				Lasts = std::max(Lasts - Costs, 0);
				LowFor = Draw() % Times * More + LowAtLeast;
				if (Variant != Raised || Lasts == 0) { LeaveAtOnce(AreWild() ? 1 : 0, AreWild() ? 1 : 0); }
				return true;
			}
			default: return false;
		}
	}

	bool FClassicCreeps::WaitsForHer()
	{
		enum : uint8 { LiesThere, Rises, Lashes, IsUnseen };
		static constexpr uint8 Moves[]{IsAbout, RisesUp, IsAbout, IsAbout};
		constexpr float NearBy = 300.0f;
		constexpr int32 UnseenFor = 180;
		if (Part() == Rises && Begins()) { return true; }
		if (Part() == LiesThere)
		{
			if (!bLiesLow) { Enter(Lashes); }
			else if (Variant == Lashing || (LowFor == 0 && IsWithin(NearBy, NearBy)))
			{
				Enter(Rises);
				Begins();
			}
		}
		if (Part() == Lashes && IsOutOfSight()) { Enter(IsUnseen); }
		if (Part() == IsUnseen)
		{
			if (!IsOutOfSight()) { return true; }
			if (Variant != Lashing && UnseenFor <= Steps())
			{
				bLiesLow = true;
				return true;
			}
		}
		return Row(Moves);
	}

	std::unique_ptr<FClassicFoe> MakeClassicCreeps(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant) { return std::make_unique<FClassicCreeps>(World, Flags, Variant); }

	void RaiseClassicCreeps(FClassicFoe& Creeps) { static_cast<FClassicCreeps&>(Creeps).IsRaised(); }
}
