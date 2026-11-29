#pragma once

#include "camera/camerapose.h"

#include <string>
#include <vector>

namespace CameraPathReader {
bool load(const std::string &file, std::vector<CameraKey> &keys);
}
