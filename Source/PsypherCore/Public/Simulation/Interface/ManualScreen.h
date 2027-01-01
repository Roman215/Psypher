#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	/**
	 * The game's manual (Refined): its pages side by side, passed from one to the next while left or right is held and stopping
	 * at the first and the last. The pages are read as it nears them: it opens once those it begins by are.
	 */
	class PSYPHERCORE_API FManualScreen final : public FInterfaceScreen
	{
	public:
		/** The frames its dark comes and goes over. */
		static constexpr int32 Darkens = 10;
		/** The pages kept to either side of the one shown. */
		static constexpr int32 KeptAside = 2;

		explicit FManualScreen(int32 InPages) : PageCount(InPages) {}

		int32 Pages() const { return PageCount; }
		int32 Page() const { return Shown; }
		/** How far the pages have passed, of a page's width: the next comes in above 0, the one before below. */
		float Passed() const;
		/** The pages it begins by are read. */
		void BeginShowing() { bRead = true; }
		bool Shows() const { return bRead; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		/** Where it comes to rest the way it goes, in hundredths of a page. */
		float Goal() const;
		void Pass();
		/** Passed on toward one side: faster while it is asked each frame, and to rest on a page once it is not. */
		void Push(float ToSide);

		int32 PageCount, Shown = 0;
		bool bRead = false;
		/** Where it stands, in hundredths of a page, its pace and the side it goes to (0: at rest). */
		float At = 0.0f, Pace = 0.0f, Side = 0.0f;
		/** Asked on since it last moved; and turned about before it came to the next page. */
		bool bPushed = false, bTurnedBack = false;
	};
}
