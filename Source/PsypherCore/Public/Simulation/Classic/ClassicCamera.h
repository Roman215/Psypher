#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicSight.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/StageCameraShake.h"

#include <optional>

namespace Psypher::Simulation
{
	/** The Classic game's camera: one of its area's actors, which a scene moves by a track of its own. */
	class FClassicCamera final : public FClassicActor
	{
	public:
		PSYPHERCORE_API explicit FClassicCamera(FClassicWorld& InWorld);

		PSYPHERCORE_API std::span<const FClassicCommand> Commands() const override;

		/** How large it shows the area. */
		float Zoom = 1.0f;
		/** How far its shaking puts what is seen from its place. */
		FPoint Shaken{};

		/** The one it goes with while no scene plays, looking ahead of them (none: it stays); and where what is seen may lie: left, top, right,
		 * bottom (none, or while it is free: anywhere; at the sides, only where places do not go round). */
		const FClassicActor* Leader = nullptr;
		std::optional<std::array<float, 4>> Bounds;
		bool bFree = false;

		/** What a picture going so far across shows of the area: about the same place, or as much farther in as its ends ask; where it has no
		 * more to show it goes less far. `Beside`: so far beside the view's own middle, where there is that much to be seen. */
		PSYPHERCORE_API FClassicSight SightOf(float Across, float Beside = 0.0f) const;

		/** Whatever a scene has begun of it is over: its moves, its zoom, its drift. */
		PSYPHERCORE_API void Rest();
		/** A scene shakes it; `Damp` changes how that shaking dies out, and how long it lasts. */
		PSYPHERCORE_API void Shake(ECameraShakeAxis Axis, const FCameraShakeWave& Wave);
		PSYPHERCORE_API void Damp(ECameraShakeAxis Axis, float Decay, int32 Steps);
		/** Up and down for a foe's weight, beside whatever else shakes it (all it can hold at once: nothing). */
		PSYPHERCORE_API void ShakeToo(const FCameraShakeWave& Wave);
		PSYPHERCORE_API void StopShaking();
		/** Nothing shakes it up and down any more. */
		PSYPHERCORE_API void Steady();
		/** One heavy blow: to the left, up, right and down again within ten steps. */
		void Jolt()
		{
			JoltStep = 0;
			Jolted = {};
		}
		/** It would tremble by chance for so many steps: the game draws how, and then clears it before it is seen. */
		PSYPHERCORE_API void Tremble(int32 Steps) { TremblesFor = Steps; }
		/** In its next step it goes to a place, not to whom it goes with. */
		PSYPHERCORE_API void LookTo(const FClassicLook& Look);
		/** In its next step it is there across, as far as it may be from whom it goes with. */
		void LookAcrossTo(float X) { LooksAcross = X; }
		/** In its next step it stays as high as it is. */
		void HoldHeight() { bHoldsHeight = true; }
		/** From where it is it comes back to whom it goes with: nothing of the way in its next step, more of it in each after. */
		void ComeBack() { ShareOfWay = 0.0f; }

		/** While all stands still it goes over to a place, and then back to where it was, in each step so much of the way; where nothing has a
		 * turn at all it is told each. */
		PSYPHERCORE_API void LookAside(const FPoint& At, float Share = 0.7f);
		PSYPHERCORE_API void LookBack();
		PSYPHERCORE_API void StepAside();
		/** It goes on from where it was. */
		PSYPHERCORE_API void EndAside();
		/** It looks back, and goes on from there in the next step it is asked: true then. */
		PSYPHERCORE_API bool LooksBack();

		/** In one of the areas the ground quakes now and then, by how often it was asked how near the view may show it: so often it was already. */
		void SetQuakeClock(uint32 InAsked) { Asked = InAsked; }

	private:
		enum EDoing : uint8 { Moves = 7, MovesEasing = 8, Drifts = 10 };
		enum class EEase : uint8 { Away, Near, Over };

		void Act() override;
		/** Its states move it themselves. */
		void Move() override {}
		void Follow();
		void GoAside();
		/** Where the foes are to whom it goes with, and how far on the whole, each by the life it has in all and a boss for ten such. */
		struct FFoesAbout
		{
			bool bLeft = false;
			bool bRight = false;
			float Distance = 0.0f;
		};
		FFoesAbout FoesAbout(float X) const;
		/** The least and the greatest it shows the area at now. */
		std::array<float, 2> Ends();
		void KeepZoom();
		/** How high the ground is under it, for one so high (none: nothing). */
		std::optional<float> GroundAt(float Height) const;
		void KeepWithinBounds();
		void StepMove();
		void StepEasing();
		void StepDrift();
		void BeginZoom();
		void StepZoom();
		/** Its place brought within the area, its shaking, and what is seen from there. */
		void Look();
		void StepJolt();

		EEase MoveEase = EEase::Over;
		EEase ZoomEase = EEase::Over;
		FPoint Goal{};
		FPoint Wish{};
		float SpeedsUp = 1.0f;
		float SlowsDown = 1.0f;
		float ZoomGoal = 1.0f;
		float ZoomWish = 0.0f;
		float ZoomPace = 0.0f;
		float ZoomSpeedsUp = 1.0f;
		float ZoomSlowsDown = 1.0f;
		float DriftWish = 0.0f;
		float Drift = 0.0f;
		float DriftSpeedsUp = 1.0f;
		/** How far it is from the one it goes with. */
		FPoint Off{};
		/** In its next step it looks where they look, whatever foes are about. */
		bool bLooksAhead = false;
		/** Where it is to look in the next step, and how much of its way it goes in each until that is all of it. */
		std::optional<FClassicLook> LooksTo;
		std::optional<float> LooksAcross;
		float ShareOfWay = 1.0f;
		bool bHoldsHeight = false;
		/** Where it looks aside to, and where it was before. */
		FPoint Aside{};
		std::optional<FPoint> Left;
		float ShareAside = 0.0f;
		bool bGoesBack = false;
		/** What shakes it, a scene's before all others; of those that last the last one is seen. */
		struct FShaking
		{
			FCameraShakeWave Across;
			FCameraShakeWave Down;
			bool Lasts() const { return 0 < Across.Ticks || 0 < Down.Ticks; }
		};
		std::array<FShaking, 8> Shakes;
		int32 TremblesFor = 0;
		uint32 Asked = 0;
		/** The step of the jolt it is in (none: -1), and how far that puts what is seen from its place. */
		int32 JoltStep = -1;
		FPoint Jolted{};
	};
}
