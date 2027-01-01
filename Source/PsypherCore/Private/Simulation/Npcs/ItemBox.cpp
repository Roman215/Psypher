#include "Simulation/Npcs/ItemBox.h"

#include "Formats/ItemTree.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace BoxAction
		{
			/** It opens; she exchanges; it shuts. It is asked to open by the first number of these as by its talk's. */
			constexpr uint16 Opening = 126, Exchanging = 127, Shutting = 128;
		}

		/** Its poses' requests: shut, opening, open, shutting. */
		constexpr int32 Shut = 10000, ShutToo = 10019, Opens = 20000, Open = 20001, Shuts = 20002;
		/** The mark over it: a box's own. */
		constexpr int32 BoxMark = 321;
	}

	bool FItemBox::Is(const FCharacterFields& Character) { return Character.Npc && Character.ObjType == NpcNumber; }

	FItemBox::FItemBox(const FSpriteAnimationSet& Animations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FCharacterFields& Row, const FNpcInteraction& InInteraction)
		: FRefinedNpc(Animations, InParameters, InRandom, Row, FNpcSpeechAnimations::Plain(), InInteraction)
	{
		// Behind the other speakers.
		DrawRank = 1;
		MarkAnimation = BoxMark;
	}

	int32 FItemBox::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case Shut:
		case ShutToo: return 0;
		case Opens: return 1;
		case Open: return 2;
		case Shuts: return 3;
		default: return -1;
		}
	}

	void FItemBox::Dispatch(uint16 Number)
	{
		ObjectFlags[0] |= Object::Twenty | Object::TwentyFour;
		ObjectFlags[1] |= Object1::Unstoppable;
		switch (Number)
		{
		case ObjectAction::Idle: FRefinedObject::IdleAction(); break;
		case NpcAction::Opening:
		case BoxAction::Opening: OpenAction(); break;
		case BoxAction::Exchanging: ExchangeAction(); break;
		case BoxAction::Shutting: ShutAction(); break;
		default: FRefinedNpc::Dispatch(Number); break;
		}
		ShowOwnLook();
	}

	void FItemBox::OpenAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(Opens);
		}
		if (AnimationEnded())
		{
			Request(BoxAction::Exchanging);
		}
	}

	void FItemBox::ExchangeAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(Open);
			Objects->AskExchange();
			return;
		}
		const FExchangeScreen* Exchange = Objects->Screens.Exchange.get();
		if (Exchange != nullptr && Exchange->Step() == ScreenStep::Closed)
		{
			Objects->Screens.Exchange.reset();
			Request(BoxAction::Shutting);
		}
	}

	void FItemBox::ShutAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(Shuts);
		}
		if (AnimationEnded())
		{
			Request(ObjectAction::Idle);
			if (FRefinedObject* Player = Objects->Player(); Player != nullptr && Player->AsPlayer() != nullptr)
			{
				Player->AsPlayer()->LeaveTalk();
			}
		}
	}

	void FItemBox::ShowOwnLook()
	{
		for (std::size_t Track = 0; Track < BodySprite.Tracks.size(); ++Track)
		{
			uint16& Flags = BodySprite.Tracks[Track].Flags;
			Flags = static_cast<uint16>(static_cast<int32>(Track) == Variant ? Flags & ~Simulation::SpriteTrackFlags::Hidden
				: Flags | Simulation::SpriteTrackFlags::Hidden);
		}
	}
}
