#include "Platforms/PlayStation4/PfsViews.h"

#include "Formats/Inflate.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <mutex>
#include <vector>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr uint64 SectorSize = 0x1000;

		bool Within(uint64 Offset, uint64 Size, uint64 Total)
		{
			return Offset <= Total && Size <= Total - Offset;
		}

		class FDecryptedImage final : public IByteSource
		{
		public:
			FDecryptedImage(FByteSourcePtr InEncrypted, const FAesXts128& InCipher, uint64 InPlainSectors)
				: Encrypted(std::move(InEncrypted)), Cipher(InCipher), PlainSectors(InPlainSectors)
			{
			}

			uint64 Size() const override { return Encrypted->Size(); }

			std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
			{
				if (!Within(Offset, Into.size(), Size()))
				{
					return MakeError("a read past the end of a file system image");
				}
				while (!Into.empty())
				{
					const uint64 Sector = Offset / SectorSize;
					const std::size_t InSector = static_cast<std::size_t>(Offset % SectorSize);
					if (InSector == 0 && Into.size() >= SectorSize)
					{
						// Whole sectors are read straight into place and decrypted there.
						const std::size_t Sectors = Into.size() / SectorSize;
						const std::span<uint8> Whole = Into.first(Sectors * SectorSize);
						if (std::optional<FError> Error = Encrypted->Read(Offset, Whole))
						{
							return Error;
						}
						for (std::size_t Index = 0; Index < Sectors; ++Index)
						{
							Decrypt(Whole.subspan(Index * SectorSize, SectorSize), Sector + Index);
						}
						Into = Into.subspan(Whole.size());
						Offset += Whole.size();
						continue;
					}
					if (!Within(Sector * SectorSize, SectorSize, Size()))
					{
						return MakeError("a file system image cut short");
					}
					std::array<uint8, SectorSize> Buffer;
					if (std::optional<FError> Error = Encrypted->Read(Sector * SectorSize, Buffer))
					{
						return Error;
					}
					Decrypt(Buffer, Sector);
					const std::size_t Take = std::min<std::size_t>(SectorSize - InSector, Into.size());
					std::memcpy(Into.data(), Buffer.data() + InSector, Take);
					Into = Into.subspan(Take);
					Offset += Take;
				}
				return std::nullopt;
			}

		private:
			void Decrypt(std::span<uint8> Sector, uint64 Number) const
			{
				if (Number >= PlainSectors)
				{
					Cipher.DecryptSector(Sector, Number);
				}
			}

			FByteSourcePtr Encrypted;
			FAesXts128 Cipher;
			uint64 PlainSectors = 0;
		};

		class FCompressedImage final : public IByteSource
		{
		public:
			FCompressedImage(FByteSourcePtr InStored, uint32 InBlockSize, std::vector<uint64> InStarts)
				: Stored(std::move(InStored)), BlockSize(InBlockSize), Starts(std::move(InStarts))
			{
			}

			uint64 Size() const override { return (Starts.size() - 1) * BlockSize; }

			std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
			{
				if (!Within(Offset, Into.size(), Size()))
				{
					return MakeError("a read past the end of a file system image");
				}
				const std::lock_guard Lock(Guard);
				while (!Into.empty())
				{
					const uint64 Block = Offset / BlockSize;
					const std::size_t InBlock = static_cast<std::size_t>(Offset % BlockSize);
					const std::size_t Take = std::min<std::size_t>(BlockSize - InBlock, Into.size());
					const uint8* Bytes = nullptr;
					if (std::optional<FError> Error = Unpack(Block, Bytes))
					{
						return Error;
					}
					std::memcpy(Into.data(), Bytes + InBlock, Take);
					Into = Into.subspan(Take);
					Offset += Take;
				}
				return std::nullopt;
			}

		private:
			static constexpr uint64 NoBlock = std::numeric_limits<uint64>::max();

			/** A block kept unpacked, and when it was last asked for. */
			struct FSlot
			{
				uint64 Block = NoBlock;
				uint64 LastUse = 0;
				std::vector<uint8> Bytes;
			};

			std::optional<FError> Unpack(uint64 Block, const uint8*& Bytes) const
			{
				++Clock;
				auto Slot = std::find_if(Slots.begin(), Slots.end(), [Block](const FSlot& Kept) { return Kept.Block == Block; });
				if (Slot == Slots.end())
				{
					Slot = std::min_element(Slots.begin(), Slots.end(), [](const FSlot& A, const FSlot& B) { return A.LastUse < B.LastUse; });
					Slot->Block = NoBlock;
					Slot->Bytes.resize(BlockSize);
					const uint64 Start = Starts[Block];
					const uint64 StoredSize = Starts[Block + 1] - Start;
					if (StoredSize == BlockSize)
					{
						if (std::optional<FError> Error = Stored->Read(Start, Slot->Bytes))
						{
							return Error;
						}
					}
					else if (StoredSize > BlockSize)
					{
						std::fill(Slot->Bytes.begin(), Slot->Bytes.end(), uint8{0});
					}
					else
					{
						Packed.resize(static_cast<std::size_t>(StoredSize));
						if (std::optional<FError> Error = Stored->Read(Start, Packed))
						{
							return Error;
						}
						if (std::optional<FError> Error = InflateZlib(Packed, Slot->Bytes))
						{
							return Error;
						}
					}
					Slot->Block = Block;
				}
				Slot->LastUse = Clock;
				Bytes = Slot->Bytes.data();
				return std::nullopt;
			}

			FByteSourcePtr Stored;
			uint32 BlockSize = 0;
			/** Where each block's stored bytes begin, and after the last, where they end. */
			std::vector<uint64> Starts;
			mutable std::mutex Guard;
			mutable std::array<FSlot, 8> Slots;
			mutable std::vector<uint8> Packed;
			mutable uint64 Clock = 0;
		};
	}

	FByteSourcePtr MakeDecryptedImage(FByteSourcePtr Encrypted, const FAesXts128& Cipher, uint32 BlockSize)
	{
		return std::make_shared<FDecryptedImage>(std::move(Encrypted), Cipher, BlockSize / SectorSize);
	}

	TResult<FByteSourcePtr> OpenCompressedImage(FByteSourcePtr Stored)
	{
		constexpr std::array<uint8, 4> Magic{'P', 'F', 'S', 'C'};
		TResult<std::vector<uint8>> Header = ReadBytes(*Stored, 0, 0x30);
		if (!Header || !std::equal(Magic.begin(), Magic.end(), Header->begin()))
		{
			return MakeError("not a compressed file system image");
		}
		const uint32 BlockSize = LittleEndian::ReadU32(*Header, 0x0C);
		const uint64 TableAt = LittleEndian::ReadU64(*Header, 0x18);
		const uint64 Length = LittleEndian::ReadU64(*Header, 0x28);
		const bool bBlockSize = BlockSize >= 0x1000 && BlockSize <= 0x100000 && (BlockSize & (BlockSize - 1)) == 0;
		if (!bBlockSize || LittleEndian::ReadU64(*Header, 0x10) != BlockSize || Length == 0 || Length % BlockSize != 0)
		{
			return MakeError("a compressed file system image of a kind not supported");
		}
		const uint64 Blocks = Length / BlockSize;
		if (Blocks >= Stored->Size() / 8)
		{
			return MakeError("a compressed file system image cut short");
		}
		TResult<std::vector<uint8>> Table = ReadBytes(*Stored, TableAt, (Blocks + 1) * 8);
		if (!Table)
		{
			return Table.Error();
		}
		std::vector<uint64> Starts(static_cast<std::size_t>(Blocks + 1));
		for (std::size_t Index = 0; Index < Starts.size(); ++Index)
		{
			Starts[Index] = LittleEndian::ReadU64(*Table, Index * 8);
			if ((Index > 0 && Starts[Index] < Starts[Index - 1]) || Starts[Index] > Stored->Size())
			{
				return MakeError("a damaged compressed file system image");
			}
		}
		return FByteSourcePtr(std::make_shared<FCompressedImage>(std::move(Stored), BlockSize, std::move(Starts)));
	}
}
