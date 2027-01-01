#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** The whole screen taken to black, or white, or back from it, over some frames: counted on after a frame's objects
	 * and interface. Gone, it stays so until it is taken back, or taken anew. A flash is the same between two opacities
	 * of white. */
	class FScreenFade
	{
	public:
		enum class EWay { Out, In };
		enum class EShade { Black, White };
		/** The view it covers, above the interface's. */
		static constexpr uint32 View = 0x45;

		void Begin(EWay InWay, int32 InFrames, EShade InShade = EShade::Black)
		{
			Way = InWay;
			Laid = InShade;
			Start(Way == EWay::Out ? 0 : Full, Way == EWay::Out ? Full : 0, InFrames, View);
		}
		/** White from one opacity to another, in a view; its number, by which whoever flashed it ends it. */
		uint32 Flash(uint8 From, uint8 To, int32 InFrames, uint32 InView = View)
		{
			Way = To < From ? EWay::In : EWay::Out;
			Laid = EShade::White;
			Start(From, To, InFrames, InView);
			return Number;
		}
		/** That flash ended at once, if nothing has taken the screen since. */
		void EndFlash(uint32 Which)
		{
			if (Which == Number)
			{
				Alpha = 0;
				bBegun = false;
			}
		}
		/** Black at once, as after a way out that is over. */
		void Cover()
		{
			Begin(EWay::Out, 0);
			Alpha = Full;
			bOver = true;
		}
		/** The last begun went this way, and is over. */
		bool Over(EWay Asked) const { return bOver && Way == Asked; }
		void Step()
		{
			if (!bBegun || bOver)
			{
				return;
			}
			if (!bEntered)
			{
				bEntered = true;
				return;
			}
			if (FramesLeft == 0)
			{
				bOver = true;
				return;
			}
			// What is left is shared anew each frame, so it changes by whole steps.
			Alpha += (Goal - Alpha) / FramesLeft;
			--FramesLeft;
		}
		/** What lies over the screen, and its alpha. */
		EShade Shade() const { return Laid; }
		uint8 Opacity() const { return static_cast<uint8>(Alpha); }
		/** The view it lies over now. */
		uint32 ShownView() const { return Covers; }

	private:
		static constexpr int32 Full = 0xFF;

		void Start(int32 From, int32 To, int32 InFrames, uint32 InView)
		{
			++Number;
			Alpha = From;
			Goal = To;
			FramesLeft = InFrames;
			Covers = InView;
			bBegun = true;
			bEntered = bOver = false;
		}

		EWay Way = EWay::Out;
		EShade Laid = EShade::Black;
		int32 FramesLeft = 0, Alpha = 0, Goal = 0;
		uint32 Covers = View, Number = 0;
		bool bBegun = false, bEntered = false, bOver = false;
	};

	/** The screen as it was last shown, kept and laid over what comes next, and gone from it over some frames. */
	class FScreenCrossFade
	{
	public:
		/** The view it covers, above the interface's. */
		static constexpr uint32 View = 0x45;

		void Begin(int32 InFrames)
		{
			FramesLeft = InFrames;
			Opacity = Full;
			State = EState::Asked;
		}
		/** This frame's picture is the one kept. */
		bool KeepsPicture() const { return State == EState::Keeps; }
		/** The picture is kept: what stands under it may change. */
		bool Covers() const { return State == EState::Keeps || State == EState::Lies; }
		/** How much of the kept picture lies over the screen. */
		uint8 Shown() const { return State == EState::Lies ? static_cast<uint8>(Opacity) : uint8{0}; }
		void Step()
		{
			switch (State)
			{
			case EState::Asked: State = EState::Keeps; break;
			case EState::Keeps: State = EState::Lies; break;
			case EState::Lies:
				if (FramesLeft == 0)
				{
					State = EState::Gone;
					break;
				}
				Opacity -= Opacity / FramesLeft;
				--FramesLeft;
				break;
			default: break;
			}
		}

	private:
		enum class EState : uint8 { Gone, Asked, Keeps, Lies };
		static constexpr int32 Full = 0xFF;

		EState State = EState::Gone;
		int32 FramesLeft = 0, Opacity = 0;
	};
}
