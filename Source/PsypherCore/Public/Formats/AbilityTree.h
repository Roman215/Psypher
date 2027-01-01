#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	/** One sprite of the skills screen's tree: which sheet it is drawn from, what it stands for, and its looks. */
	struct FAbilityPart
	{
		/** The sheet: 0 the screen's common one, 1-5 each character's skills', 6-10 each character's abilities'. */
		int32 Sheet = 0;
		/** What it stands for on a node: 2 the frame, 3 the icon, 4 and 5 the marks over it (others: 0, 1). */
		int32 Role = 0;
		float X = 0.0f, Y = 0.0f;
		float ScaleX = 1.0f, ScaleY = 1.0f;
		/** Its place in the drawing order among the screen's sprites. */
		int32 Order = 0;
		/** The animation each of its states plays. */
		std::vector<int32> States;
	};

	/** A point along a link, lit at its frame of the link's lighting. */
	struct FAbilityLinkPoint
	{
		float X = 0.0f, Y = 0.0f;
		int32 Frame = 0;
	};

	/** A vertex of a link's light line, as the file holds it. */
	struct FAbilityLineVertex
	{
		float X = 0.0f, Y = 0.0f;
		uint32 Word = 0;
	};

	/** A link from a node to the node of another skill: learning the one opens the other. */
	struct FAbilityLink
	{
		int32 Skill = -1;
		/** The points' animations: shut, lighting, lit, dimmed, and learned. */
		std::array<int32, 5> Animations{};
		std::vector<FAbilityLinkPoint> Points;
		std::vector<FAbilityLineVertex> Line;
	};

	/** A node of the tree: a skill (or none), its place, its sprites and its links. */
	struct FAbilityNode
	{
		std::array<char, 4> Tag{};
		float X = 0.0f, Y = 0.0f;
		int32 Skill = -1;
		std::vector<FAbilityPart> Parts;
		std::vector<FAbilityLink> Links;
	};

	/** A character's tree of skills (ABILITY/OSE_<name>_P.OAB): the background, the cursor and the nodes. */
	struct FAbilityTree
	{
		float BackgroundX = 0.0f, BackgroundY = 0.0f;
		std::vector<FAbilityPart> Background;
		std::vector<FAbilityPart> Cursor;
		/** The skill whose node the cursor starts on when none is pending. */
		int32 CursorSkill = -1;
		std::vector<FAbilityNode> Nodes;
	};

	/**
	 * Reads a tree in the console's byte order: the tag "OAB", the offsets of the background, the cursor and the nodes
	 * ("SKLH", their count, then 64 bytes each). A part is 36 bytes with its states 12 bytes each at its own offset; a
	 * link 40 bytes with its points and its line 12 bytes each. Anything running past the file makes it an error.
	 */
	PSYPHERCORE_API TResult<FAbilityTree> ReadAbilityTree(std::span<const uint8> Bytes, EPlatform Platform);
}
