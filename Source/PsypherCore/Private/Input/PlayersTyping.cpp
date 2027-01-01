#include "Input/PlayersTyping.h"

namespace Psypher
{
	namespace
	{
		/** A byte goes on with the letter before it. */
		bool GoesOn(char Byte) { return (static_cast<uint8>(Byte) & 0xC0) == 0x80; }

		bool IsControl(char Byte) { return static_cast<uint8>(Byte) < 0x20 || Byte == 0x7F; }
	}

	void FPlayersTyping::Add(std::string_view Letters)
	{
		if (!bAsked) { return; }
		for (std::size_t At = 0; At < Letters.size();)
		{
			std::size_t Past = At + 1;
			while (Past < Letters.size() && GoesOn(Letters[Past])) { ++Past; }
			if (MostBytes < Typed.size() + (Past - At)) { return; }
			if (!IsControl(Letters[At])) { Typed += Letters.substr(At, Past - At); }
			At = Past;
		}
	}

	void FPlayersTyping::Erase()
	{
		if (!bAsked) { return; }
		while (!Typed.empty())
		{
			const bool bWithin = GoesOn(Typed.back());
			Typed.pop_back();
			if (!bWithin) { return; }
		}
	}

	void FPlayersTyping::Start(const std::string& Text, bool bSecret)
	{
		Typed = Text;
		bSecretText = bSecret;
		bAsked = true;
		Closed = ETypingEnd::None;
		++Count;
	}

	void FPlayersTyping::Stop()
	{
		// A password does not stay for longer than it is needed.
		Typed.assign(Typed.size(), '\0');
		Typed.clear();
		bAsked = false;
		Closed = ETypingEnd::None;
	}
}
