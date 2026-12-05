//  SuperTuxKart - a fun racing game with go-kart
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

// std::random_shuffle was removed in C++17. This is the same shuffle with std::rand() (what GNU libstdc++'s
// random_shuffle did), so the choice of AI karts stays as random as before, seeded by srand as before.

#ifndef HEADER_RANDOM_SHUFFLE_HPP
#define HEADER_RANDOM_SHUFFLE_HPP

#include <algorithm>
#include <cstdlib>
#include <iterator>

template <typename RandomIt>
void randomShuffle(RandomIt first, RandomIt last)
{
    if (first == last)
        return;
    for (RandomIt i = first + 1; i != last; ++i)
        std::iter_swap(i, first + std::rand() % ((i - first) + 1));
}

#endif
