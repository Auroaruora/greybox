#pragma once

#include "render/postprocess/kuwaharapass.h"

#include <optional>
#include <string>

struct PostProfile {
    std::optional<KuwaharaSettings> kuwahara;
    std::string lut;
};
