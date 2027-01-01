#pragma once

#include "Foundation/Types.h"

#include <string>

namespace Psypher
{
	/** What is known of the port's newest version: nobody has asked, the answer is awaited, this is it, no answer came, or there is a
	 * newer one. */
	enum class EUpdateState : uint8 { Unasked, Asking, Current, Failed, Newer };

	struct FUpdateNews
	{
		EUpdateState State = EUpdateState::Unasked;
		/** The newer version ("0.2.0"). */
		std::string Version{};

		bool operator==(const FUpdateNews&) const = default;
	};

	/** The port's versions, as the screens know them. */
	class IGameUpdates
	{
	public:
		virtual ~IGameUpdates() = default;
		/** The one that runs. */
		virtual const std::string& Running() const = 0;
		virtual const FUpdateNews& News() const = 0;
		/** The newest may be asked for. */
		virtual bool MayAsk() const = 0;
		/** It is, without waiting; nothing while an answer is awaited. */
		virtual void Ask() = 0;
		/** The page it is downloaded from opens in the player's browser. */
		virtual void OpenPage() = 0;
	};
}
