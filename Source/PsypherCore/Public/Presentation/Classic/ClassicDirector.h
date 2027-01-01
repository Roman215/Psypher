#pragma once

#include "Presentation/Classic/ClassicSpot.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Simulation/Classic/ClassicFade.h"

namespace Psypher::Simulation { class FClassicFlags; }

namespace Psypher::Presentation
{
	/** What a scene asks for that is not its actors': its voice, the balloons with its words, and the music. */
	class IClassicSceneHost
	{
	public:
		virtual void PlayVoice(int32 Sound) = 0;
		virtual bool VoicePreparing() const = 0;
		virtual void ResumeVoice() = 0;
		virtual void StopVoice() = 0;
		virtual void OpenBalloon(Simulation::FClassicActor& Speaker, const FSceneKey& Key) = 0;
		virtual void CloseBalloons() = 0;
		/** A music by its number (below 0: none any more), held back until it is resumed when asked so. */
		virtual void PlayMusic(int32 Number, bool bPaused) = 0;
		virtual void ResumeMusic() = 0;
		virtual void EndStaffRoll(int32 Steps) = 0;
		/** Nobody fights where it is played, at home or where the doors stand open: its lines can be put on there, and the area
		 * goes on as it was. */
		virtual bool IsPeaceful() const { return false; }
		/** The button that puts a line on is pressed; what that does first is to show it whole (false: it was). */
		virtual bool PutsLineOn() const { return false; }
		virtual bool ShowLineWhole() { return false; }
		/** The voice goes on from so many milliseconds of it. */
		virtual void PlayVoiceFrom(int32 /*Sound*/, uint32 /*Milliseconds*/) {}
		/** It is heard from a place in the area. */
		virtual void PlaceVoice(float /*X*/) {}

	protected:
		~IClassicSceneHost() = default;
	};

	/** The track of a scene's own effects: the screen's colours, a light on one, the camera's shaking, phozons. */
	class FClassicDirector final : public Simulation::FClassicActor
	{
	public:
		PSYPHERCORE_API FClassicDirector(Simulation::FClassicWorld& InWorld, const Simulation::FClassicFlags& InFlags,
			Simulation::FClassicCamera& InCamera, FClassicStage& InStage, Simulation::FClassicFade& InScreen, IClassicSceneHost& InHost);

		PSYPHERCORE_API std::span<const Simulation::FClassicCommand> Commands() const override;

		/** What comes once the actors are in their places: the light on one of them, the colour behind the balloons. */
		PSYPHERCORE_API void Follow(bool bHeld);
		/** The scene is over: what it has begun of these is too. */
		PSYPHERCORE_API void EndScene();

		FClassicSpot Spot;
		/** The colour over the area and its actors, under the words. */
		Simulation::FClassicFade Behind;

		/** What is seen at this step's end is to be kept; the owner says when it has been. */
		bool WantsPicture() const { return bWanted; }
		void PictureKept()
		{
			bWanted = false;
			bThere = true;
		}
		/** How much of the kept picture lies over all. */
		PSYPHERCORE_API uint8 KeptOpacity() const;
		/** What is seen shown once more, larger, over itself (an opacity of 0: not). */
		PSYPHERCORE_API uint8 WaveOpacity() const;
		float WaveScale() const { return Swell; }

	private:
		enum EDoing : uint8
		{
			FadesScreen = 1,
			FadesBehind = 2,
			Darkens = 3,
			Dims = 4,
			Shakes = 5,
			PlaysMusic = 6,
			ResumesMusic = 7,
			BlurOn = 8,
			BlurOff = 9,
			CrossFades = 10,
			Shocks = 11,
			LetsPhozons = 12,
			FadesNear = 13,
			EndsRoll = 14,
		};

		/** Phozons let go about a place, some each step, until there have been enough. */
		struct FPhozons
		{
			int32 Left = 0;
			int32 AtOnce = 1;
			int32 Width = 1;
			int32 Height = 1;
			FPoint At{};
		};

		void Act() override;
		/** Carries out its command; false when it has none. */
		bool Begin();
		void ShakeCamera();
		void FadeLanes();
		void LetGo(FPhozons& Source);
		bool IsCrossing() const { return bCrossing && 0 < CrossSteps; }

		const Simulation::FClassicFlags& Flags;
		Simulation::FClassicCamera& Camera;
		FClassicStage& Stage;
		Simulation::FClassicFade& Screen;
		IClassicSceneHost& Host;
		std::vector<FPhozons> Sources;

		/** The blur is asked for, and the pictures are being kept for it. */
		bool bBlurs = false;
		bool bBlurring = false;
		float LeastBlur = 3.0f;
		float MostBlur = 15.0f;
		bool bWanted = false;
		bool bThere = false;
		bool bCrossing = false;
		uint8 Cross = 255;
		int32 CrossSteps = 0;
		uint8 Wave = 0;
		float Swell = 1.0f;
		float SwellGoal = 1.0f;
		int32 WaveSteps = 0;
	};
}
