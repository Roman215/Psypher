#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Psypher::Simulation
{
	/** A butterfly that flits about for a while, and lets phozons go to her who draws them near it. */
	class FClassicButterfly final : public FClassicFoe
	{
	public:
		FClassicButterfly(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, ItsKind)
		{
			constexpr uint8 LayerOverAll = 5;
			SetAnimation(Flutters);
			Fade = 0.0f;
			bNoShadow = true;
			SetLayer(LayerOverAll);
			GoOverTo(EClassicTeam::All);
		}

	private:
		EComes ComesBy() const override { return EComes::FromAbove; }

		enum EPart : uint8 { Comes, Flits, Goes, IsOver };
		enum EShows : int16 { Flutters = 0x19, LeavesDust = 0x1B };
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Butterfly, {}, {"EFFECT.MBS", "EFFECT.FTX"}};
		static constexpr int32 SoundOfIt = 0x12B, Phozons = 14;

		bool Carry(uint8) override { return false; }
		void Do() override;
		void FlitsAbout(const FPoint& Body);
		void GivesPhozon(const FPoint& From);
		void Dusts(const FPoint& Body);

		int32 UntilPhozon = 0;
		/** The steps until it leaves dust again, and those the last still lasts. */
		int32 UntilDust = 0;
		int32 DustLasts = 0;
	};

	void FClassicButterfly::Do()
	{
		constexpr float Fades = 1.0f / 300.0f;
		constexpr int32 StaysFor = 0x708;
		const FPoint& Body = ClassicFoeData::ButterflyBodies[std::min(static_cast<std::size_t>(TrackKey()), std::size(ClassicFoeData::ButterflyBodies) - 1)];
		bNear = true;
		if (Part() == Comes)
		{
			if (Begins()) { Sounds(SoundOfIt); }
			Fade = std::min(Fade + Fades, 1.0f);
			if (1.0f <= Fade) { Next(); }
		}
		if (Part() == Flits)
		{
			if (Begins()) { HaveLife(Phozons); }
			FlitsAbout(Body);
			if (Life() == 0 || StaysFor <= Steps()) { Next(); }
		}
		if (Part() == Goes)
		{
			if (Begins()) { EndsSound(SoundOfIt); }
			if (FadeAway(Fades)) { Next(); }
		}
		if (Part() == IsOver) { bGone = DustLasts == 0; }
		else if (!IsOutOfSight()) { Dusts(Body); }
		if (0 < DustLasts) { --DustLasts; }
	}

	void FClassicButterfly::FlitsAbout(const FPoint& Body)
	{
		constexpr int32 AnotherWayAfter = 0xB4;
		constexpr float Highest = 300.0f, Slowly = 1000.0f, Fastest = 0.5f;
		if (Steps() % AnotherWayAfter == 0)
		{
			const float Way = Between(0.0f, std::numbers::pi_v<float>);
			Goal = {Sinf(Way), Cosf(Way)};
		}
		if (Her() == nullptr) { return; }
		GivesPhozon({Body[0] + Place[0], Body[1] + Place[1]});
		const auto TurnsBack = [this]
		{
			Speed[1] = -Speed[1];
			Goal[1] = -Goal[1];
		};
		if (bStands && 0.0f < Speed[1]) { TurnsBack(); }
		if (Place[1] < Ground - Highest && Speed[1] < 0.0f) { TurnsBack(); }
		Push(Goal[0] / Slowly, Fastest);
		Lift(Goal[1] / Slowly, Fastest);
	}

	void FClassicButterfly::GivesPhozon(const FPoint& From)
	{
		constexpr float DrawnFrom = 450.0f, NearBy = 150.0f, Thrown = 7.0f;
		constexpr int32 Soonest = 5;
		const FPoint To = Her()->PhozonsGoTo();
		const float Across = To[0] - From[0], Down = To[1] - From[1];
		const float Off = std::sqrt(Across * Across + Down * Down);
		if (DrawnFrom <= Off || !Her()->bDrawsPhozons) { return; }
		if (UntilPhozon != 0)
		{
			--UntilPhozon;
			return;
		}
		FClassicPhozon* Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Fight);
		if (Phozon == nullptr) { return; }
		Phozon->Place = From;
		const auto EitherWay = [this]
		{
			const float Fast = Between(0.0f, Thrown);
			return static_cast<float>((Draw() & 1) * 2 - 1) * Fast;
		};
		const float Ahead = EitherWay();
		Phozon->Throw(Ahead, EitherWay());
		--LifeLeft;
		UntilPhozon = Soonest;
		if (NearBy < Off) { UntilPhozon += TruncateToInt32((Off - NearBy) * 55.0f / 300.0f); }
	}

	void FClassicButterfly::Dusts(const FPoint& Body)
	{
		constexpr int32 Lasts = 0x78, DustsEvery = 0x28;
		constexpr uint8 LayerOfDust = 7;
		if (UntilDust != 0)
		{
			--UntilDust;
			return;
		}
		FClassicEffect Dust = World.EffectOf(LeavesDust);
		Dust.Of = this;
		Dust.Place = {Side * Body[0] + Place[0], Body[1] + Place[1]};
		Dust.bMirrored = Side < 0.0f;
		Dust.Turn = Between(-std::numbers::pi_v<float>, std::numbers::pi_v<float>);
		Dust.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOfDust);
		World.Effects.push_back(std::move(Dust));
		UntilDust = Draw() % 3 + DustsEvery;
		DustLasts = Lasts;
	}

	std::unique_ptr<FClassicFoe> MakeClassicButterfly(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicButterfly>(World, Flags);
	}
}
