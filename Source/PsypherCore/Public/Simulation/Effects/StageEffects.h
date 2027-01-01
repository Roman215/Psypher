#pragma once

#include "Formats/SpriteAnimation.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/TaskSequence.h"
#include "Sound/StageSounds.h"

#include <array>
#include <memory>
#include <utility>
#include <vector>

namespace Psypher
{
	class FRefinedObject;
	class FStageCameraSequence;
	class FStageEffectLink;
	class FStageEffects;
	struct FStageCameraLayout;

	namespace Presentation
	{
		class FDisplayList;
	}

	/** The effect classes by the factory's numbers: each kind's effects are numbered as they are made. */
	namespace StageEffectKind
	{
		constexpr int32 Plain = 0, Hit = 1, ItemGet = 2, LightRing = 3, MixedItem = 4, Fragment = 8, Count = 9;
	}

	/** How an effect behaves and where it stands, a bit each. */
	namespace StageEffectFlags
	{
		/** Its sprite is not stepped. */
		constexpr uint32 Unstepped = 1u << 0;
		/** It is not drawn. */
		constexpr uint32 Hidden = 1u << 1;
		/** It keeps the sprite it was given: no animation of its own is set. */
		constexpr uint32 KeepsSprite = 1u << 2;
		/** It stands where an object stands while the object stays in one action. */
		constexpr uint32 Attached = 1u << 3;
		/** Attached, it stands at the object's drawn centre. */
		constexpr uint32 AtCentre = 1u << 4;
		/** Attached, it stands at the object's foot: across at its place, on the floor under it. */
		constexpr uint32 AtFoot = 1u << 5;
		/** Attached, it stands at a corner of the first posed box of a kind on the object (gone with the box). */
		constexpr uint32 AtCorner = 1u << 6;
		/** Attached, it takes the object's facing. */
		constexpr uint32 TakesFacing = 1u << 7;
		/** Attached, it stands at the middle of the top of the object's body box. */
		constexpr uint32 AtBodyTop = 1u << 8;
		/** It stands at the camera's centre, its size on the screen kept whatever the zoom. */
		constexpr uint32 FillsView = 1u << 9;
		/** It plays on once its animation marks its end. */
		constexpr uint32 OutlivesAnimation = 1u << 11;
		/** It is a dark shape, as a body out of the enemies' sight is. */
		constexpr uint32 DarkShape = 1u << 12;
	}

	/**
	 * An effect of a stage's effect manager: a sprite of an animation set placed on the stage, played for a while and
	 * faded out. Its task loads its files (the stage's resident ones at once), waits out a delay, sets its animation
	 * (one of a pair, drawn, for the common effects' that come in pairs), plays it until its timer runs out, newer effects
	 * of its kind crowd it out or its animation marks its end, then fades away. It moves by its speed, or stands where the
	 * object it is attached to stands.
	 */
	class FStageEffect : public std::enable_shared_from_this<FStageEffect>
	{
	public:
		FStageEffect(FStageEffects& Manager, int32 Kind, uint16 Serial);
		virtual ~FStageEffect();
		FStageEffect(const FStageEffect&) = delete;
		FStageEffect& operator=(const FStageEffect&) = delete;

