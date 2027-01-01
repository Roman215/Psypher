#include "App/PickedFiles.h"

#include "Foundation/WholeFiles.h"
#include "Kit/SystemFiles.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>
#include <span>
#include <string_view>
#include <utility>

namespace Psypher::Sdl
{
	namespace
	{
		/** Between a file's name and its address, neither of which has one. */
		constexpr char Between = '\t';

		struct FCloseStream
		{
			void operator()(SDL_IOStream* Stream) const { SDL_CloseIO(Stream); }
		};
		using FStream = std::unique_ptr<SDL_IOStream, FCloseStream>;

		/** A file SDL has open, read where it lies. */
		class FStreamSource final : public IByteSource
		{
		public:
			FStreamSource(FStream InStream, uint64 InSize, std::string InName) : Stream(std::move(InStream)), Whole(InSize), Name(std::move(InName)) {}

			uint64 Size() const override { return Whole; }

			std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const override
			{
				if (Whole < Offset || Whole - Offset < Into.size())
				{
					return MakeError(Name + " is cut short");
				}
				const std::lock_guard Lock(Guard);
				const bool bRead = SDL_SeekIO(Stream.get(), static_cast<Sint64>(Offset), SDL_IO_SEEK_SET) == static_cast<Sint64>(Offset)
					&& SDL_ReadIO(Stream.get(), Into.data(), Into.size()) == Into.size();
				return bRead ? std::nullopt : std::optional(MakeError(Name + " cannot be read"));
			}

		private:
			mutable std::mutex Guard;
			FStream Stream;
			const uint64 Whole;
			const std::string Name;
		};
	}

	FPickedFiles::FPickedFiles(std::filesystem::path InFile) : File(std::move(InFile))
	{
		const auto Bytes = ReadWholeFile(File);
		if (!Bytes || !*Bytes)
		{
			return;
		}
		std::string_view Text(reinterpret_cast<const char*>((*Bytes)->data()), (*Bytes)->size());
		while (!Text.empty())
		{
			const std::size_t End = std::min(Text.find('\n'), Text.size());
			const std::string_view Line = Text.substr(0, End);
			Text.remove_prefix(std::min(End + 1, Text.size()));
			if (const std::size_t At = Line.find(Between); At != std::string_view::npos)
			{
				Files.push_back({std::string(Line.substr(0, At)), std::string(Line.substr(At + 1))});
			}
		}
	}

	void FPickedFiles::Add(const std::vector<std::string>& Addresses)
	{
		for (const std::string& Address : Addresses)
		{
			SdlKit::KeepPickedFile(Address);
			std::string Name = SdlKit::NameOfPickedFile(Address);
			std::ranges::replace_if(Name, [](char Each) { return Each == Between || Each == '\n'; }, ' ');
			SDL_Log("Picked: %s", Name.c_str());
			const auto Before = std::ranges::find(Files, Name, &FPicked::Name);
			if (Before == Files.end())
			{
				Files.push_back({std::move(Name), Address});
			}
			else if (Before->Address != Address)
			{
				SdlKit::ForgetPickedFile(std::exchange(Before->Address, Address));
			}
		}
		Keep();
	}

	std::vector<FGivenFile> FPickedFiles::Open() const
	{
		std::vector<FGivenFile> Opened;
		std::ranges::transform(Files, std::back_inserter(Opened), [](const FPicked& Each) { return Open(Each.Name, Each.Address); });
		return Opened;
	}

	FGivenFile FPickedFiles::Open(const std::string& Name, const std::string& Address)
	{
		FGivenFile Given{Name, nullptr};
		// Android has no letter for bytes as they are.
		FStream Stream(SDL_IOFromFile(Address.c_str(), "r"));
		if (const Sint64 Size = Stream != nullptr ? SDL_GetIOSize(Stream.get()) : 0; 0 < Size)
		{
			Given.Bytes = std::make_shared<FStreamSource>(std::move(Stream), static_cast<uint64>(Size), Name);
		}
		return Given;
	}

	std::vector<std::string> FPickedFiles::Gone() const
	{
		std::vector<std::string> Names;
		for (const FPicked& Each : Files)
		{
			if (Open(Each.Name, Each.Address).Bytes == nullptr) { Names.push_back(Each.Name); }
		}
		return Names;
	}

	void FPickedFiles::ForgetGone()
	{
		std::erase_if(Files, [](const FPicked& Each)
		{
			const bool bGone = Open(Each.Name, Each.Address).Bytes == nullptr;
			if (bGone) { SdlKit::ForgetPickedFile(Each.Address); }
			return bGone;
		});
		Keep();
	}

	void FPickedFiles::Keep() const
	{
		std::string Text;
		for (const FPicked& Each : Files) { Text += Each.Name + Between + Each.Address + "\n"; }
		if (const auto Failed = ReplaceWholeFile(File, {reinterpret_cast<const uint8*>(Text.data()), Text.size()}))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The files picked: %s", Failed->Message.c_str());
		}
	}
}
