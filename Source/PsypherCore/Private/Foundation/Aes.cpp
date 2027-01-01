#include "Foundation/Aes.h"

#include <bit>
#include <cstring>

#if defined(_MSC_VER) && defined(_M_X64)
#include <intrin.h>
#define PSYPHER_AES_INSTRUCTIONS 1
#else
#define PSYPHER_AES_INSTRUCTIONS 0
#endif

namespace Psypher
{
	namespace
	{
		constexpr uint8 Times2(uint8 Value)
		{
			return static_cast<uint8>(Value << 1 ^ ((Value & 0x80) != 0 ? 0x1B : 0));
		}

		constexpr uint8 Multiply(uint8 A, uint8 B)
		{
			uint8 Product = 0;
			for (; B != 0; B >>= 1)
			{
				if ((B & 1) != 0)
				{
					Product ^= A;
				}
				A = Times2(A);
			}
			return Product;
		}

		/** The S-box: each byte's inverse in GF(2^8), then the affine map. P runs over the field by powers of 3, Q by powers of its inverse. */
		constexpr std::array<uint8, 256> MakeSubstitution()
		{
			std::array<uint8, 256> Box{};
			uint8 P = 1;
			uint8 Q = 1;
			do
			{
				P = static_cast<uint8>(P ^ P << 1 ^ ((P & 0x80) != 0 ? 0x1B : 0));
				Q = static_cast<uint8>(Q ^ Q << 1);
				Q = static_cast<uint8>(Q ^ Q << 2);
				Q = static_cast<uint8>(Q ^ Q << 4);
				if ((Q & 0x80) != 0)
				{
					Q ^= 0x09;
				}
				Box[P] = static_cast<uint8>(Q ^ std::rotl(Q, 1) ^ std::rotl(Q, 2) ^ std::rotl(Q, 3) ^ std::rotl(Q, 4) ^ 0x63);
			} while (P != 1);
			Box[0] = 0x63;
			return Box;
		}

		constexpr std::array<uint8, 256> Substitution = MakeSubstitution();

		constexpr std::array<uint8, 256> MakeInverse()
		{
			std::array<uint8, 256> Inverse{};
			for (std::size_t Index = 0; Index < 256; ++Index)
			{
				Inverse[Substitution[Index]] = static_cast<uint8>(Index);
			}
			return Inverse;
		}

		constexpr std::array<uint8, 256> InverseSubstitution = MakeInverse();

		constexpr uint32 Word(uint8 A, uint8 B, uint8 C, uint8 D)
		{
			return static_cast<uint32>(A) << 24 | static_cast<uint32>(B) << 16 | static_cast<uint32>(C) << 8 | D;
		}

		/** A round's substitution and column mixing for one byte; the other byte positions are its rotations. */
		constexpr std::array<uint32, 256> MakeEncryptTable()
		{
			std::array<uint32, 256> Table{};
			for (std::size_t Index = 0; Index < 256; ++Index)
			{
				const uint8 S = Substitution[Index];
				Table[Index] = Word(Multiply(S, 2), S, S, Multiply(S, 3));
			}
			return Table;
		}

		constexpr std::array<uint32, 256> MakeDecryptTable()
		{
			std::array<uint32, 256> Table{};
			for (std::size_t Index = 0; Index < 256; ++Index)
			{
				const uint8 S = InverseSubstitution[Index];
				Table[Index] = Word(Multiply(S, 14), Multiply(S, 9), Multiply(S, 13), Multiply(S, 11));
			}
			return Table;
		}

		constexpr std::array<uint32, 256> Encrypt0 = MakeEncryptTable();
		constexpr std::array<uint32, 256> Decrypt0 = MakeDecryptTable();
		constexpr std::array<uint8, 10> RoundConstants{0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36};

		uint32 Load(const uint8* Bytes)
		{
			return Word(Bytes[0], Bytes[1], Bytes[2], Bytes[3]);
		}

		void Store(uint32 Value, uint8* Bytes)
		{
			Bytes[0] = static_cast<uint8>(Value >> 24);
			Bytes[1] = static_cast<uint8>(Value >> 16);
			Bytes[2] = static_cast<uint8>(Value >> 8);
			Bytes[3] = static_cast<uint8>(Value);
		}

		uint32 SubstituteWord(uint32 Value)
		{
			return Word(Substitution[Value >> 24], Substitution[(Value >> 16) & 0xFF], Substitution[(Value >> 8) & 0xFF], Substitution[Value & 0xFF]);
		}

		uint32 EncryptColumn(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			return Encrypt0[A >> 24] ^ std::rotr(Encrypt0[(B >> 16) & 0xFF], 8) ^ std::rotr(Encrypt0[(C >> 8) & 0xFF], 16) ^ std::rotr(Encrypt0[D & 0xFF], 24);
		}

		uint32 DecryptColumn(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			return Decrypt0[A >> 24] ^ std::rotr(Decrypt0[(B >> 16) & 0xFF], 8) ^ std::rotr(Decrypt0[(C >> 8) & 0xFF], 16) ^ std::rotr(Decrypt0[D & 0xFF], 24);
		}

