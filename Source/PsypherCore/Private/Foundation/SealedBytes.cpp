#include "Foundation/SealedBytes.h"

#include "Foundation/SaveArchive.h"
#include "Foundation/Sha256.h"

#include <algorithm>
#include <string>
#include <tuple>

namespace Psypher
{
	std::vector<uint8> SealBytes(std::string_view Name, uint32 Version, std::span<const uint8> Body)
	{
		FSaveArchive Head;
		for (char Letter : Name)
		{
			Head.Value(Letter);
		}
		Head.Value(Version);
		FSha256::FDigest Seal = FSha256::Hash(Body);
		Head.Value(Seal);
		std::vector<uint8> Bytes = Head.TakeWritten();
		Bytes.insert(Bytes.end(), Body.begin(), Body.end());
		return Bytes;
	}

	TResult<std::span<const uint8>> OpenSealedBytes(std::string_view Name, uint32 Version, std::span<const uint8> Bytes)
	{
		const std::size_t HeadSize = Name.size() + sizeof(uint32) + std::tuple_size_v<FSha256::FDigest>;
		if (Bytes.size() < HeadSize
			|| !std::equal(Name.begin(), Name.end(), Bytes.begin(), [](char Letter, uint8 Byte) { return Letter == static_cast<char>(Byte); }))
		{
			return MakeError("not a saved game");
		}
		FSaveArchive Head(Bytes.subspan(Name.size(), HeadSize - Name.size()));
		uint32 Written = 0;
		Head.Value(Written);
		FSha256::FDigest Seal{};
		Head.Value(Seal);
		if (Written != Version)
		{
			return MakeError("a saved game of another version, " + std::to_string(Written));
		}
		const std::span<const uint8> Body = Bytes.subspan(HeadSize);
		if (FSha256::Hash(Body) != Seal)
		{
			return MakeError("a broken saved game");
		}
		return Body;
	}
}
