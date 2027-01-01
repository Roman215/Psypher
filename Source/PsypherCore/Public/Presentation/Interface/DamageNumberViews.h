#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Simulation/Interface/DamageNumbers.h"

#include <functional>
#include <memory>
#include <vector>

namespace Psypher { struct FRefinedParameters; }

namespace Psypher::Presentation
{
	struct FInterfaceFrame;

	/** A digit of a number that rises from a body: it opens a while after the one before it, holds, and closes. */
	class FRisingDigit final : public FSpriteWidget
	{
	public:
		FRisingDigit(const FInterfaceArtwork& Artwork, int32 InDigit, int32 InDelay, int32 InHold);

		/** One frame of its steps, before it is drawn. */
		void Follow();
		bool Gone() const { return Step == EStep::Gone; }

	protected:
		void StepOwn() override;

	private:
		enum class EStep : uint8 { Waiting, Opening, Holding, Closing, Gone };
		EStep Step = EStep::Waiting;
		const int32 Digit;
		int32 Delay, Hold;
	};

	/** The numbers of the hit points bodies lose and regain, each rising from where it was raised until its digits close. */
	class FDamageNumberViews
	{
	public:
		PSYPHERCORE_API explicit FDamageNumberViews(const FInterfaceArtwork& InArtwork);

		PSYPHERCORE_API void Follow(const FDamageNumbers& Raised, const FInterfaceFrame& Frame);
		/** One more, from its place in a view, its digits held for so many frames. */
		PSYPHERCORE_API void Raise(const FDamageNumber& Number, int32 View, int32 Hold);
		/** A frame of all of them, each as near as what is seen has it. */
		PSYPHERCORE_API void Advance(const std::function<float(float)>& NearerX);
		/** Where a body's number holds, by the game's parameters. */
		PSYPHERCORE_API static int32 HoldsFor(const FRefinedParameters& Parameters);
		/** Those there are as a menu comes up stand still under it, unseen, until it is let go; what is raised meanwhile goes on. */
		PSYPHERCORE_API void Hold(bool bHold);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		struct FRising
		{
			FWidget Root;
			std::vector<FRisingDigit*> Digits;
			std::array<float, 2> Place{};
			float Scale = 1.0f;
			bool bFresh = true, bOnScreen = false;
		};

		const FInterfaceArtwork& Artwork;
		std::vector<std::unique_ptr<FRising>> Numbers;
	};
}
