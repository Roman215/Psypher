#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** One command of a book script: its name and its arguments, as written (UTF-8). */
	struct FBookCommand
	{
		std::string Name;
		std::vector<std::string> Arguments;
	};

	/** A book of the bookshelf: its commands in order, and the index of each page's first command (`PAGE_BEGIN`). */
	struct FBookScript
	{
		std::vector<FBookCommand> Commands;
		std::vector<std::size_t> Pages;
	};

	/**
	 * Reads a book script (the `.txt` files of `ArchiveViewer`), the same file on both consoles: UTF-8 text in which each `@` outside
	 * a `//` comment starts a command that runs to the end of its line or a `;`. A command's arguments follow in
	 * parentheses, split at commas, with blanks and `//` comments dropped; `TEXT` and `TITLE` take everything to the
	 * matching parenthesis as one argument, kept but for tabs, carriage returns and the first line break. Anything else
	 * in the file is a comment.
	 */
	PSYPHERCORE_API TResult<FBookScript> ReadBookScript(std::span<const uint8> Bytes);

	/**
	 * Reads the bookshelf's list of book scripts (`ArchiveListBookShelf.txt`): a script's name a line, four lines a book,
	 * one for each of its levels. The game drops a byte-order mark's bytes, braces and carriage returns wherever they
	 * are, counts a last line only when it ends, and leaves out `Sample.txt`.
	 */
	PSYPHERCORE_API std::vector<std::string> ReadBookshelfList(std::span<const uint8> Bytes);
}
