#include "monitor.h"

#include "audio/audio.h"
#include "gl/texturecache.h"

static const std::string Icon = "interact";
static const std::string ScreenSuffix = "_screen";
static const std::string ClickSound = "monitorClick";

Monitor::Monitor(const std::string &name, const std::vector<std::string> &imageFiles) : Interactable(name, Icon) {
    m_imageFiles = imageFiles;
}

void Monitor::load(Scene &scene, MeshCache &meshCache, TextureCache &textureCache) {
    Interactable::load(scene, meshCache, textureCache);
    m_screen = getPart(scene, getName() + ScreenSuffix);
    m_images.clear();
    for (const std::string &file : m_imageFiles) {
        m_images.push_back(textureCache.getTexture(file));
    }
    showImage(scene, 0);
}

void Monitor::interact(InteractionContext &context) {
    Audio::play(ClickSound);
}

void Monitor::showImage(Scene &scene, int index) const {
    if (m_screen < 0 || index < 0 || index >= static_cast<int>(m_images.size())) {
        return;
    }
    setPartEmissiveMap(scene, m_screen, m_images[index]);
}
