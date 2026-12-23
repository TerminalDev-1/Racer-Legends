#pragma once
// The files that assets.S puts inside the program.
#include <cstddef>
#include <span>

#define ASSET(name) extern "C" const unsigned char name[], name##_end[];
ASSET(barlow_600)
ASSET(barlow_700)
ASSET(barlow_800)
ASSET(barlow_condensed_600)
ASSET(barlow_condensed_700)
ASSET(barlow_condensed_800)
ASSET(people)
ASSET(words)
#undef ASSET
using Asset = std::span<const unsigned char>;
#define asset(name) Asset(name, size_t(name##_end - name))