		uint32 LastEncryptColumn(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			return Word(Substitution[A >> 24], Substitution[(B >> 16) & 0xFF], Substitution[(C >> 8) & 0xFF], Substitution[D & 0xFF]);
		}

		uint32 LastDecryptColumn(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			return Word(InverseSubstitution[A >> 24], InverseSubstitution[(B >> 16) & 0xFF], InverseSubstitution[(C >> 8) & 0xFF], InverseSubstitution[D & 0xFF]);
		}

		/** The inverse column mixing alone: the decryption table undoes the substitution its index went through first. */
		uint32 InverseMix(uint32 Value)
		{
			return DecryptColumn(Word(Substitution[Value >> 24], 0, 0, 0), Word(0, Substitution[(Value >> 16) & 0xFF], 0, 0),
				Word(0, 0, Substitution[(Value >> 8) & 0xFF], 0), Substitution[Value & 0xFF]);
		}

#if PSYPHER_AES_INSTRUCTIONS
		/** Whether the processor decrypts AES itself, as nearly every one does, many times as fast as by the tables. */
		bool HasInstructions()
		{
			std::array<int, 4> Told{};
			__cpuid(Told.data(), 1);
			constexpr int Shuffles = 1 << 9;
			constexpr int Aes = 1 << 25;
			return (Told[2] & Shuffles) != 0 && (Told[2] & Aes) != 0;
		}

		/** Decrypts as many of the sector's blocks as go in groups, and gives how many bytes those are; Mask becomes the next block's. */
		std::size_t DecryptGroups(std::span<uint8> Sector, const uint32* Keys, std::size_t Rounds, std::array<uint8, FAes::BlockSize>& Mask)
		{
			// The processor begins a round before the one before it has ended, if that is another block's.
			constexpr std::size_t AtOnce = 8;
			constexpr std::size_t GroupSize = AtOnce * FAes::BlockSize;
			const __m128i BytesOfWords = _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3);
			std::array<__m128i, 15> RoundKeys;
			for (std::size_t Round = 0; Round <= Rounds; ++Round)
			{
				RoundKeys[Round] = _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(Keys + Round * 4)), BytesOfWords);
			}
			std::array<uint64, 2> Next;
			std::memcpy(Next.data(), Mask.data(), Mask.size());
			std::size_t Done = 0;
			for (; Done + GroupSize <= Sector.size(); Done += GroupSize)
			{
				std::array<__m128i, AtOnce> Masks;
				std::array<__m128i, AtOnce> Blocks;
				__m128i* At = reinterpret_cast<__m128i*>(Sector.data() + Done);
				for (std::size_t Index = 0; Index < AtOnce; ++Index)
				{
					Masks[Index] = _mm_set_epi64x(static_cast<int64>(Next[1]), static_cast<int64>(Next[0]));
					Blocks[Index] = _mm_xor_si128(_mm_xor_si128(_mm_loadu_si128(At + Index), Masks[Index]), RoundKeys[0]);
					const uint64 Carry = Next[1] >> 63;
					Next[1] = Next[1] << 1 | Next[0] >> 63;
					Next[0] = Next[0] << 1 ^ Carry * 0x87;
				}
				for (std::size_t Round = 1; Round < Rounds; ++Round)
				{
					for (__m128i& Block : Blocks)
					{
						Block = _mm_aesdec_si128(Block, RoundKeys[Round]);
					}
				}
				for (std::size_t Index = 0; Index < AtOnce; ++Index)
				{
					_mm_storeu_si128(At + Index, _mm_xor_si128(_mm_aesdeclast_si128(Blocks[Index], RoundKeys[Rounds]), Masks[Index]));
				}
			}
			std::memcpy(Mask.data(), Next.data(), Mask.size());
			return Done;
		}
