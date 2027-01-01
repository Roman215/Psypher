#pragma once

#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	/**
	 * An after-image of the player's crouching thrust (shot kind 0xF7): a copy of her body, in her colours, that waits
	 * out its delay, lunges up and on as the thrust's first level does, striking with its own attack, then fades out where
	 * it stands, drawn in to her the while. It plays her own animations, and its frames run out once it has faded.
	 */
	class FAfterImageShot final : public FRefinedShot
	{
	public:
		static constexpr int32 Kind = 0xF7;

		/** Made by its owner as the thrust looses it: at the owner's place, facing its way. */
		PSYPHERCORE_API FAfterImageShot(FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Its frames, as the thrust sets them (its own entry sets them again). */
		void SetFrames(int32 Frames) { SetFramesLeft(Frames); }
		/** Its tint (red, green and blue, then alpha), which it fades in to and out of. */
		uint32 Tint = 0xFF000000u;
		/** The owner's action as it was loosed. */
		int32 OwnerAction = -1;

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		/** The level of the thrust it lunges as, which nothing sets: the first's. */
		int32 Level = 0;
		/** Its tint's colour with an alpha, as its fades read it. */
		FSpriteColour TintAt(uint8 Alpha) const;
		/** It lunges as the thrust's level gives: speeds across and up. */
		std::array<float, 2> Lunge() const;
		/** It is drawn in to its owner by a share that grows with its age, and loses its speed across by it. */
		void DrawIn();
	};
}
