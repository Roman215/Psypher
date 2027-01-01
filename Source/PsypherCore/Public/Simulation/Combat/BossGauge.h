#pragma once

#include "Foundation/Types.h"

#include <array>
#include <cstddef>
#include <optional>

namespace Psypher
{
	class FRefinedObject;
	struct FRefinedParameters;

	/**
	 * A boss's gauge, of the four the in-stage interface keeps: the body it follows and, in its main form (a middle
	 * boss's), a bar of the body's hit points scaled by the stage's level and a reserve five bars deep. Strikes empty the
	 * bar rather than the body; each bar emptied breaks (the body is knocked down or staggers and its class is told), is
	 * filled again and taken from the reserve, the more the longer the gauge's clock has run; with the reserve all but
	 * spent the gauge stands aside and the body is struck as any other. Its screen fades in as it is taken up, and its
	 * clock runs only while the screen shows and for a while after each time the player is struck.
	 */
	struct FBossGauge
	{
		/** The body it follows (none once that is gone). */
		FRefinedObject* Body = nullptr;
		/** Taken up; in its main form; its bar still standing in for the body's hit points. */
		bool bInUse = false, bMain = false, bActive = false;
		/** Its bar and the bar's most; its reserve and the reserve's most (five bars). */
		int32 Bar = 0, BarMost = 100, Reserve = 0, ReserveMost = 100;
		/** Its entry: the scale of the body's hit points and the time it reckons breaks against, in seconds. */
		float Scale = 0.0f;
		int32 Seconds = 0;
		/** Frames its clock has run since its last break, and frames since the player was last struck (counted up to
		 * the gauge's stop). */
		int32 Running = 0, SinceStruck = 0;
		/** Its screen's colour (its alpha last), the colour it fades toward and the frames left; whether a fade in or a
		 * fade out was asked (each let go once no frames are left). */
		std::array<uint8, 4> Colour{0xFF, 0xFF, 0xFF, 0x00};
		std::array<uint8, 4> FadeTarget{0xFF, 0xFF, 0xFF, 0x00};
		int32 FadeFrames = 0;
		bool bFadingIn = false, bFadingOut = true;

		/** Its screen shows (its alpha above none). */
		bool Shown() const { return Colour[3] != 0; }
	};

	/** The in-stage interface's boss gauges as gameplay reads them. */
	class FBossGauges
	{
	public:
		explicit FBossGauges(const FRefinedParameters& InParameters) : Parameters(InParameters) {}

		/** The kind of gauge a middle boss's entry is read by, and a round boss's, which is read by the mode. */
		static constexpr int32 MiddleBossKind = 2, RoundBossKind = -1;

		/**
		 * A boss appears: the first gauge not in use takes it up (none when all four are, or when it has one), in its
		 * main form or not, its entry by its kind (a middle boss's 2) and the stage's level, or, a round's boss of kind
		 * -1, by the stage manager's mode and the stage's level; a gauge in its main form scales the body's hit points
		 * and their most by its entry (none found: by nothing).
		 */
		PSYPHERCORE_API void Assign(FRefinedObject& Body, bool bMain, int32 Kind, int32 StageLevel, int32 StageMode);
		/** The gauge following the body, whatever its form (none). */
		PSYPHERCORE_API const FBossGauge* Of(const FRefinedObject& Body) const;
		/** The gauge standing in for the body's hit points (none once its reserve is spent). */
		PSYPHERCORE_API FBossGauge* StandingFor(const FRefinedObject& Body);
		/**
		 * Damage (a heal when negative) a gauge takes in its body's place: its bar emptied breaks (true): taken from the
		 * reserve, its clock started again, the body's class told, the bar filled.
		 */
		PSYPHERCORE_API bool Damage(FBossGauge& Gauge, int32 Amount);
		/**
		 * The interface's pass over the gauges, after the objects' logic: each one's update (a bar not standing in
		 * mirrors its body's hit points; its screen faded in while in use, out when not; its clock run while it shows
		 * and the player was struck lately), then its screen's fade stepped.
		 */
		PSYPHERCORE_API void Update();
		/** The player was struck: every gauge's clock may run again. */
		PSYPHERCORE_API void PlayerStruck();
		/** The battle is over: every gauge let go, its screen fading out. */
		void Release();
		/** The stage is left: every gauge let go and off the screen, its fade spent behind the dark between stages. */
		void PutAway();
		/** A body is gone: no gauge follows it any longer (one taken up stays so). */
		void Forget(const FRefinedObject& Gone);

		/** In the order they stand in on the screen. */
		const std::array<FBossGauge, 4>& All() const { return Gauges; }
		/** Of three, the first of the two that stand together, a body's and its owner's (none: all alike). */
		const std::optional<std::size_t>& Pair() const { return PairAt; }

	private:
		std::array<FBossGauge, 4> Gauges;
		std::optional<std::size_t> PairAt;
		const FRefinedParameters& Parameters;
	};
}
