#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicFade.h"

#include <array>
#include <optional>
#include <string_view>

namespace Psypher::Presentation
{
	/**
	 * The world map of the Classic game, from which she sets out from home: eight places, some of them open in a chapter. The view
	 * goes over to the one it stands on, and nearer to it before she goes there.
	 */
	class FClassicWorldMap
	{
	public:
		static constexpr std::string_view AnimationFile = "WORLDMAP.MBS", PictureFile = "WORLDMAP.FTX";
		static constexpr int32 Music = 4;
		static constexpr std::size_t PlaceCount = 8;

		/** `Atlas`: a pen with the map's own art. The chapter is counted from 1. */
		PSYPHERCORE_API FClassicWorldMap(const FClassicPen& InPen, const FClassicPen& InAtlas, int32 Book, int32 Chapter);

		/** A step of it, all dark as it begins and ends; the number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad, Simulation::FClassicFade& Light);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		bool IsOver() const { return Part == EPart::Over; }
		/** The script of the place she goes to (empty: it was left for where she came from). */
		std::string_view Taken() const { return bLeft ? std::string_view() : Script(Place); }

		/** Nothing but the pad is waited for; from near; the place it stands on, and whether she can go there. */
		bool CanChoose() const { return Part == EPart::Chooses; }
		bool IsNear() const { return Part == EPart::Near && NearGoal <= Nearness; }
		int32 StandsOn() const { return static_cast<int32>(Place); }
		bool IsOpen() const { return !Script(Place).empty(); }
		const FClassicYesNo* Question() const { return Asked ? &*Asked : nullptr; }
		const FClassicLine* Line() const { return Tells ? &*Tells : nullptr; }

	private:
		enum class EPart : uint8 { Comes, Chooses, Near, Leaves, Goes, Over };
		static constexpr float NearGoal = 2.0f;

		/** Words at a place of the screen, told anew as their message changes. */
		struct FLabel
		{
			int32 Message = 0;
			FClassicPen::FWords Words;
		};

		std::string_view Script(std::size_t Of) const;
		int32 Choose(const Simulation::FClassicPad& Pad);
		int32 Set(const Simulation::FClassicPad& Pad);
		void Tell(FLabel& Label, int32 Message) const;
		/** What can be done here, by the labels and the mark beside them. */
		void TellUse(int32 OfOpen);
		void Move();

		FClassicPen Pen, Atlas;
		std::size_t Chapter, Who;
		std::size_t Place;
		EPart Part = EPart::Comes;
		bool bBegun = false, bLeft = false;
		std::optional<FClassicLine> Tells;
		std::optional<FClassicYesNo> Asked;

		Simulation::FSprite Ground, Goer, Frame, Mark;
		std::array<Simulation::FSprite, PlaceCount> Flags;
		std::array<std::array<float, 2>, PlaceCount> LooksAt{}, StandsAt{};
		/** How near the view is, and is to come; where it looks, and where she stands. */
		float Nearness = 1.0f, Goal = 1.0f;
		std::array<float, 2> View{}, Stands{};
		FLabel Use, Take, Leave, Name;
	};
}
