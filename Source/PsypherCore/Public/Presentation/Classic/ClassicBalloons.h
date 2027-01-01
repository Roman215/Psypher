#pragma once

#include "Presentation/SceneBalloon.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Text/ClassicText.h"
#include "Text/GameTables.h"

#include <list>

namespace Psypher::Simulation { class FClassicCamera; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The words said in a scene of the Classic game, and how a balloon with each is placed. */
	struct FClassicWords
	{
		std::vector<std::string> Messages;
		std::vector<FBalloonMessagePlacement> Layouts;
	};

	/**
	 * The balloons of the Classic game's scenes. Each stands by the one who speaks, in the screen's units whatever the view's
	 * scale, its tail toward them; its letters appear one by one, and it goes when their time is over.
	 */
	class FClassicBalloons
	{
	public:
		/** What its letters are drawn from: the second font's picture. */
		PSYPHERCORE_API FClassicBalloons(const FLettering& Letters, uint32 FontPicture);

		/** The colours the player has chosen for them. */
		uint8 Theme = FirstBalloonTheme;

		/** A scene begins: the words its keys name. */
		PSYPHERCORE_API void Use(FClassicWords InWords);
		/** A key's: opened by the views as the frame was drawn by. */
		PSYPHERCORE_API void Open(Simulation::FClassicActor& Speaker, const FSceneKey& Key, const FDisplayList& Views,
			const Simulation::FClassicWorld& World, const Simulation::FClassicCamera& Camera);
		/** Words of the game's own said outside a scene, so far from who says them, its time so many steps. */
		PSYPHERCORE_API void Say(Simulation::FClassicActor& Speaker, const std::string& Text, const std::array<float, 2>& Offset, int32 Steps,
			const FDisplayList& Views, const Simulation::FClassicWorld& World, const Simulation::FClassicCamera& Camera);
		/** A sign over somebody that stays until it is taken back: another before it goes. */
		PSYPHERCORE_API void Mark(Simulation::FClassicActor& Whom, const std::string& Text, const std::array<float, 2>& Offset, const FDisplayList& Views,
			const Simulation::FClassicWorld& World, const Simulation::FClassicCamera& Camera);
		PSYPHERCORE_API void Unmark();
		PSYPHERCORE_API void CloseAll();
		/** The line said last is shown whole from now on; false when it was so already, or, `bOnceThere`, had all appeared. */
		PSYPHERCORE_API bool ShowWhole(bool bOnceThere);
		/** A frame of them, the actors in their places. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World,
			const Simulation::FClassicCamera& Camera, bool bHeld);
		std::size_t Count() const { return Shown.size(); }

	private:
		using FPoint = std::array<float, 2>;
		struct FBalloon
		{
			/** Its shape, and the time it has. */
			FSceneBalloon Shape;
			FClassicTextLayout Text;
			FClassicTextBox Box;
			std::string Speaker;
			/** The line in it (none of the scene's: -1). */
			int32 Line = -1;
			/** Where it stands: from the speaker's place (or from none), in the area or (once it is fixed) on the screen. */
			FPoint Place{};
			FPoint Offset{};
			bool bFixed = false;
			/** The speaker's box as last seen and the place they had on the screen then. */
			std::optional<std::array<FPoint, 2>> Seen;
			FPoint SeenAt{};
			std::array<FPoint, 2> Tail{};
			int32 Age = 0;
			bool bMark = false;
		};

		/** One of words placed by its speaker, of a shape and a time, in the simple style or not. */
		FBalloon& Place(Simulation::FClassicActor& Speaker, const std::string& Text, FPoint Offset, const FBalloonMessagePlacement* Layout, uint32 Flags,
			int32 Length, bool bSimple, const FDisplayList& Views, const Simulation::FClassicWorld& World, const Simulation::FClassicCamera& Camera);
		void DrawOne(FDisplayList& List, const Simulation::FClassicWorld& World, const FPoint& Steadied, bool bHeld, FBalloon& Balloon);
		void PointTail(FBalloon& Balloon, Simulation::FClassicActor& Speaker, const FPoint& Origin,
			const std::function<FPoint(const FPoint&)>& OnScreen);
		void DrawLetters(FDisplayList& List, const FPoint& Origin, bool bHeld, FBalloon& Balloon) const;

		FLettering Letters;
		FClassicTextSettings Settings;
		uint32 Font;
		FClassicWords Words;
		/** The line said last, and those asked to be shown whole. */
		int32 Last = 0;
		std::vector<bool> Whole;
		FBalloonStack Stack;
		std::list<FBalloon> Shown;
	};
}
