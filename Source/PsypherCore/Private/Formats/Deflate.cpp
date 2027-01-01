#include "Formats/Deflate.h"

#include "DeflateTables.h"

#include <algorithm>
#include <memory>
#include <array>
#include <queue>

namespace Psypher
{
	namespace
	{
		using namespace DeflateTables;

		constexpr std::size_t Window = 32768, ShortestCopy = 3, LongestCopy = 258;
		/** The earlier places tried for each copy. */
		constexpr int32 Tries = 24;
		constexpr std::size_t LiteralCodes = 286, DistanceCodes = 30, LengthCodes = 19;
		/** What a block holds before its codes are made anew for the next. */
		constexpr std::size_t BlockSteps = 65536;

		/** A byte as it is (no distance), or a copy of what was written before. */
		struct FStep
		{
			uint16 Length = 0;
			uint16 Distance = 0;
		};

		class FBitWriter
		{
		public:
			explicit FBitWriter(std::vector<uint8>& InInto) : Into(InInto) {}

			void Put(uint32 Value, int32 Bits)
			{
				Held |= uint64{Value} << Count;
				for (Count += Bits; 8 <= Count; Count -= 8)
				{
					Into.push_back(static_cast<uint8>(Held));
					Held >>= 8;
				}
			}
			void Finish()
			{
				if (0 < Count)
				{
					Into.push_back(static_cast<uint8>(Held));
				}
				Held = 0;
				Count = 0;
			}

		private:
			std::vector<uint8>& Into;
			uint64 Held = 0;
			int32 Count = 0;
		};

		/** A code for symbols that come as often as counted: its lengths, none over the most, and its bits as written. */
		template <std::size_t Size>
		struct TCode
		{
			std::array<uint8, Size> Lengths{};
			std::array<uint16, Size> Bits{};

			TCode(std::array<uint32, Size> Counts, int32 Most)
			{
				// Two symbols at the least, so that each has a bit of its own.
				Counts[0] = std::max(Counts[0], 1u);
				Counts[1] = std::max(Counts[1], 1u);
				while (!Measure(Counts, Most))
				{
					for (uint32& Each : Counts)
					{
						Each = (Each + 1) / 2;
					}
				}
				uint32 Next = 0;
				for (int32 Length = 1; Length <= Most; ++Length, Next <<= 1)
				{
					for (std::size_t Symbol = 0; Symbol < Size; ++Symbol)
					{
						if (Lengths[Symbol] == Length)
						{
							Bits[Symbol] = static_cast<uint16>(Reverse(Next++, Length));
						}
					}
				}
			}

			void Put(FBitWriter& Writer, std::size_t Symbol) const { Writer.Put(Bits[Symbol], Lengths[Symbol]); }

		private:
			/** Huffman's tree over the counts; false where a symbol lies deeper than the most. */
			bool Measure(const std::array<uint32, Size>& Counts, int32 Most)
			{
				using FNode = std::pair<uint64, uint32>;
				std::priority_queue<FNode, std::vector<FNode>, std::greater<>> Open;
				std::array<uint32, Size * 2> Above{};
				for (uint32 Symbol = 0; Symbol < Size; ++Symbol)
				{
					if (Counts[Symbol] != 0)
					{
						Open.emplace(Counts[Symbol], Symbol);
					}
				}
				uint32 Nodes = Size;
				while (1 < Open.size())
				{
					const FNode First = Open.top();
					Open.pop();
					const FNode Second = Open.top();
					Open.pop();
					Above[First.second] = Above[Second.second] = Nodes;
					Open.emplace(First.first + Second.first, Nodes++);
				}
				const uint32 Top = Nodes - 1;
				for (uint32 Symbol = 0; Symbol < Size; ++Symbol)
				{
					int32 Depth = 0;
					for (uint32 Node = Symbol; Counts[Symbol] != 0 && Node != Top; Node = Above[Node])
					{
						++Depth;
					}
					if (Most < Depth)
					{
						return false;
					}
					Lengths[Symbol] = static_cast<uint8>(Depth);
				}
				return true;
			}
		};

