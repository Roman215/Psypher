#include "Foundation/ByteSource.h"

#include "Foundation/PathText.h"

#include <algorithm>
#include <fstream>
#include <mutex>

namespace Psypher
{
	namespace
	{
		bool Within(uint64 Offset, uint64 Size, uint64 Total)
		{
			return Offset <= Total && Size <= Total - Offset;
		}

		class FFileSource final : public IByteSource
		{
		public:
			FFileSource(std::ifstream InFile, uint64 InSize, std::string InName)
				: File(std::move(InFile)), FileSize(InSize), Name(std::move(InName))
			{
			}

			uint64 Size() const override { return FileSize; }

			std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
			{
				if (!Within(Offset, Into.size(), FileSize))
				{
					return MakeError(Name + " is cut short");
				}
				const std::lock_guard Lock(Guard);
				File.clear();
				File.seekg(static_cast<std::streamoff>(Offset));
				File.read(reinterpret_cast<char*>(Into.data()), static_cast<std::streamsize>(Into.size()));
				if (!File || static_cast<std::size_t>(File.gcount()) != Into.size())
				{
					return MakeError(Name + " cannot be read");
				}
				return std::nullopt;
			}

		private:
			mutable std::mutex Guard;
			mutable std::ifstream File;
			uint64 FileSize = 0;
			std::string Name;
		};

		class FLentSource final : public IByteSource
		{
		public:
			FLentSource(std::filesystem::path InPath, uint64 InSize, std::filesystem::file_time_type InWritten)
				: Path(std::move(InPath)), FileSize(InSize), Written(InWritten)
			{
			}

			uint64 Size() const override { return FileSize; }

			std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
			{
				if (!Within(Offset, Into.size(), FileSize))
				{
					return MakeError(NameText(Path) + " is cut short");
				}
				std::error_code Error;
				if (std::filesystem::last_write_time(Path, Error) != Written || Error)
				{
					return MakeError(NameText(Path) + " has changed");
				}
				std::ifstream File(Path, std::ios::binary);
				File.seekg(static_cast<std::streamoff>(Offset));
				File.read(reinterpret_cast<char*>(Into.data()), static_cast<std::streamsize>(Into.size()));
				if (!File)
				{
					return MakeError(NameText(Path) + " cannot be read");
				}
				return std::nullopt;
			}

		private:
			std::filesystem::path Path;
			uint64 FileSize = 0;
			std::filesystem::file_time_type Written;
		};

		class FRangeSource final : public IByteSource
		{
		public:
			FRangeSource(FByteSourcePtr InSource, uint64 InOffset, uint64 InSize)
				: Source(std::move(InSource)), Offset(InOffset), RangeSize(InSize)
			{
			}

			uint64 Size() const override { return RangeSize; }

			std::optional<FError> Read(uint64 At, std::span<uint8> Into) const override
			{
				if (!Within(At, Into.size(), RangeSize))
				{
					return MakeError("a read past the end of a file");
				}
				return Source->Read(Offset + At, Into);
			}

		private:
			FByteSourcePtr Source;
			uint64 Offset = 0;
			uint64 RangeSize = 0;
		};

		class FJoinedSource final : public IByteSource
		{
		public:
			explicit FJoinedSource(std::vector<FByteSourcePtr> InParts) : Parts(std::move(InParts))
			{
				for (const FByteSourcePtr& Part : Parts)
				{
					WholeSize += Part->Size();
				}
			}

			uint64 Size() const override { return WholeSize; }

			std::optional<FError> Read(uint64 At, std::span<uint8> Into) const override
			{
				if (!Within(At, Into.size(), WholeSize))
				{
					return MakeError("a read past the end of a file");
				}
				for (const FByteSourcePtr& Part : Parts)
				{
					if (Into.empty())
					{
						break;
					}
					if (Part->Size() <= At)
					{
						At -= Part->Size();
						continue;
					}
					const auto Here = static_cast<std::size_t>(std::min<uint64>(Part->Size() - At, Into.size()));
					if (std::optional<FError> Error = Part->Read(At, Into.first(Here)))
					{
						return Error;
					}
					Into = Into.subspan(Here);
					At = 0;
				}
				return std::nullopt;
			}

		private:
			std::vector<FByteSourcePtr> Parts;
			uint64 WholeSize = 0;
		};

		class FHeldSource final : public IByteSource
		{
		public:
			explicit FHeldSource(std::vector<uint8> InBytes) : Bytes(std::move(InBytes)) {}

			uint64 Size() const override { return Bytes.size(); }

			std::optional<FError> Read(uint64 At, std::span<uint8> Into) const override
			{
				if (!Within(At, Into.size(), Bytes.size()))
				{
					return MakeError("a read past the end of a file");
				}
				std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(At), Into.size(), Into.begin());
				return std::nullopt;
			}

		private:
			std::vector<uint8> Bytes;
		};
	}

	TResult<FByteSourcePtr> OpenLentSource(const std::filesystem::path& Path)
	{
		std::error_code Error;
		const uint64 Size = std::filesystem::file_size(Path, Error);
		const std::filesystem::file_time_type Written = Error ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(Path, Error);
		if (Error || !std::ifstream(Path, std::ios::binary))
		{
			return MakeError("the file " + PathText(Path) + " cannot be opened");
		}
		return FByteSourcePtr(std::make_shared<FLentSource>(Path, Size, Written));
	}

	FByteSourcePtr MakeHeldSource(std::vector<uint8> Bytes)
	{
		return std::make_shared<FHeldSource>(std::move(Bytes));
	}

	TResult<FByteSourcePtr> OpenFileSource(const std::filesystem::path& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		if (!File)
		{
			return MakeError("the file " + PathText(Path) + " cannot be opened");
		}
		File.seekg(0, std::ios::end);
		const std::streamoff End = File.tellg();
		if (End < 0)
		{
			return MakeError("the file " + PathText(Path) + " cannot be read");
		}
		return FByteSourcePtr(std::make_shared<FFileSource>(std::move(File), static_cast<uint64>(End), NameText(Path)));
	}

	FByteSourcePtr MakeRangeSource(FByteSourcePtr Source, uint64 Offset, uint64 Size)
	{
		return std::make_shared<FRangeSource>(std::move(Source), Offset, Size);
	}

	FByteSourcePtr MakeJoinedSource(std::vector<FByteSourcePtr> Parts)
	{
		return std::make_shared<FJoinedSource>(std::move(Parts));
	}

	TResult<std::vector<uint8>> ReadBytes(const IByteSource& Source, uint64 Offset, uint64 Size)
	{
		if (!Within(Offset, Size, Source.Size()))
		{
			return MakeError("a read past the end of a file");
		}
		std::vector<uint8> Bytes(static_cast<std::size_t>(Size));
		if (std::optional<FError> Error = Source.Read(Offset, Bytes))
		{
			return *Error;
		}
		return Bytes;
	}
}
