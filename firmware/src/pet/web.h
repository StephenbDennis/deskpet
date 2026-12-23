// Messages to and from the web page.
#pragma once
#include "state.h"

namespace pet {

void tellState();                           // sends the page everything it shows
bool handleJson(const std::string& text, bool fromComputer);   // false if the text isn't a message from the page

}  // namespace pet
