#pragma once

#include "Foundation/Types.h"

#include <cstddef>
#include <span>
#include <utility>

namespace Psypher::Simulation
{
	enum class ELibrarySort { Qsort, Sequence };
	namespace LibrarySortDetail
	{
		/** Past this many elements a part is partitioned (while the depth allows), else sorted by insertion. */
		inline constexpr std::size_t InsertionLimit = 32;
		/** Past this many elements the pivot is the median of three medians of three. */
		inline constexpr std::size_t NintherLimit = 40;

		template <typename T>
		void Swap(T* Elements, std::size_t A, std::size_t B)
		{
			std::swap(Elements[A], Elements[B]);
		}

		/** A's element to A from C, C's from B, B's from A: two of the partition's swaps in one. */
		template <typename T>
		void Rotate(T* Elements, std::size_t A, std::size_t B, std::size_t C)
		{
			T Held = std::move(Elements[A]);
			Elements[A] = std::move(Elements[C]);
			Elements[C] = std::move(Elements[B]);
			Elements[B] = std::move(Held);
		}

		template <typename T, typename FCompare>
		void MedianOfThree(T* Elements, std::size_t A, std::size_t B, std::size_t C, FCompare& Compare)
		{
			if (Compare(Elements[B], Elements[A]) < 0)
			{
				Swap(Elements, A, B);
			}
			if (Compare(Elements[C], Elements[B]) < 0)
			{
				Swap(Elements, B, C);
			}
			if (Compare(Elements[B], Elements[A]) < 0)
			{
				Swap(Elements, A, B);
			}
		}

		/**
		 * The elements partitioned around a pivot guessed at the middle: those before it, those equal to it (returned as
		 * [First, Last)), those after it.
		 */
		template <typename T, typename FCompare>
		std::pair<std::size_t, std::size_t> Partition(T* E, std::size_t Count, FCompare& Compare, ELibrarySort Method)
		{
			const std::size_t Middle = Count >> 1;
			const std::size_t Last = Count - 1;
			if (Last <= NintherLimit)
			{
				MedianOfThree(E, 0, Middle, Last, Compare);
			}
			else
			{
				const std::size_t Step = Method == ELibrarySort::Sequence ? Count >> 3 : (Last >> 3) + 1;
				MedianOfThree(E, 0, Step, Step * 2, Compare);
				MedianOfThree(E, Middle - Step, Middle, Middle + Step, Compare);
				MedianOfThree(E, Last - Step * 2, Last - Step, Last, Compare);
				MedianOfThree(E, Step, Middle, Last - Step, Compare);
			}

			std::size_t PivotFirst = Middle;
			std::size_t PivotLast = Middle + 1;
			while (0 < PivotFirst && Compare(E[PivotFirst - 1], E[PivotFirst]) == 0)
			{
				--PivotFirst;
			}
			while (PivotLast < Count && Compare(E[PivotLast], E[PivotFirst]) == 0)
			{
				++PivotLast;
			}

			std::size_t GreaterFirst = PivotLast;
			std::size_t LessLast = PivotFirst;
			for (;;)
			{
				for (; GreaterFirst < Count; ++GreaterFirst)
				{
					const int Order = Compare(E[PivotFirst], E[GreaterFirst]);
					if (Order < 0)
					{
						continue;
					}
					if (Order > 0)
					{
						break;
					}
					Swap(E, PivotLast, GreaterFirst);
					++PivotLast;
				}
				for (; 0 < LessLast; --LessLast)
				{
					const int Order = Compare(E[LessLast - 1], E[PivotFirst]);
					if (Order < 0)
					{
						continue;
					}
					if (Order > 0)
					{
						break;
					}
					--PivotFirst;
					Swap(E, PivotFirst, LessLast - 1);
				}
				if (LessLast == 0 && GreaterFirst == Count)
				{
					return {PivotFirst, PivotLast};
				}
				if (LessLast == 0)
				{
					// No room below: the equal run moves up by one.
					if (PivotLast != GreaterFirst)
					{
						Rotate(E, GreaterFirst, PivotFirst, PivotLast);
					}
					else
					{
						Swap(E, GreaterFirst, PivotFirst);
					}
					++PivotLast;
					++PivotFirst;
					++GreaterFirst;
				}
				else if (GreaterFirst == Count)
				{
					// No room above: the equal run moves down by one.
					--LessLast;
					--PivotFirst;
					--PivotLast;
					if (LessLast != PivotFirst)
					{
						Rotate(E, LessLast, PivotLast, PivotFirst);
					}
					else
					{
						Swap(E, PivotFirst, PivotLast);
					}
				}
				else
				{
					Swap(E, GreaterFirst, LessLast - 1);
					++GreaterFirst;
					--LessLast;
				}
			}
		}