		/** The animation it plays, of a set (the stage's common effects, or another's). */
		PSYPHERCORE_API void SetAnimation(const FSpriteAnimationSet& Set, int32 Animation);
		/** Another animation of its set from its start, for one that plays already. */
		PSYPHERCORE_API void ChangeAnimation(int32 Number);
		/**
		 * Stands where an object stands while the object stays in an action (or in any, with none given), taking its
		 * facing when asked; it fades out once the object moves on to another.
		 */
		PSYPHERCORE_API void Attach(const FRefinedObject& Object, bool bTakesFacing, int32 Action);
		/** The same at the object's foot, on the floor under it, fading once the object stands higher above that floor
		 * than a limit; or at its drawn centre. */
		PSYPHERCORE_API void AttachAtFoot(const FRefinedObject& Object, bool bTakesFacing, int32 Action,
			float HeightLimit = NoHeightLimit);
		PSYPHERCORE_API void AttachAtCentre(const FRefinedObject& Object, bool bTakesFacing, int32 Action);
		/** The same at a corner of the first posed box of a kind on the object; it lets go once the box is gone. */
		PSYPHERCORE_API void AttachAtCorner(const FRefinedObject& Object, uint32 BoxKind, uint32 Corner, bool bTakesFacing,
			int32 Action);
		/** An object is gone from the stage: whatever the effect kept of it is let go. */
		virtual void Forget(const FRefinedObject& Gone);
		/** The shapes its class draws where it stands, as its draw pass left it (none for one drawn by its sprite). */
		virtual void DrawShapes(Presentation::FDisplayList& /*List*/) const {}
		/** Let go of its object and fades out over a number of frames, as an owner ends it early. */
		PSYPHERCORE_API void FadeOut(int32 Frames);
		/** Fades out over a number of frames where it stands, still with its object. */
		PSYPHERCORE_API void Fade(int32 Frames);
		/** Its first colour on its way to another, as many frames from there. */
		void FadeColour(FSpriteColour To, int32 Frames);
		/** Its place renewed from the object it is attached to; false once it has let go. */
		bool Follow();

		int32 Kind() const { return EffectKind; }
		/** Its number among its kind's, which runs round at 32768. */
		uint16 Serial() const { return KindSerial; }
		bool Ended() const { return bEnded; }
		void End() { bEnded = true; }
		/** It was about when the stage was held for a menu: it stands, still drawn, until play goes on. */
		bool bHeldForMenu = false;
		/** Its sequence's step: 0 while it loads, 1 playing, 2 fading out. */
		uint16 Step() const { return Sequence.Steps()[0]; }
		/** The sprite as the draw pass leaves it, placed and posed, and what its keyframes have raised. */
		const Simulation::FSprite& Sprite() const { return EffectSprite; }
		Simulation::FSprite& SpriteForDrawing() { return EffectSprite; }
		const FRefinedSpriteEvents& SpriteEvents() const { return Events; }

		/** Where it stands, how fast it moves (and rises besides), its turn (radians) and its scale. */
		std::array<float, 2> Place{}, Speed{};
		/** Attached, how far from the object it stands, and the share of the way there it goes each frame. */
		std::array<float, 2> Offset{};
		float FollowShare = 1.0f;
		float Rise = 0.0f;
		float Turn = 0.0f;
		/** The way it faces: a negative first value mirrors it. */
		std::array<float, 2> Direction{};
		std::array<float, 2> Scale{1.0f, 1.0f};
		/** Its first colour as its animation is set (white without one). */
		uint32 Colour = 0xFFFFFFFFu;
		/** Its view (the stage's, unless set), its layer and its sort key (a base and an offset). */
		int32 View = StageView;
		int32 Layer = 6;
		int32 Depth = 100000, DepthOffset = 0;
		/** How its sprite is laid over what is drawn: 1 adds (0: as its keyframes say). */
		int32 Blend = 0;
		/** Frames it waits before its animation is set; frames it plays (none: until crowded out or its animation's
		 * end); frames it fades out over. */
		int32 Delay = 0, PlayFrames = -1, FadeFrames = 16;
		/** The time its animation starts at (an after-image's, its object's pose). */
		float StartTime = 0.0f;
		uint32 Flags = 0;
		/** Its sounds are placed where it stands; else they sound the same wherever the view is. */
		bool bSoundsPlaced = true;

		/** Its view, until set: the stage's own, taken as its animation is set. */
		static constexpr int32 StageView = 0x47;

	protected:
		/** Its class's own turn, after the play or the fade of each step past the loading (the plain one has none). */
		virtual void ClassStep(uint16) {}
		/**
		 * Its way turned toward a point, by a share that grows from a first share to all of it over some frames of its
		 * class's phase, and its speed a pace along it, turned the way it flies; true, unmoved, once within a reach of
		 * the point.
		 */
		bool HomeOn(std::array<float, 2> Point, float Pace, float FirstShare, float Reach, int32 Frames);
		/** Its sprite readied anew on another set (its colours white and opaque, unfaded) and posed in an animation. */
		void ResetSprite(const FSpriteAnimationSet& Set, int32 Number);

