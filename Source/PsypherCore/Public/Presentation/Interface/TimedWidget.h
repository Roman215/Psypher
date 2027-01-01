#pragma once

#include "Presentation/Interface/Widget.h"

namespace Psypher
{
	class FRefinedObjects;
	class FRefinedPlayer;
	class FStageScreens;
}

namespace Psypher::Presentation
{
	/** What the cockpit shows this frame. */
	struct FCockpitFrame
	{
		const FRefinedPlayer& Player;
		const FRefinedObjects& Objects;
		const FStageScreens& Screens;
		/** A body that takes part in the battle is about. */
		bool bBattle = false;

		PSYPHERCORE_API FCockpitFrame(const FRefinedPlayer& InPlayer, const FRefinedObjects& InObjects,
			const FStageScreens& InScreens);
	};

	/** A window of the cockpit that comes up when something wakes it, stays a while and goes again. */
	class FTimedWidget : public FWidget
	{
	protected:
		/** It stays this long after each waking. */
		explicit FTimedWidget(int32 InStays = 900) : Stays(InStays) {}

		/** Kept up while she is at her items. */
		bool bStaysForItems = true;

		void Wake() { FramesLeft = Stays; }
		bool Awake() const { return FramesLeft != 0; }
		/** She has been at her items for a while, for which it stays. */
		PSYPHERCORE_API bool KeptForItems(const FCockpitFrame& Frame) const;
		/** Gone until it is woken. */
		PSYPHERCORE_API void StartAsleep();
		/** The windows' common rule: always up in a lesson and in the lessons' own round; never in a scene nor over a battle's
		 * results; up while she walks or strikes, while a battle's fighters are about, and for a while after each change of
		 * what she does. */
		PSYPHERCORE_API bool ShownByPlay(const FCockpitFrame& Frame);
		/** Faded in while it is to show, let go once it is not. */
		PSYPHERCORE_API void Follow(bool bShown, int32 InOver = FadesInOver);
		static constexpr int32 FadesInOver = 20;
		PSYPHERCORE_API void StepOwn() override;

	private:
		int32 Stays;
		int32 FramesLeft = Stays;
		uint16 SeenAction = 0xFFFF;
	};

	/** A window without a picture of its own: what it carries on the stage is seen as far as it is up. */
	class FStageWindow final : public FTimedWidget
	{
	public:
		FStageWindow() { Colour.FadeAlphaTo(0, 0); }
		/** Up by the common rule, where it may be up at all. */
		void FollowPlay(const FCockpitFrame& Frame, bool bAllowed = true) { Follow(bAllowed && ShownByPlay(Frame)); }
	};

	/** She is at her items, the ring up or an item in use: what stands over the stage makes way. */
	PSYPHERCORE_API bool AtHerItems(const FRefinedPlayer& Player);
}
