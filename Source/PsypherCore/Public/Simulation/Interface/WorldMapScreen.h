#pragma once

#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Story/Story.h"

#include <array>
#include <optional>

namespace Psypher
{
	/**
	 * The world, gone over between the rounds (Refined): the areas the story has opened, the one it is in marked apart, her
	 * marker walking to the one chosen; taken, the map closes in on it as she goes. The village and her base are asked for by
	 * buttons of their own, and a chapter gone through already may be chosen to play in again.
	 */
	class PSYPHERCORE_API FWorldMapScreen final : public FInterfaceScreen
	{
	public:
		/** The places on the map, by their areas' rounds in order, the village's among them; and the answer for her base. */
		static constexpr int32 Places = 10;
		static constexpr int32 Village = FStory::Town - 1;
		static constexpr int32 ToBase = -1;

		/** The map of a story, which is moved to another of its chapters as that is chosen; its sprites are its own. */
		FWorldMapScreen(FStory& InStory, const FSpriteAnimationSet* Sprites);

		/** The place chosen, and the one answered or her base, once the map has gone (none before). */
		int32 Choice() const { return Chosen; }
		std::optional<int32> Answered() const { return Closed() && Answer ? Answer : std::nullopt; }

		/** The map's animation and place, and how near it is seen. */
		int32 MapPicture() const { return Map.Playing(); }
		const std::array<float, 2>& Pan() const { return Place; }
		float Zoom() const { return Scale; }
		/** Its frame's animation, her marker's and where it stands; each area's mark (-1: none) and where. */
		int32 FrameAnimation() const { return Panel.Playing(); }
		int32 Marker() const { return HerMarker; }
		const std::array<float, 2>& MarkerPlace() const { return HerPlace; }
		struct FMark
		{
			int32 Animation = -1;
			std::array<float, 2> Place{};
		};
		const std::array<FMark, Places>& Marks() const { return AreaMarks; }
		/** What is told beside the map: up from its opening until it closes, as it stood while a place was chosen. */
		struct FTold
		{
			int32 Chapter = 0, Reached = 0;
			bool bVillageOpen = false;
			/** The line that names the place chosen; the story is there; the level of its foes (none where none may be gone
			 * to). */
			int32 Name = 0;
			bool bStoryHere = false;
			std::optional<int32> Level;
		};
		const FTold& Told() const { return Words; }
		bool Closing() const { return bGoing; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		void SetUp(FScreenFrame& Frame);
		/** A word told but once, with her first chapter to go back to or the village first open; true once there is none, or it
		 * has gone. */
		bool ToldOnce(FScreenFrame& Frame);
		/** A frame of choosing: the buttons, the map after them, and the place taken. */
		void Choosing(FScreenFrame& Frame);
		/** A question's answer awaited: yes leads to a place, anything else back to choosing. */
		void Asking(FScreenFrame& Frame, int32 Message, int32 Answers);
		/** Another chapter played from now on, by the two buttons. */
		void ChooseChapter(FScreenFrame& Frame);
		/** The place the map's row leads to one way (none: it leads nowhere). */
		std::optional<int32> Toward(std::size_t Way) const;

		/** The map brought over the place chosen, her marker and the marks to their places on it. */
		void Follow(const FScreenFrame& Frame, bool bGoes);
		void MovePan(const FRefinedParameters& Parameters);
		void Tell(const FScreenFrame& Frame);
		/** A place's corner on the map, as it is or as it is drawn. */
		std::optional<std::array<float, 2>> Corner(int32 InPlace, bool bDrawn) const;
		void Pose();

		FStory& Story;
		/** The map itself, whose boxes say where its places are. */
		FScreenSprite Map;
		int32 Chosen = 0, HerMarker = -1;
		std::optional<int32> Answer;
		std::array<float, 2> Place{}, HerPlace{};
		float Scale = 1.0f;
		std::array<FMark, Places> AreaMarks{};
		FTold Words;
		bool bGoing = false;
	};
}
