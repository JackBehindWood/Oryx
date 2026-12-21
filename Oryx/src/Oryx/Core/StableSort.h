#pragma once

namespace oryx
{

// Stable insertion sort that never allocates. std::stable_sort asks libstdc++ for a
// temporary buffer, which breaks the zero-allocation frame contract. Use for the small
// fixed-size index arrays the GUI sorts every frame.
template <typename Iterator, typename Less>
void stable_sort_in_place(Iterator first, Iterator last, Less less)
{
    for (Iterator it = first; it != last; ++it)
    {
        auto value = *it;
        Iterator hole = it;
        while (hole != first)
        {
            Iterator before = hole;
            --before;
            if (!less(value, *before))
                break;
            *hole = *before;
            hole = before;
        }
        *hole = value;
    }
}

} // namespace oryx
