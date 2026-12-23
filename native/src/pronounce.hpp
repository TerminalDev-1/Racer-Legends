#pragma once
// Tells the voices how to say a text, with the book that native/tools/words.mjs
// made. What is not in there is put together from smaller words, or read
// letter by letter the way English usually goes.
#include <string>
#include <vector>

// The sounds of a text, written in the phonetic alphabet.
std::string pronounce(const std::string& text, bool british);
// The same as numbers for the voice model.
std::vector<int> sounds(const std::string& text, bool british);
