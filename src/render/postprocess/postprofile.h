#pragma once

#include "render/postprocess/fogpass.h"
#include "render/postprocess/kuwaharapass.h"

#include <optional>
#include <string>

struct PostProfile {
    std::optional<KuwaharaSettings> kuwahara;
    std::string lut;
    std::optional<FogSettings> fog;
};
