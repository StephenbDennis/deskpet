// How a new pet moves in: a parcel comes, somebody says who is inside and what it is
// called, and out it hops. The very first one also explains itself.
#pragma once
#include "pets.h"

namespace pet {

// Returns false if nobody answered, or a pairing code has to go first; then call it again.
bool introduce(Intro from);
enum class Named : uint8_t { Yes, Back, Nobody };
Named askName(Animal a, std::string& name);   // on a small keyboard

}  // namespace pet