		template <typename TBases>
		std::size_t CodeOf(const TBases& Bases, uint32 Value)
		{
			return static_cast<std::size_t>(std::upper_bound(Bases.begin(), Bases.end(), Value) - Bases.begin()) - 1;
		}

		class FPacker
		{
		public:
			FPacker(std::span<const uint8> InBytes, std::vector<uint8>& Into) : Bytes(InBytes), Writer(Into)
			{
				Newest.fill(None);
				Earlier.assign(Window, None);
				for (std::size_t Length = 0; Length <= LongestCopy; ++Length)
				{
					LengthCode[Length] = static_cast<uint8>(Length < ShortestCopy ? 0 : CodeOf(LengthBase, static_cast<uint32>(Length)));
				}
			}

			void Run()
			{
				Steps.reserve(BlockSteps);
				std::size_t At = 0;
				do
				{
					Steps.clear();
					while (At < Bytes.size() && Steps.size() < BlockSteps)
					{
						At += Take(At);
					}
					PutBlock(At == Bytes.size());
				}
				while (At < Bytes.size());
				Writer.Finish();
			}

		private:
			static constexpr std::size_t None = static_cast<std::size_t>(-1);
			static constexpr int32 HashBits = 15;

			std::size_t HashAt(std::size_t At) const
			{
				const uint32 Three = uint32{Bytes[At]} | uint32{Bytes[At + 1]} << 8 | uint32{Bytes[At + 2]} << 16;
				return Three * 0x9E3779B1u >> (32 - HashBits);
			}

			void Remember(std::size_t At)
			{
				if (At + ShortestCopy <= Bytes.size())
				{
					std::size_t& Last = Newest[HashAt(At)];
					Earlier[At % Window] = Last;
					Last = At;
				}
			}

			/** The next step noted; how many bytes it stands for. */
			std::size_t Take(std::size_t At)
			{
				FStep Step{Bytes[At], 0};
				std::size_t Longest = ShortestCopy - 1;
				if (At + ShortestCopy <= Bytes.size())
				{
					const std::size_t Room = std::min(LongestCopy, Bytes.size() - At);
					std::size_t From = Newest[HashAt(At)];
					for (int32 Try = 0; Try < Tries && From != None && At - From < Window && Longest < Room; ++Try)
					{
						if (Bytes[From + Longest] == Bytes[At + Longest])
						{
							const std::size_t Same = static_cast<std::size_t>(std::mismatch(Bytes.begin() + static_cast<std::ptrdiff_t>(At),
								Bytes.begin() + static_cast<std::ptrdiff_t>(At + Room), Bytes.begin() + static_cast<std::ptrdiff_t>(From)).first
								- Bytes.begin()) - At;
							if (Longest < Same)
							{
								Longest = Same;
								Step = {static_cast<uint16>(Same), static_cast<uint16>(At - From)};
							}
						}
						const std::size_t Before = Earlier[From % Window];
						From = Before != None && Before < From ? Before : None;
					}
				}
				Steps.push_back(Step);
				const std::size_t Taken = Step.Distance != 0 ? Step.Length : 1;
				for (std::size_t Each = 0; Each < Taken; ++Each)
				{
					Remember(At + Each);
				}
				return Taken;
			}

			void PutBlock(bool bLast)
			{
				std::array<uint32, LiteralCodes> Literals{};
				std::array<uint32, DistanceCodes> Distances{};
				for (const FStep& Step : Steps)
				{
					++Literals[Step.Distance != 0 ? static_cast<std::size_t>(FirstLength) + LengthCode[Step.Length] : Step.Length];
					if (Step.Distance != 0)
					{
						++Distances[CodeOf(DistanceBase, Step.Distance)];
					}
				}
				++Literals[EndOfBlock];
				const TCode<LiteralCodes> OfLiterals(Literals, 15);
				const TCode<DistanceCodes> OfDistances(Distances, 15);

				std::vector<uint8> Lengths(OfLiterals.Lengths.begin(), OfLiterals.Lengths.end());
				Lengths.insert(Lengths.end(), OfDistances.Lengths.begin(), OfDistances.Lengths.end());
				PutHeader(Lengths, bLast);
				for (const FStep& Step : Steps)
				{
					if (Step.Distance == 0)
					{
						OfLiterals.Put(Writer, Step.Length);
						continue;
					}
					const std::size_t Length = LengthCode[Step.Length], Distance = CodeOf(DistanceBase, Step.Distance);
					OfLiterals.Put(Writer, static_cast<std::size_t>(FirstLength) + Length);
					Writer.Put(Step.Length - uint32{LengthBase[Length]}, LengthExtra[Length]);
					OfDistances.Put(Writer, Distance);
					Writer.Put(Step.Distance - uint32{DistanceBase[Distance]}, DistanceExtra[Distance]);
				}
				OfLiterals.Put(Writer, EndOfBlock);
			}

