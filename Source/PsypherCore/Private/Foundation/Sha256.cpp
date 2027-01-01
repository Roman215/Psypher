#include "Foundation/Sha256.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint32, 64> RoundConstants = {
			0x428A2F98u, 0x71374491u, 0xB5C0FBCFu, 0xE9B5DBA5u, 0x3956C25Bu, 0x59F111F1u, 0x923F82A4u, 0xAB1C5ED5u,
			0xD807AA98u, 0x12835B01u, 0x243185BEu, 0x550C7DC3u, 0x72BE5D74u, 0x80DEB1FEu, 0x9BDC06A7u, 0xC19BF174u,
			0xE49B69C1u, 0xEFBE4786u, 0x0FC19DC6u, 0x240CA1CCu, 0x2DE92C6Fu, 0x4A7484AAu, 0x5CB0A9DCu, 0x76F988DAu,
			0x983E5152u, 0xA831C66Du, 0xB00327C8u, 0xBF597FC7u, 0xC6E00BF3u, 0xD5A79147u, 0x06CA6351u, 0x14292967u,
			0x27B70A85u, 0x2E1B2138u, 0x4D2C6DFCu, 0x53380D13u, 0x650A7354u, 0x766A0ABBu, 0x81C2C92Eu, 0x92722C85u,
			0xA2BFE8A1u, 0xA81A664Bu, 0xC24B8B70u, 0xC76C51A3u, 0xD192E819u, 0xD6990624u, 0xF40E3585u, 0x106AA070u,
			0x19A4C116u, 0x1E376C08u, 0x2748774Cu, 0x34B0BCB5u, 0x391C0CB3u, 0x4ED8AA4Au, 0x5B9CCA4Fu, 0x682E6FF3u,
			0x748F82EEu, 0x78A5636Fu, 0x84C87814u, 0x8CC70208u, 0x90BEFFFAu, 0xA4506CEBu, 0xBEF9A3F7u, 0xC67178F2u,
		};

		constexpr std::size_t BlockSize = 64;
	}

	FSha256::FSha256()
		: State{0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au, 0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u}
	{
	}

	void FSha256::ProcessBlock(const uint8* Block)
	{
		std::array<uint32, 64> W{};
		for (std::size_t I = 0; I < 16; ++I)
		{
			W[I] = static_cast<uint32>(Block[I * 4]) << 24 | static_cast<uint32>(Block[I * 4 + 1]) << 16
				| static_cast<uint32>(Block[I * 4 + 2]) << 8 | static_cast<uint32>(Block[I * 4 + 3]);
		}
		for (std::size_t I = 16; I < 64; ++I)
		{
			const uint32 Small0 = std::rotr(W[I - 15], 7) ^ std::rotr(W[I - 15], 18) ^ (W[I - 15] >> 3);
			const uint32 Small1 = std::rotr(W[I - 2], 17) ^ std::rotr(W[I - 2], 19) ^ (W[I - 2] >> 10);
			W[I] = W[I - 16] + Small0 + W[I - 7] + Small1;
		}
		uint32 A = State[0], B = State[1], C = State[2], D = State[3];
		uint32 E = State[4], F = State[5], G = State[6], H = State[7];
		for (std::size_t I = 0; I < 64; ++I)
		{
			const uint32 Big1 = std::rotr(E, 6) ^ std::rotr(E, 11) ^ std::rotr(E, 25);
			const uint32 Choose = (E & F) ^ (~E & G);
			const uint32 Temp1 = H + Big1 + Choose + RoundConstants[I] + W[I];
			const uint32 Big0 = std::rotr(A, 2) ^ std::rotr(A, 13) ^ std::rotr(A, 22);
			const uint32 Majority = (A & B) ^ (A & C) ^ (B & C);
			H = G;
			G = F;
			F = E;
			E = D + Temp1;
			D = C;
			C = B;
			B = A;
			A = Temp1 + Big0 + Majority;
		}
		State[0] += A;
		State[1] += B;
		State[2] += C;
		State[3] += D;
		State[4] += E;
		State[5] += F;
		State[6] += G;
		State[7] += H;
	}

	void FSha256::Update(std::span<const uint8> Bytes)
	{
		TotalBytes += Bytes.size();
		while (!Bytes.empty())
		{
			const std::size_t Take = std::min(Buffer.size() - Buffered, Bytes.size());
			std::copy_n(Bytes.begin(), Take, Buffer.begin() + static_cast<std::ptrdiff_t>(Buffered));
			Buffered += Take;
			Bytes = Bytes.subspan(Take);
			if (Buffered == Buffer.size())
			{
				ProcessBlock(Buffer.data());
				Buffered = 0;
			}
		}
	}

	FSha256::FDigest FSha256::Finish()
	{
		const uint64 BitLength = TotalBytes * 8;
		const uint8 Terminator = 0x80;
		Update(std::span<const uint8>(&Terminator, 1));
		const uint8 Zero = 0;
		while (Buffered != 56)
		{
			Update(std::span<const uint8>(&Zero, 1));
		}
		std::array<uint8, 8> Length{};
		for (std::size_t I = 0; I < 8; ++I)
		{
			Length[I] = static_cast<uint8>(BitLength >> (56 - I * 8));
		}
		Update(Length);
		FDigest Digest{};
		for (std::size_t I = 0; I < 8; ++I)
		{
			Digest[I * 4] = static_cast<uint8>(State[I] >> 24);
			Digest[I * 4 + 1] = static_cast<uint8>(State[I] >> 16);
			Digest[I * 4 + 2] = static_cast<uint8>(State[I] >> 8);
			Digest[I * 4 + 3] = static_cast<uint8>(State[I]);
		}
		return Digest;
	}

	FSha256::FDigest FSha256::Hash(std::span<const uint8> Bytes)
	{
		FSha256 Sha256;
		Sha256.Update(Bytes);
		return Sha256.Finish();
	}

	FSha256::FDigest FSha256::Hmac(std::span<const uint8> Key, std::span<const uint8> Message)
	{
		std::array<uint8, BlockSize> Padded{};
		if (Key.size() > BlockSize)
		{
			const FDigest Hashed = Hash(Key);
			std::copy(Hashed.begin(), Hashed.end(), Padded.begin());
		}
		else
		{
			std::copy(Key.begin(), Key.end(), Padded.begin());
		}
		std::array<uint8, BlockSize> Inner{};
		std::array<uint8, BlockSize> Outer{};
		for (std::size_t I = 0; I < BlockSize; ++I)
		{
			Inner[I] = static_cast<uint8>(Padded[I] ^ 0x36);
			Outer[I] = static_cast<uint8>(Padded[I] ^ 0x5C);
		}
		FSha256 InnerHash;
		InnerHash.Update(Inner);
		InnerHash.Update(Message);
		const FDigest InnerDigest = InnerHash.Finish();
		FSha256 OuterHash;
		OuterHash.Update(Outer);
		OuterHash.Update(InnerDigest);
		return OuterHash.Finish();
	}

	std::string FSha256::ToHex(const FDigest& Digest)
	{
		constexpr char Digits[] = "0123456789abcdef";
		std::string Hex;
		Hex.reserve(Digest.size() * 2);
		for (const uint8 Byte : Digest)
		{
			Hex.push_back(Digits[Byte >> 4]);
			Hex.push_back(Digits[Byte & 0x0F]);
		}
		return Hex;
	}
}
