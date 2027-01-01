#include "Presentation/Classic/ClassicDirector.h"

#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr float NoLength = 1.1920929e-07f;

		/** An alpha the scenes give in 128ths. */
		uint8 Alpha(int32 Parts) { return static_cast<uint8>(Parts * 255 / 128); }
		uint8 Grey(int32 Value) { return static_cast<uint8>(std::clamp(Value, 0, 255)); }

		std::array<uint8, 4> ColourOf(const FSceneKey& Key)
		{
			return {static_cast<uint8>(Key.Integers[0]), static_cast<uint8>(Key.Integers[1]), static_cast<uint8>(Key.Integers[2]),
				Alpha(Key.Integers[3])};
		}

		/** A share of what is left, in whole numbers. */
		uint8 Less(uint8 Now, int32 Steps) { return static_cast<uint8>(-static_cast<int32>(Now) / Steps + Now); }
	}

	FClassicDirector::FClassicDirector(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCamera& InCamera, FClassicStage& InStage,
		FClassicFade& InScreen, IClassicSceneHost& InHost)
		: FClassicActor(InWorld), Spot(InWorld, InStage), Flags(InFlags), Camera(InCamera), Stage(InStage), Screen(InScreen), Host(InHost)
	{
		Name = "dramaman";
		bBody = false;
	}

	std::span<const FClassicCommand> FClassicDirector::Commands() const
	{
		static constexpr FClassicCommand All[] = {{"FADE", FadesScreen, false, false}, {"FADE2", FadesBehind, false, false},
			{"SPOTLIGHT", Darkens, false, false}, {"SPOTLIGHT2", Dims, false, false}, {"SHAKE", Shakes, false, false},
			{"BGM", PlaysMusic, false, false}, {"BGM_CONTINUE", ResumesMusic, false, false}, {"BLUR_ON", BlurOn, false, false},
			{"BLUR_OFF", BlurOff, false, false}, {"CROSSFADE", CrossFades, false, false}, {"SHOCKWAVE", Shocks, false, false},
			{"PHOZON", LetsPhozons, false, false}, {"FADE_NEAR", FadesNear, false, false}, {"STAFF_ROLL_EXIT", EndsRoll, false, false}};
		return All;
	}

	bool FClassicDirector::Begin()
	{
		const auto& Numbers = Key.Integers;
		switch (State())
		{
		case FadesScreen: Screen.To(ColourOf(Key), Key.Length); break;
		case FadesBehind: Behind.To(ColourOf(Key), Key.Length); break;
		case Darkens:
			Spot.Darken(Story != nullptr ? Story->TrackActor(Numbers[0]) : nullptr, Key.Length, Numbers[1], (Numbers[2] & 1) != 0);
			break;
		case Dims: Spot.Dim(Story != nullptr ? Story->TrackActor(Numbers[0]) : nullptr, Key.Length); break;
		case Shakes: ShakeCamera(); break;
		case PlaysMusic: Host.PlayMusic(Numbers[0], Numbers[1] != 0); break;
		case ResumesMusic: Host.ResumeMusic(); break;
		case BlurOn:
			LeastBlur = static_cast<float>(Numbers[0]);
			MostBlur = static_cast<float>(Numbers[1]);
			bBlurs = true;
			break;
		case BlurOff: bBlurs = false; break;
		case CrossFades:
			bCrossing = bThere = false;
			Cross = 255;
			CrossSteps = std::max<int32>(1, Key.Length);
			bWanted = true;
			break;
		case Shocks:
			Wave = static_cast<uint8>(Numbers[0]);
			SwellGoal = std::bit_cast<float>(Numbers[1]);
			Swell = 1.0f;
			WaveSteps = std::max<int32>(1, Key.Length);
			break;
		case LetsPhozons:
		{
			FPhozons Source;
			Source.Left = Numbers[0];
			Source.AtOnce = std::min(Numbers[3] != 0 ? Numbers[3] : 1, Numbers[0]);
			Source.Width = std::max(1, Numbers[1]);
			Source.Height = std::max(1, Numbers[2]);
			Source.At = {Key.Values[0], Key.Values[1]};
			Sources.push_back(Source);
			break;
		}
		case FadesNear: FadeLanes(); break;
		case EndsRoll: Host.EndStaffRoll(Key.Length); break;
		default: return false;
		}
		return true;
	}

	void FClassicDirector::ShakeCamera()
	{
		const ECameraShakeAxis Axis = (Key.Flags & 1) != 0 ? ECameraShakeAxis::Horizontal : ECameraShakeAxis::Vertical;
		const FCameraShakeWave Wished{std::bit_cast<float>(Key.Integers[0]), std::bit_cast<float>(Key.Integers[1]),
			std::bit_cast<float>(Key.Integers[2]), std::bit_cast<float>(Key.Integers[3]), Key.Length};
		if (Wished.Position == 0.0f && Wished.Limit == 0.0f && Wished.Speed == 0.0f) { Camera.Damp(Axis, Wished.Decay, Wished.Ticks); }
		else { Camera.Shake(Axis, Wished); }
	}

	void FClassicDirector::FadeLanes()
	{
		const uint8 First = Grey(Key.Integers[0]), Last = Grey(Key.Integers[2]);
		// The first alpha is taken as it stands, in 255ths, where the last is in 128ths.
		Stage.FadeNear({First, First, First, Grey(Key.Integers[1])}, {Last, Last, Last, Grey(Key.Integers[3] * 255 / 128)},
			static_cast<float>(Key.Length));
	}

	void FClassicDirector::Act()
	{
		if (Begin()) { SetState(InScene); }
		if (!InStory())
		{
			bBlurs = false;
			Sources.clear();
		}
		bCrossing = bCrossing || bThere;
		if (bCrossing)
		{
			if (CrossSteps < 1) { bCrossing = false; }
			else
			{
				Cross = Less(Cross, CrossSteps);
				--CrossSteps;
			}
		}
		if (0 < WaveSteps)
		{
			Wave = Less(Wave, WaveSteps);
			Swell += (SwellGoal - Swell) / static_cast<float>(WaveSteps);
			--WaveSteps;
		}
	}

	void FClassicDirector::LetGo(FPhozons& Source)
	{
		auto& Random = World.Random;
		const auto Within = [&Random](int32 Span) { return static_cast<float>(static_cast<int32>(Random.Next()) % Span); };
		for (int32 Made = 0; Made < Source.AtOnce && 0 < Source.Left; ++Made, --Source.Left)
		{
			FClassicPhozon* Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Scene);
			if (Phozon == nullptr) { continue; }
			Phozon->Place[0] = Within(Source.Width) + Source.At[0] - static_cast<float>(Source.Width / 2);
			Phozon->Place[1] = Source.At[1] - Within(Source.Height) - static_cast<float>(Source.Height / 2);
			Phozon->Speed = {static_cast<float>(static_cast<int32>(Random.Next() & 7u) - 4), -2.0f};
		}
	}

	void FClassicDirector::Follow(bool bHeld)
	{
		Spot.Follow(bHeld);
		Behind.Step(bHeld);
		if (!bHeld)
		{
			for (FPhozons& Source : Sources) { LetGo(Source); }
			std::erase_if(Sources, [](const FPhozons& Source) { return Source.Left <= 0; });
		}
		const bool bKeeps = bBlurs && !IsCrossing();
		if (bKeeps && !bBlurring) { bThere = false; }
		bBlurring = bKeeps;
		bWanted = bWanted || bKeeps;
	}

	void FClassicDirector::EndScene() { Spot.PutRight(); }

	uint8 FClassicDirector::KeptOpacity() const
	{
		if (IsCrossing()) { return Cross; }
		if (!bBlurring || !bThere) { return 0; }
		constexpr float Deepest = 64.0f;
		const float X = World.Around(Camera.Place[0]) - World.Around(Camera.LastPlace[0]);
		const float Y = Camera.Place[1] - Camera.LastPlace[1];
		const float Way = std::sqrt(Y * Y + X * X);
		const float Between = MostBlur - LeastBlur;
		if (std::fabs(Between) < NoLength) { return 0; }
		const float Held = LeastBlur <= Way ? (MostBlur < Way ? MostBlur : Way) : LeastBlur;
		const float Share = (Held - LeastBlur) / Between;
		return std::fabs(Share) < NoLength ? uint8{0} : static_cast<uint8>(TruncateToInt32(Share * Deepest));
	}

	uint8 FClassicDirector::WaveOpacity() const
	{
		return 0 < WaveSteps ? static_cast<uint8>(std::min(static_cast<int32>(Wave) * 255 >> 7, 255)) : uint8{0};
	}
}
