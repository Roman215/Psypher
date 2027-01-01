#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <cmath>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
	}

	/** What is left of a penitente: its candlestick, or one of its bones. */
	class FClassicPenitentePiece final : public FClassicFoe
	{
	public:
		static constexpr int32 Bones = 9, Candlestick = Bones;

		FClassicPenitentePiece(FClassicWorld& World, const FClassicFlags& Flags, int32 InPiece) : FClassicFoe(World, Flags, ItsKind), Piece(InPiece)
		{
			constexpr uint8 LayerOfThem = 6;
			// Its art looks left.
			bOtherWay = bHidesLife = true;
			SetLayer(LayerOfThem);
		}

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Penitente, {100, 100, 10, 60, 13, 0}, {"PENITENTE.MBS", "PENITENTE.FTX"}};
		enum EPart : uint8 { Flies, Lies };

		bool Carry(uint8) override { return false; }
		void Choose() override {}
		void Do() override;

		int32 Piece;
	};

	void FClassicPenitentePiece::Do()
	{
		constexpr int32 CandleBurnsOut = 8, BoneFlies = 0x0B, BoneLies = 0x14;
		if (Piece == Candlestick)
		{
			Fall(Gravity, MostFall);
			Speed = {};
			Play(CandleBurnsOut);
			if (AnimationOver()) { Leave(0, 0); }
			return;
		}
		if (Part() == Flies)
		{
			constexpr float LeastRebound = 10.0f, SpinsBy = 30.0f, HalfTurn = 3.1415927f;
			if (Begins()) { Play(BoneFlies + Piece); }
			const float Was = Speed[1];
			if (Fall(Gravity, MostFall))
			{
				if (Was <= LeastRebound)
				{
					SetAcross(0.0f);
					SetDown(0.0f);
					Enter(Lies);
				}
				else
				{
					SetAcross(std::fabs(Speed[0]) * 0.7f);
					Speed[1] = Was * -0.6f;
				}
			}
			Turn = static_cast<float>(Steps()) * SpinsBy * HalfTurn / 180.0f;
		}
		if (Part() == Lies)
		{
			constexpr int32 LiesFor = 0x51;
			if (Begins())
			{
				Turn = 0.0f;
				Play(BoneLies + Piece);
			}
			if (LiesFor <= Steps()) { Leave(0, 0); }
		}
	}

	/** A penitente: it wanders on with a candlestick on its back, whose light the ghouls take their bodies in; struck from before it turns away. */
	class FClassicPenitente final : public FClassicFoe
	{
	public:
		FClassicPenitente(FClassicWorld& World, const FClassicFlags& Flags, int32 InVariant) : FClassicFoe(World, Flags, Penitentes[0]), Variant(InVariant)
		{
			constexpr uint8 LayerBehind = 2;
			// Its art looks left.
			bOtherWay = bHidesLife = true;
			ShadeIcon({100.0f / 255.0f, 0.0f, 150.0f / 255.0f, 1.0f});
			SetLayer(LayerBehind);
		}

		float LitAbout() const override { return 250.0f; }

	private:
		enum EState : uint8 { Wanders, WandersToo, TurnsRound, Staggers, Dies };
		enum EShows : int32 { Walking = 0, Drops, Turning, Reeling, SetsOut, Collapses = 6, FallsApart, IsFrozen = 9 };

		void Do() override;
		bool Carry(uint8) override { return false; }
		void Choose() override { DrawPlan(Variant == 1 ? 1 : 0); }
		void Struck(FClassicCharacter* By) override
		{
			Hurt(By, Staggers, Staggers);
			if (Life() == 0) { SetState(Dies); }
		}
		void ShowsFrozen() override { Play(IsFrozen); }

		void Wander();
		void Stagger();
		void Die();
		FClassicPenitentePiece& LetsGo(int32 Piece);

		int32 Variant;
	};

	void FClassicPenitente::Do()
	{
		Stance.bPassesThrough = Stance.bUnhurt = true;
		switch (State())
		{
			case TurnsRound:
				if (Begins())
				{
					Play(Turning);
					Face(-Side);
					return;
				}
				Fall(Gravity, MostFall);
				if (AnimationOver()) { Choose(); }
				return;
			case Staggers: return Stagger();
			case Dies: return Die();
			default: return Wander();
		}
	}

	void FClassicPenitente::Wander()
	{
		enum : uint8 { Begun, GoesOn };
		constexpr float Pushed = 0.5f, Most = 1.0f;
		if (IsOffGround()) { Play(Drops); }
		if (!Fall(Gravity, MostFall)) { return; }
		if (Part() == Begun)
		{
			Play(SetsOut);
			if (AnimationOver()) { Enter(GoesOn); }
		}
		if (Part() != GoesOn) { return; }
		// It drags itself along: each time from its second key on.
		Play(Walking);
		if (TrackKey() < 1) { SetAcross(0.0f); }
		else { Push(Pushed, Most); }
		if (State() != WandersToo || Owner == nullptr) { return; }
		// It does not go far from whoever sent it.
		constexpr float Astray = 400.0f;
		if (SideOf(Owner->Place[0]) * Side < 0.0f && Astray <= OffTo(Owner->Place[0]))
		{
			SetAcross(0.0f);
			SetState(TurnsRound);
		}
	}

	void FClassicPenitente::Stagger()
	{
		if (Begins())
		{
			Play(Reeling);
			ThrowByBlow(1.0f, 1.0f, true, true);
		}
		else
		{
			Slow(1.0f);
			Fall(Gravity, MostFall);
		}
		if (!AnimationOver()) { return; }
		// It turns its back on them.
		const FClassicCharacter* const By = StruckBy();
		if (By != nullptr && (Place[0] <= By->Place[0] ? 0.0f < Side : Side < 0.0f)) { SetState(TurnsRound); }
		else { Choose(); }
	}

	FClassicPenitentePiece& FClassicPenitente::LetsGo(int32 Piece)
	{
		auto& Made = static_cast<FClassicPenitentePiece&>(World.Add(std::make_unique<FClassicPenitentePiece>(World, Flags, Piece)));
		Made.Face(Side);
		Made.Place = Place;
		return Made;
	}

	void FClassicPenitente::Die()
	{
		enum : uint8 { GivesWay, Breaks };
		constexpr int32 BreaksAt = 0x56;
		Slow(1.0f);
		Fall(Gravity, MostFall);
		if (Part() == GivesWay)
		{
			Play(Collapses);
			if (AnimationOver()) { Enter(Breaks); }
		}
		if (Part() != Breaks) { return; }
		if (Begins()) { LetsGo(FClassicPenitentePiece::Candlestick); }
		Play(FallsApart);
		if (AnimationSteps() == BreaksAt && !IsOutOfSight())
		{
			for (int32 Each = 0; Each < FClassicPenitentePiece::Bones; ++Each)
			{
				constexpr float Of256 = 0.00390625f;
				FClassicPenitentePiece& Bone = LetsGo(Each);
				Bone.Speed[0] = static_cast<float>(Draw() & 0xFF) * 10.0f * Of256 - 5.0f;
				Bone.Speed[1] = static_cast<float>(Draw() & 0xFF) * -5.0f * Of256 - 20.0f;
				Bone.Place = {Bone.Speed[0] + Bone.Place[0], Bone.Speed[1] + Bone.Speed[1] + Bone.Place[1]};
			}
		}
		if (AnimationOver()) { LeaveAtOnce(0, 0); }
	}

	std::unique_ptr<FClassicFoe> MakeClassicPenitente(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicPenitente>(World, Flags, Variant);
	}
}
