#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>

namespace Psypher
{
	/**
	 * The round's map over the stage: at an exit, up for as long as she presses on toward it, when a button takes the way
	 * out; otherwise called up and sent away as the player likes while the stage plays on, or brought up at a glance by the
	 * right stick, to fade a while after she moves on. The right stick moves it about.
	 */
	class PSYPHERCORE_API FRoundMapScreen final : public FInterfaceScreen
	{
	public:
		enum class EUse { None, Exit, Shown, Glanced };

		/** Up at an exit of a kind (PortalKind), a place on the round's map in the middle. */
		void AskExit(std::array<float, 2> InMiddle, int32 InKind);
		void Show(std::array<float, 2> InMiddle);
		void Glance(std::array<float, 2> InMiddle);

		EUse Use() const { return Used; }
		int32 ExitKind() const { return Kind; }
		/** The way out was taken, once it has closed. */
		bool Taken() const { return bTaken; }
		/** Shown, it offers the way to the check points: none while a battle holds the doors, nor in a round where she
		 * knew none as she came onto the stage. */
		bool OffersCheckPoints() const { return bOffers && Used != EUse::None; }
		/** It went for the check points' map, the last time it closed. */
		bool WentToCheckPoints() const { return bWent; }
		const std::array<float, 2>& Middle() const { return At; }
		/** How much of it shows, from 1 down as a glance fades. */
		float Opacity() const { return Alpha; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		void Ask(EUse InUse, std::array<float, 2> InMiddle);
		/** It is up for what it was last asked for, from the first frame of it on. */
		void Begin();
		/** Its frame as its use has it, before the right stick's. */
		void RunUse(FScreenFrame& Frame);

		std::array<float, 2> At{};
		EUse Used = EUse::None, Asked = EUse::None;
		int32 Kind = 0;
		float Alpha = 1.0f;
		/** The frames since she last stood or moved it, at a glance. */
		int32 Waited = 0;
		bool bTaken = false, bOffers = false, bWent = false;
	};
}
