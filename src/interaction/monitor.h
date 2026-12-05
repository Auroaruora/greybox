#pragma once

#include "interaction/interactable.h"

#include <string>
#include <vector>

class Monitor : public Interactable {
public:
    Monitor(const std::string &name, const std::vector<std::string> &imageFiles);

    void load(Scene &scene, MeshCache &meshCache, TextureCache &textureCache) override;
    void interact(InteractionContext &context) override;
    void showImage(Scene &scene, int index) const;

private:
    std::vector<std::string> m_imageFiles;
    std::vector<const Texture2D *> m_images;
    int m_screen = -1;
};