			/** A dynamic block's start: its codes' lengths, runs of the same told once. */
			void PutHeader(std::span<const uint8> Lengths, bool bLast)
			{
				struct FRun
				{
					uint8 Symbol = 0, Extra = 0;
				};
				constexpr uint8 Again = 16, FewZeros = 17, ManyZeros = 18;
				std::vector<FRun> Runs;
				for (std::size_t At = 0; At < Lengths.size();)
				{
					const uint8 Length = Lengths[At];
					std::size_t Same = 1;
					while (At + Same < Lengths.size() && Lengths[At + Same] == Length) { ++Same; }
					At += Same;
					if (Length != 0)
					{
						Runs.push_back({Length, 0});
						--Same;
					}
					while (3 <= Same)
					{
						const std::size_t Most = Length != 0 ? 6 : Same < 11 ? 10 : 138;
						const std::size_t Told = std::min(Same, Most);
						Runs.push_back(Length != 0 ? FRun{Again, static_cast<uint8>(Told - 3)}
							: Told < 11 ? FRun{FewZeros, static_cast<uint8>(Told - 3)} : FRun{ManyZeros, static_cast<uint8>(Told - 11)});
						Same -= Told;
					}
					Runs.insert(Runs.end(), Same, FRun{Length, 0});
				}
				std::array<uint32, LengthCodes> Counts{};
				for (const FRun& Run : Runs)
				{
					++Counts[Run.Symbol];
				}
				const TCode<LengthCodes> OfLengths(Counts, 7);
				constexpr uint32 Dynamic = 2;
				Writer.Put(bLast ? 1 : 0, 1);
				Writer.Put(Dynamic, 2);
				Writer.Put(static_cast<uint32>(LiteralCodes) - 257, 5);
				Writer.Put(static_cast<uint32>(DistanceCodes) - 1, 5);
				Writer.Put(static_cast<uint32>(LengthCodes) - 4, 4);
				for (const uint8 Symbol : LengthOrder)
				{
					Writer.Put(OfLengths.Lengths[Symbol], 3);
				}
				for (const FRun& Run : Runs)
				{
					OfLengths.Put(Writer, Run.Symbol);
					Writer.Put(Run.Extra, Run.Symbol == Again ? 2 : Run.Symbol == FewZeros ? 3 : Run.Symbol == ManyZeros ? 7 : 0);
				}
			}

			std::span<const uint8> Bytes;
			FBitWriter Writer;
			/** By three bytes' hash, the last place they stood at; and each place's one before it. */
			std::array<std::size_t, std::size_t{1} << HashBits> Newest;
			std::vector<std::size_t> Earlier;
			std::array<uint8, LongestCopy + 1> LengthCode{};
			std::vector<FStep> Steps;
		};
	}

	std::vector<uint8> DeflateZlib(std::span<const uint8> Bytes)
	{
		// Deflate with a window of 32 KB; the second byte makes the two a multiple of 31.
		std::vector<uint8> Packed{0x78, 0x9C};
		Packed.reserve(Bytes.size() / 2 + 64);
		const auto Packer = std::make_unique<FPacker>(Bytes, Packed);
		Packer->Run();
		const uint32 Sum = DeflateTables::Adler32(Bytes);
		for (const int32 Shift : {24, 16, 8, 0})
		{
			Packed.push_back(static_cast<uint8>(Sum >> Shift));
		}
		return Packed;
	}
}
