#pragma once
#include <string>

// The pet's fonts hold plain letters only. Also cuts text to a length.
inline std::string plainText(std::string text, size_t longest) {
  if (text.size() > longest) text.resize(longest);
  for (char& c : text)
    if (c < 32 || c > 126) c = '?';
  return text;
}
