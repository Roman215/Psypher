#pragma once

#include "Games/GamePlay.h"
#include "Games/PictureShelf.h"
#include "Support/TestWeb.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Psypher::Tests
{
	/** Pictures that go nowhere, but for their sizes. */
	class FEmptyShelf final : public IPictureShelf
	{
	public:
		virtual bool Upload(const FScenePictures& Pictures) override
		{
			bool bReplaced = false;
			(void)Shelved.Take(Pictures, bReplaced);
			return bReplaced;
		}
		virtual Presentation::FTextureSize Size(Presentation::FTextureReference Reference) const override { return Shelved.Size(Reference); }

	private:
		FShelvedPictures Shelved;
	};

	/** A program without a window, which remembers what the game has asked of it. */
	class FTestProgram final : public IGameProgram
	{
	public:
		virtual IPictureShelf& NewShelf() override
		{
			++Shelves;
			Shelf = std::make_unique<FEmptyShelf>();
			return *Shelf;
		}
		virtual void Hear(std::shared_ptr<FSoundQueue> Sound) override { Heard = std::move(Sound); }
		virtual IGameWindow* Window() override { return nullptr; }
		virtual std::optional<std::vector<FGivenFile>> PickedFiles() override { return Picked; }
		virtual IWebPages* Web() override { return bHasWeb ? &Pages : nullptr; }
		virtual bool IsKeptUpToDate() const override { return bKeptUpToDate; }
		virtual std::string Version() const override { return "0.1.0"; }
		virtual void Quit() override { bQuit = true; }
		virtual std::string ComputersLanguage() const override { return "en-US"; }
		virtual void Tell(ETold What, const std::string& Line) override
		{
			// The look for the PS3's system files tells from a thread of its own.
			if (What == ETold::Note) { Notes.push_back(Line); }
		}

		/** None: the games' folder is looked through alone. */
		std::optional<std::vector<FGivenFile>> Picked;
		FTestWeb Pages;
		bool bHasWeb = false, bKeptUpToDate = false;
		std::unique_ptr<FEmptyShelf> Shelf;
		int32 Shelves = 0;
		std::shared_ptr<FSoundQueue> Heard;
		std::vector<std::string> Notes;
		bool bQuit = false;
	};

	/** The player's folders within one of the test's own, the games where they are. */
	inline FPlayersFolders PlayersFolders(const std::filesystem::path& Own, const std::filesystem::path& Games)
	{
		return {Games, Own / "Mods", Own / "Exports", Own / "SaveGames"};
	}
}
