#pragma once

#include "utils/audiodata.h"

#include <string>

namespace AudioReader {
bool load(const std::string &file, AudioData &audio);
}