		FStageEffects& Effects;
		FTaskSequence Sequence;
		Simulation::FSprite EffectSprite;
		FRefinedSpriteEvents Events;
		/** As it is heard: where it stands on the stage, unless it is told to sound from nowhere. */
		FSpriteVoice Voice;

	private:
		friend class FStageEffects;

		/** Its frame's passes, as its manager runs them (the first and logic passes do nothing for these kinds). */
		void ThirdPass();
		void DrawPass();
		void FinalPass();

		/** The sequence's steps: loading (and its own steps), playing, fading. */
		bool LoadStep();
		void PlayStep(uint16 Step);

		const int32 EffectKind;
		const uint16 KindSerial;
		const FSpriteAnimationSet* Animations = nullptr;
		int32 Animation = -1;
		/** Frames it lives on without a looping animation, once its tracks stop turning back. */
		int32 Life = LifeFrames;
		static constexpr int32 LifeFrames = 600;
		const FRefinedObject* Object = nullptr;
		int32 ObjectAction = -1;
		/** Attached at a box corner: the box's kind and the corner. */
		uint32 CornerBox = 0, CornerIndex = 0;
		static constexpr float NoHeightLimit = 100000.0f;
		float FootLimit = NoHeightLimit;
		bool bEnded = false;
		/** The link that holds it, when one does. */
		friend class FStageEffectLink;
		FStageEffectLink* HeldBy = nullptr;
	};

	/** A hold on an effect by whoever raised it, empty once the effect has gone; the holder may go first. One link holds an
	 * effect at a time. */
	class FStageEffectLink
	{
	public:
		FStageEffectLink() = default;
		FStageEffectLink(FStageEffectLink&& Other) noexcept
		{
			if (FStageEffect* Held = Other.Effect)
			{
				Hold(*Held);
			}
		}
		FStageEffectLink& operator=(FStageEffectLink&&) = delete;
		~FStageEffectLink() { LetGo(); }

		void Hold(FStageEffect& To)
		{
			LetGo();
			if (To.HeldBy != nullptr)
			{
				To.HeldBy->Effect = nullptr;
			}
			To.HeldBy = this;
			Effect = &To;
		}
		void LetGo()
		{
			if (Effect != nullptr)
			{
				Effect->HeldBy = nullptr;
				Effect = nullptr;
			}
		}
		operator FStageEffect*() const { return Effect; }
		FStageEffect* operator->() const { return Effect; }

	private:
		friend class FStageEffect;
		FStageEffect* Effect = nullptr;
	};

	/**
	 * The common effects' ground waves and bursts (43-56, but for 47-50) turned to their splashes where the floor under a
	 * place is water; any other animation as it is.
	 */
	PSYPHERCORE_API int32 CommonEffectOverWater(const FStageCameraLayout* Stage, int32 Animation, std::array<float, 2> Place);
	/** One of the common effects' animations as it is set: for one of a pair, one of its two looks (a draw). */
	PSYPHERCORE_API int32 PairedLook(int32 Animation, Simulation::FMersenneTwister& Random);

	/**
	 * Each kind's count of effects made, which runs round at 32768: an effect is numbered by it, and knows how many of its
	 * kind were made after it. The stage's two effect managers number theirs together.
	 */
	struct FStageEffectSerials
	{
		std::array<uint16, StageEffectKind::Count> Made{};
		/** Which of their two pairs of looks the next drain takes, turned with each drain game-wide. */
		uint32 DrainLooks = 0;

		uint16 Take(int32 Kind)
		{
			uint16& Count = Made[static_cast<std::size_t>(Kind)];
			Count = static_cast<uint16>((Count + 1u) & 0x7FFFu);
			return Count;
		}
		/** How many of a kind were made after the one of a serial. */
		int32 Since(int32 Kind, uint16 Serial) const;
	};