#endif
	}

	FAes::FAes(std::span<const uint8> Key) : Rounds(Key.size() / 4 + 6)
	{
		const std::size_t KeyWords = Key.size() / 4;
		for (std::size_t Index = 0; Index < KeyWords; ++Index)
		{
			EncryptKeys[Index] = Load(Key.data() + Index * 4);
		}
		for (std::size_t Index = KeyWords; Index < (Rounds + 1) * 4; ++Index)
		{
			uint32 Previous = EncryptKeys[Index - 1];
			if (Index % KeyWords == 0)
			{
				Previous = SubstituteWord(std::rotl(Previous, 8)) ^ static_cast<uint32>(RoundConstants[Index / KeyWords - 1]) << 24;
			}
			else if (KeyWords == 8 && Index % KeyWords == 4)
			{
				Previous = SubstituteWord(Previous);
			}
			EncryptKeys[Index] = EncryptKeys[Index - KeyWords] ^ Previous;
		}
		for (std::size_t Round = 0; Round <= Rounds; ++Round)
		{
			for (std::size_t Column = 0; Column < 4; ++Column)
			{
				const uint32 RoundKey = EncryptKeys[(Rounds - Round) * 4 + Column];
				const bool bOuter = Round == 0 || Round == Rounds;
				DecryptKeys[Round * 4 + Column] = bOuter ? RoundKey : InverseMix(RoundKey);
			}
		}
	}

	void FAes::EncryptBlock(const uint8* In, uint8* Out) const
	{
		uint32 S0 = Load(In) ^ EncryptKeys[0];
		uint32 S1 = Load(In + 4) ^ EncryptKeys[1];
		uint32 S2 = Load(In + 8) ^ EncryptKeys[2];
		uint32 S3 = Load(In + 12) ^ EncryptKeys[3];
		for (std::size_t Round = 1; Round < Rounds; ++Round)
		{
			const uint32* Key = &EncryptKeys[Round * 4];
			const uint32 T0 = EncryptColumn(S0, S1, S2, S3) ^ Key[0];
			const uint32 T1 = EncryptColumn(S1, S2, S3, S0) ^ Key[1];
			const uint32 T2 = EncryptColumn(S2, S3, S0, S1) ^ Key[2];
			const uint32 T3 = EncryptColumn(S3, S0, S1, S2) ^ Key[3];
			S0 = T0;
			S1 = T1;
			S2 = T2;
			S3 = T3;
		}
		const uint32* Key = &EncryptKeys[Rounds * 4];
		Store(LastEncryptColumn(S0, S1, S2, S3) ^ Key[0], Out);
		Store(LastEncryptColumn(S1, S2, S3, S0) ^ Key[1], Out + 4);
		Store(LastEncryptColumn(S2, S3, S0, S1) ^ Key[2], Out + 8);
		Store(LastEncryptColumn(S3, S0, S1, S2) ^ Key[3], Out + 12);
	}

	void FAes::DecryptBlock(const uint8* In, uint8* Out) const
	{
		uint32 S0 = Load(In) ^ DecryptKeys[0];
		uint32 S1 = Load(In + 4) ^ DecryptKeys[1];
		uint32 S2 = Load(In + 8) ^ DecryptKeys[2];
		uint32 S3 = Load(In + 12) ^ DecryptKeys[3];
		for (std::size_t Round = 1; Round < Rounds; ++Round)
		{
			const uint32* Key = &DecryptKeys[Round * 4];
			const uint32 T0 = DecryptColumn(S0, S3, S2, S1) ^ Key[0];
			const uint32 T1 = DecryptColumn(S1, S0, S3, S2) ^ Key[1];
			const uint32 T2 = DecryptColumn(S2, S1, S0, S3) ^ Key[2];
			const uint32 T3 = DecryptColumn(S3, S2, S1, S0) ^ Key[3];
			S0 = T0;
			S1 = T1;
			S2 = T2;
			S3 = T3;
		}
		const uint32* Key = &DecryptKeys[Rounds * 4];
		Store(LastDecryptColumn(S0, S3, S2, S1) ^ Key[0], Out);
		Store(LastDecryptColumn(S1, S0, S3, S2) ^ Key[1], Out + 4);
		Store(LastDecryptColumn(S2, S1, S0, S3) ^ Key[2], Out + 8);
		Store(LastDecryptColumn(S3, S2, S1, S0) ^ Key[3], Out + 12);
	}

	FAesXts128::FAesXts128(std::span<const uint8, 16> DataKey, std::span<const uint8, 16> TweakKey)
		: Data(DataKey), Tweak(TweakKey)
	{
	}

	void FAesXts128::DecryptSector(std::span<uint8> Sector, uint64 Number) const
	{
		std::array<uint8, FAes::BlockSize> Mask{};
		for (std::size_t Index = 0; Index < 8; ++Index)
		{
			Mask[Index] = static_cast<uint8>(Number >> (Index * 8));
		}
		Tweak.EncryptBlock(Mask.data(), Mask.data());
		std::size_t Start = 0;
#if PSYPHER_AES_INSTRUCTIONS
		static const bool bInstructions = HasInstructions();
		if (bInstructions)
		{
			Start = DecryptGroups(Sector, Data.DecryptKeys.data(), Data.Rounds, Mask);
		}
#endif
		for (std::size_t Offset = Start; Offset + FAes::BlockSize <= Sector.size(); Offset += FAes::BlockSize)
		{
			uint8* Block = Sector.data() + Offset;
			for (std::size_t Index = 0; Index < FAes::BlockSize; ++Index)
			{
				Block[Index] ^= Mask[Index];
			}
			Data.DecryptBlock(Block, Block);
			for (std::size_t Index = 0; Index < FAes::BlockSize; ++Index)
			{
				Block[Index] ^= Mask[Index];
			}
			// The next block's mask is this one times x in GF(2^128), the bytes little-endian.
			uint8 Carry = 0;
			for (uint8& Byte : Mask)
			{
				const uint8 Next = static_cast<uint8>(Byte >> 7);
				Byte = static_cast<uint8>(Byte << 1 | Carry);
				Carry = Next;
			}
			if (Carry != 0)
			{
				Mask[0] ^= 0x87;
			}
		}
	}
}