		/** The element at Hole sifted down to the bottom of a heap of Count, then back up as far as Top. */
		template <typename T, typename FCompare>
		void SiftHole(T* E, std::size_t Hole, std::size_t Top, std::size_t Count, FCompare& Compare)
		{
			std::size_t Child = Hole * 2 + 2;
			while (Child <= Count)
			{
				std::size_t Pick = Child;
				if (Child == Count || Compare(E[Child], E[Child - 1]) < 0)
				{
					Pick = Child - 1;
				}
				Swap(E, Hole, Pick);
				Hole = Pick;
				Child = Hole * 2 + 2;
			}
			while (Top < Hole)
			{
				const std::size_t Parent = (Hole - 1) >> 1;
				if (!(Compare(E[Hole], E[Parent]) > 0))
				{
					break;
				}
				Swap(E, Parent, Hole);
				Hole = Parent;
			}
		}

		template <typename T, typename FCompare>
		void HeapSort(T* E, std::size_t Count, FCompare& Compare)
		{
			for (std::size_t Hole = Count >> 1; Hole > 0;)
			{
				--Hole;
				if (Hole * 2 + 2 <= Count)
				{
					SiftHole(E, Hole, Hole, Count, Compare);
				}
			}
			while (Count >= 2)
			{
				Swap(E, 0, Count - 1);
				--Count;
				if (Count < 2)
				{
					break;
				}
				SiftHole(E, 0, 0, Count, Compare);
			}
		}

		template <typename T, typename FCompare>
		void InsertionSort(T* E, std::size_t Count, FCompare& Compare)
		{
			for (std::size_t Next = 1; Next < Count; ++Next)
			{
				std::size_t Place = 0;
				if (!(Compare(E[Next], E[0]) < 0))
				{
					// The library's scan has no bound: the first element, not greater, stops it.
					Place = Next;
					while (Place > 1 && Compare(E[Next], E[Place - 1]) < 0)
					{
						--Place;
					}
				}
				if (Place != Next)
				{
					T Held = std::move(E[Next]);
					for (std::size_t Index = Next; Index > Place; --Index)
					{
						E[Index] = std::move(E[Index - 1]);
					}
					E[Place] = std::move(Held);
				}
			}
		}

		template <typename T, typename FCompare>
		void Sort(T* First, std::size_t Count, std::size_t Depth, FCompare& Compare, ELibrarySort Method)
		{
			while (Count > InsertionLimit && Depth > 0)
			{
				const auto [PivotFirst, PivotLast] = Partition(First, Count, Compare, Method);
				Depth = (Depth >> 2) + (Depth >> 1);
				const std::size_t Before = PivotFirst;
				const std::size_t After = Count - PivotLast;
				if (Before > After)
				{
					Sort(First + PivotLast, After, Depth, Compare, Method);
					Count = Before;
				}
				else
				{
					Sort(First, Before, Depth, Compare, Method);
					First += PivotLast;
					Count = After;
				}
			}
			if (Count > InsertionLimit)
			{
				HeapSort(First, Count, Compare);
			}
			else
			{
				InsertionSort(First, Count, Compare);
			}
		}
	}

	/**
	 * The elements sorted as the PS4's C library's `qsort` sorts them, comparison for comparison: a quicksort on a
	 * median guess with a three-way partition, a heap sort once its depth runs out, insertion sorts of the small parts.
	 * Sequence sorting uses the C++ library's pivot spacing for large ranges. Its equal-key order can differ.
	 * Compare returns a negative, zero or positive int as `qsort`'s comparator does.
	 */
	template <typename T, std::size_t Extent, typename FCompare>
	void SortAsLibrary(std::span<T, Extent> Elements, FCompare Compare, ELibrarySort Method = ELibrarySort::Qsort)
	{
		LibrarySortDetail::Sort(Elements.data(), Elements.size(), Elements.size(), Compare, Method);
	}
}
