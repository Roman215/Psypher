#pragma once

#include "Formats/ItemTree.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/StageCockpit.h"
#include "Presentation/Interface/TimedWidget.h"
#include "Simulation/Objects/RadarSign.h"

#include <map>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/** A stage as its radar shows it. */
	struct FRadarStage
	{
		/** The scene's set whose first texture is the stage's small picture (none: it has no radar), and how that is cut. */
		std::optional<uint32> Picture;
		FStageTreeFields Cut;
		/** The stage's two corners. */
		std::array<float, 2> Least{}, Most{};
		/** Nothing is seen on it as long as she is there: a stage that is dark or flown through, or one a giant of the last
		 * battles comes to. */
		bool bJammed = false;
	};

	/**
	 * The radar: the stage's own small picture about the camera's place in a window of the cockpit, with a sign for each
	 * body at its place, playing what the body does, one for each way out she knows of, and the camera's frame; or the
	 * words for a radar that is jammed.
	 */
	class FStageRadar final : public FTimedWidget, public ICockpitGauge
	{
	public:
		explicit FStageRadar(const FInterfaceArtwork& InArtwork);

		/** Each body's signs, by the animations the body plays. */
		std::map<const FSpriteAnimationSet*, std::map<ERadarSign, FSpriteSheet>> Signs;
		/** She has come to a stage. */
		void Enter(const FRadarStage& Stage);
		void Follow(const FCockpitFrame& Frame) override;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		void StepOwn() override;

	private:
		/** A body's sign this frame. */
		struct FSign
		{
			const FSpriteSheet* Sheet = nullptr;
			int32 Animation = 0;
			float Time = 0.0f;
			std::array<float, 2> Place{}, Scale{};
			float Turn = 0.0f;
			bool bMirrored = false;
			uint8 Opacity = 0xFF;
			int32 Layer = 0;
		};
		void FollowExits(const FCockpitFrame& Frame);
		void FollowBodies(const FCockpitFrame& Frame);
		void DrawStage(FDisplayList& List, const FScreenMask& Mask, uint8 Opacity) const;

		const FInterfaceArtwork& Artwork;
		FRadarStage Shown;
		/** The window's size, the stage's scale in it, and how much of the stage's picture shows. */
		std::array<float, 2> Size{};
		float Magnified = 1.0f, Background = 0.0f;
		/** The camera's place, and how far it sees across. */
		std::array<float, 2> Camera{};
		float SeenAcross = 0.0f;
		/** A lap of a looping stage (none: 0). */
		float Lap = 0.0f;
		/** The signs' share against the words', of 255. */
		int32 Share = 0xFF;
		bool bHeld = false;
		std::vector<std::unique_ptr<FSpriteWidget>> Exits;
		std::vector<FSign> Bodies;
		/** A body's sign as it is drawn. */
		Simulation::FSprite Sign;
		FSpriteWidget Seen, Jam;
	};
}