	/**
	 * A stage's effect manager: its effects as its task's children, in the order made, run in its passes (one made during
	 * a pass takes that pass after those before it); each kind's live effects counted. The stage's first manager is held
	 * with the objects under a hit stop; its second (the hits' sparks) never is.
	 */
	class FStageEffects
	{
	public:
		FStageEffects(FStageEffectSerials& Serials, const FStageCameraLayout& Stage, Simulation::FMersenneTwister& Random)
			: Serials(Serials), Layout(Stage), Generator(Random)
		{
		}

		/** An effect of a kind made (a plain one or a hit's), last among the manager's. */
		PSYPHERCORE_API FStageEffect& Make(int32 Kind);
		/** An effect of a class of its own made, last among the manager's, numbered among its kind's. */
		template <typename FEffect, typename... FArguments>
		FEffect& MakeOf(int32 Kind, FArguments&&... Arguments)
		{
			auto Made = std::make_shared<FEffect>(*this, Kind, Serials.Take(Kind), std::forward<FArguments>(Arguments)...);
			FEffect& Kept = *Made;
			List.push_back(std::move(Made));
			return Kept;
		}
		/** An effect of the stage's common effects playing an animation at a place, in the stage's view. */
		PSYPHERCORE_API FStageEffect& MakeCommon(int32 Kind, int32 Animation, std::array<float, 2> Place);

		/** Which of their two pairs of looks the next drain takes, turned with each drain game-wide. */
		uint32& DrainLooks() { return Serials.DrainLooks; }
		/** The stage's common effects, whose paired animations are drawn one of two. */
		const FSpriteAnimationSet* CommonEffects() const { return Common; }
		void SetCommonEffects(const FSpriteAnimationSet* Animations) { Common = Animations; }
		/** What its effects are heard through (none: unheard). */
		void SetSounds(const FStageSounds* InSounds) { Sounds = InSounds; }
		/** The stage's camera, which those that fill its view stand at. */
		void SetCamera(const FStageCameraSequence& InCamera) { Camera = &InCamera; }
		/** What its effects still sound muted, as they stand held. */
		void MuteSounds();

		/** Its first effect of a kind still running, or none. */
		PSYPHERCORE_API FStageEffect* Find(int32 Kind) const;
		/** Every effect of a kind ends. */
		PSYPHERCORE_API void EndAll(int32 Kind);
		/** The stage is left: every effect gone. */
		PSYPHERCORE_API void Clear();
		/** An object is gone from the stage: the effects attached to it let go (and fade). */
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone);
		/** Its effects of a kind about now. */
		int32 Live(int32 Kind) const { return LiveCounts[static_cast<std::size_t>(Kind)]; }
		const std::vector<std::shared_ptr<FStageEffect>>& All() const { return List; }

		/** The manager's passes over its effects (the draw pass runs even while it is held). */
		PSYPHERCORE_API void ThirdPass();
		PSYPHERCORE_API void DrawPass();
		PSYPHERCORE_API void FinalPass();
		/** The effects about held for a menu, or let go. */
		PSYPHERCORE_API void HoldForMenu(bool bHold);
		/** The ended effects let go, as the frame's end frees their tasks. */
		PSYPHERCORE_API void Collect();

		FStageEffectSerials& Serials;
		const FStageCameraLayout& Stage() const { return Layout; }
		Simulation::FMersenneTwister& Random() const { return Generator; }

	private:
		friend class FStageEffect;

		template <typename FPass>
		void ForEachRunning(FPass&& Pass)
		{
			for (std::size_t Index = 0; Index < List.size(); ++Index)
			{
				FStageEffect& Effect = *List[Index];
				if (!Effect.Ended())
				{
					Pass(Effect);
				}
			}
		}

		const FStageCameraLayout& Layout;
		Simulation::FMersenneTwister& Generator;
		const FSpriteAnimationSet* Common = nullptr;
		const FStageSounds* Sounds = nullptr;
		const FStageCameraSequence* Camera = nullptr;
		/** Its effects, which whoever made one may keep a weak link to. */
		std::vector<std::shared_ptr<FStageEffect>> List;
		std::array<int32, StageEffectKind::Count> LiveCounts{};
	};
}
