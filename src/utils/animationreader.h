#pragma once

#include "utils/animationdata.h"

#include <string>

namespace AnimationReader {
bool load(const std::string &file, AnimationData &animations);
}
