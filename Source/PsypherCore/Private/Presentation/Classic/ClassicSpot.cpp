#include "Presentation/Classic/ClassicSpot.h"

#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<uint8, 4> White{255, 255, 255, 255};
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255};
		constexpr std::array<uint8, 4> Dark{20, 20, 25, 255};
		constexpr std::array<uint8, 4> Dusk{31, 37, 50, 255};
		constexpr std::array<uint8, 4> Cold{160, 160, 255, 255};
		constexpr std::array<float, 4> Full{1.0f, 1.0f, 1.0f, 1.0f};
		constexpr std::array<float, 4> None{0.0f, 0.0f, 0.0f, 1.0f};
		constexpr std::array<float, 4> Pale{0.588235319f, 0.509803951f, 0.70588243f, 1.0f};
		constexpr float Bare = 255.0f;
	}

	void FClassicSpot::Darken(FClassicActor* InOn, int32 InLength, int32 InWait, bool bInStrong)
	{
		On = InOn;
		Length = InLength;
		Wait = InWait;
		bStrong = bInStrong;
		SetState(Darkens);
	}

	void FClassicSpot::Dim(FClassicActor* InOn, int32 InLength)
	{
		On = InOn;
		Length = InLength;
		SetState(Dims);
	}

	void FClassicSpot::Follow(bool bHeld)
	{
		const auto& Cast = World.Actors();
		if (std::ranges::none_of(Cast, [this](const auto& Actor) { return Actor.get() == On; })) { On = nullptr; }
		Step(bHeld);
	}

	void FClassicSpot::PutRight()
	{
		Stage.FadeFar(White, White, 1.0f);
		Stage.FadeNear(White, White, 1.0f);
		Stage.FadeFarHaze(0.0f, 1.0f, 1.0f);
		Stage.FadeNearHaze(0.0f, 1.0f, 1.0f);
		TintAll(Full, 0);
		CoverAll(false);
		Length = 0;
		On = nullptr;
		PutOut();
		SetState(Idle);
	}

	void FClassicSpot::Act()
	{
		if (State() != Darkens && State() != Dims) { return; }
		if (State() == Darkens) { StepDarken(); }
		else { StepDim(); }
		if (On != nullptr) { Place = On->Place; }
	}

	void FClassicSpot::StepDarken()
	{
		constexpr int32 Falls = 40, OthersClear = 32, Flares = 5, Settles = 32, Goes = 26, Comes = 60, GoingIn = 76;
		constexpr int32 FlareDrawing = 0x18, GoingDrawing = 0x1C;
		constexpr float StrongLeft = 230.0f, WeakLeft = 210.0f;
		if (Part() == 0)
		{
			if (Begins())
			{
				Stage.FadeFar(White, Black, static_cast<float>(Falls));
				Stage.FadeNear(White, Dark, static_cast<float>(Falls));
				Stage.FadeFarHaze(1.0f, 0.0f, static_cast<float>(Falls));
				Stage.FadeNearHaze(1.0f, 0.0f, static_cast<float>(Falls));
				for (const auto& Actor : World.Actors()) { Actor->SetTint(Actor.get() == On ? Pale : None, Falls); }
				CoverAll(true);
				ClearAll(0);
			}
			if (Steps() == Falls)
			{
				for (const auto& Actor : World.Actors())
				{
					if (Actor.get() != On) { Actor->SetTint(Full, OthersClear); }
				}
			}
			if (Wait + Falls < Steps()) { Next(); }
		}
		if (Part() == 1)
		{
			if (Begins())
			{
				Light(1, FlareDrawing);
				Stage.FadeFar(Black, White, 1.0f);
			}
			if (Flares <= Steps()) { Next(); }
		}
		if (Part() == 2)
		{
			if (Begins())
			{
				if (On != nullptr)
				{
					On->Cover.bOn = true;
					On->Cover.FadeTo(bStrong ? StrongLeft : WeakLeft, Settles);
				}
				Stage.FadeNear(Dark, Dusk, static_cast<float>(Settles));
				if (On != nullptr) { On->SetTint(Full, Settles); }
			}
			if (Length - GoingIn < Steps()) { Next(); }
		}
		if (Part() == 3)
		{
			if (Begins())
			{
				SetAnimation(GoingDrawing);
				Stage.FadeFar(White, Black, static_cast<float>(Goes));
				Stage.FadeNear(Dusk, Black, static_cast<float>(Goes));
				TintAll(None, Goes);
				ClearAll(Goes);
			}
			if (Goes < Steps())
			{
				PutOut();
				Next();
			}
		}
		if (Part() == 4)
		{
			if (Begins())
			{
				Stage.FadeFar(Black, White, static_cast<float>(Comes));
				Stage.FadeNear(Black, White, static_cast<float>(Comes));
				Stage.FadeFarHaze(0.0f, 1.0f, static_cast<float>(Comes));
				Stage.FadeNearHaze(0.0f, 1.0f, static_cast<float>(Comes));
				TintAll(Full, Comes);
			}
			if (Comes < Steps())
			{
				CoverAll(false);
				SetState(Idle);
			}
		}
	}

	void FClassicSpot::StepDim()
	{
		constexpr int32 Falls = 30, Comes = 16;
		constexpr int32 ComingDrawing = 0x1E, GoingDrawing = 0x20;
		if (Part() == 0)
		{
			if (Begins())
			{
				Stage.FadeNear(White, Dark, static_cast<float>(Falls));
				Stage.FadeNearHaze(1.0f, 0.0f, static_cast<float>(Falls));
				Light(4, ComingDrawing);
				CoverAll(true);
				ClearAll(Falls);
			}
			if (Length - Falls < Steps()) { Next(); }
		}
		if (Part() == 1)
		{
			if (Begins())
			{
				Stage.FadeNear(Black, White, static_cast<float>(Comes));
				Stage.FadeNearHaze(0.0f, 1.0f, static_cast<float>(Comes));
				SetAnimation(GoingDrawing);
				TintAll(Full, Comes);
				ClearAll(Comes);
			}
			if (AnimationOver())
			{
				CoverAll(false);
				PutOut();
				SetState(Idle);
			}
		}
	}

	void FClassicSpot::Light(uint8 Above, int32 Index)
	{
		UseArt(World.FindArt(Art));
		SetLayer(Above);
		bHidden = false;
		SetAnimation(Index);
	}

	void FClassicSpot::PutOut()
	{
		Picture.Sprite = {};
		bHidden = true;
	}

	void FClassicSpot::TintAll(const FColour& Goal, int32 Steps) const
	{
		for (const auto& Actor : World.Actors()) { Actor->SetTint(Goal, Steps); }
	}

	void FClassicSpot::CoverAll(bool bOn) const
	{
		for (const auto& Actor : World.Actors())
		{
			Actor->Cover.bOn = bOn;
			if (bOn) { Actor->Cover.Colour = Cold; }
		}
	}

	void FClassicSpot::ClearAll(int32 Steps) const
	{
		for (const auto& Actor : World.Actors()) { Actor->Cover.FadeTo(Bare, Steps); }
	}
}
