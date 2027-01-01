#pragma once

#include "Formats/BookScript.h"

#include <array>

namespace Psypher
{
	/** A picture of a book's art: its animation file, its picture file, and the animation's name. */
	struct FBookArt
	{
		std::string Sprites, Picture, Animation;

		bool IsOfSprites(const FBookArt& Other) const { return Sprites == Other.Sprites; }
	};

	/** How the words of a page's frame are set. */
	struct FBookLetters
	{
		/** A letter's size, and what lies between two, across and down. */
		int32 Across = 24, Down = 30, ApartAcross = 3, ApartDown = 20;
		/** How many letters a line holds and how many lines the frame: what the frame is as large as. */
		int32 Letters = 21, Lines = 14;
		bool bCentred = false, bFirstFont = false;
		/** 0 over the paper, 1 adding to it, 2 taking from it. */
		int32 Blend = 0;

		std::array<float, 2> Area() const
		{
			return {static_cast<float>((Across + ApartAcross) * Letters - ApartAcross),
				static_cast<float>((Down + ApartDown) * Lines - ApartDown)};
		}
		bool operator==(const FBookLetters&) const = default;
	};

	/** What a page shows, in the order it comes onto it. */
	struct FBookPart
	{
		enum class EKind : uint8
		{
			/** Words in a frame. */
			Text,
			/** A picture in a frame, with its words. */
			Picture,
			/** A picture over the page. */
			Overlap,
			/** A part of the page itself, drawn apart over it. */
			Shadow,
		};

		EKind Kind = EKind::Text;
		/** The frame it is in, for words and their pictures. */
		int32 Frame = 0;
		std::string Words;
		FBookLetters Letters;
		FBookArt Art;
		/** A picture over the page stands at once where its label says that it is cut out of it. */
		bool bCutOut = false;
		std::array<float, 2> Place{};
		/** The page's own part, by its track. */
		int32 Track = 0;
	};

	/** A page's frame: a place on the paper, by the paper's boxes, that words are set in. */
	struct FBookFrame
	{
		int32 Order = 0;
		FBookLetters Letters;
	};

	struct FBookPage
	{
		/** The paper's animation that the page names anew, and those it is turned by from this page on and back (empty: those
		 * that follow the paper's own). */
		std::string Paper, TurnOn, TurnBack;
		/** The frames that stay as they were on the page before while this one comes or goes. */
		std::vector<int32> Kept;
		/** By their numbers. */
		std::vector<FBookFrame> Frames;
		std::vector<FBookPart> Parts;
	};

	/** A book of the bookshelf as it is leafed through: its paper, and its pages. */
	struct FBookPages
	{
		FBookArt Paper;
		std::vector<FBookPage> Pages;
	};

	/** A book's commands made into its pages: what stands before the first holds for each of them. */
	PSYPHERCORE_API TResult<FBookPages> ReadBookPages(const FBookScript& Script);
}
