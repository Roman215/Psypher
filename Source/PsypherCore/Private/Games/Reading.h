#pragma once

#include <functional>
#include <utility>

namespace Psypher
{
	/** Says that something is being read, and, however that ends, that it is no more. */
	class FReading
	{
	public:
		/** Nobody is told when there is nobody to. */
		explicit FReading(std::function<void(bool)> InTold) : Told(std::move(InTold)) { Tell(true); }
		~FReading() { Tell(false); }
		FReading(const FReading&) = delete;
		FReading& operator=(const FReading&) = delete;

	private:
		void Tell(bool bReads) const
		{
			if (Told) { Told(bReads); }
		}

		std::function<void(bool)> Told;
	};
}
