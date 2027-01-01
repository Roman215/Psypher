#pragma once

#include "Simulation/Classic/ClassicActor.h"

namespace Psypher::Simulation
{
	/** A chat of those who stand about in a home, had as she who is played comes by. */
	class IClassicChat
	{
	public:
		/** She has a part in it, and the mood it begins with for her: such a one she has to begin herself. */
		virtual bool HasHer() const = 0;
		virtual uint8 HerMood() const = 0;
		virtual bool IsPlaying() const = 0;
		virtual void Begin() = 0;
		/** Those who have it show that they may be spoken to, in the next drawing. */
		virtual void ShowMarks() = 0;

	protected:
		~IClassicChat() = default;
	};

	/** The place a chat is had at: a sign over it, and whether she who is played is near. */
	class PSYPHERCORE_API FClassicChatPlace final : public FClassicActor
	{
	public:
		static constexpr FClassicArtFiles Art{"INTERFACE.MBS", "INTERFACE.FTX"};
		/** The way she has to face there. */
		enum class EFaces : uint8 { Left, Right, Any };

		/** `Up`: how far over the floor its sign is (0: as far as most). */
		FClassicChatPlace(FClassicWorld& InWorld, IClassicChat& InChat, float Up, EFaces InFaces);

		FClassicChatPlace* AsChatPlace() override { return this; }
		IClassicChat& Chat() const { return Has; }
		bool IsHerePlayed() const { return bHere; }

	private:
		enum EDoes : uint8 { ComesDown, Stays };

		void Act() override;
		/** The sign comes to be seen and goes, also while all is held. */
		void Prepare(bool bHeld) override;

		IClassicChat& Has;
		float Height;
		EFaces Faces;
		bool bHere = false;
		int32 Seen = 0;
	};
}
