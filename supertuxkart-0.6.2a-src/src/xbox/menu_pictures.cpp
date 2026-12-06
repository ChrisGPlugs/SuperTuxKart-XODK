// SuperTuxKart for XODK: the menu pictures stay in memory only while they can be shown (menu_pictures.hpp).
#include "xbox/menu_pictures.hpp"
#include <cstdio>
#include <string>
#include <vector>
#include <plib/ssg.h>
#include <xodk/graphics/gpu.hpp>
#include "material.hpp"
#include "material_manager.hpp"
#include "stk_config.hpp"
#include "user_config.hpp"

namespace
{
    float gpuUsedMegabytes()
    {
        return xodk::graphics::gpu::GetMemoryStatistics().usedBytes / 1048576.0f;
    }
    ssgTexture *texture(const std::string &name)
    {
        Material *m = material_manager->getMaterial(name);
        ssgSimpleState *state = m ? m->getState() : NULL;
        return state ? state->getTexture() : NULL;
    }
    /** Every menu picture's texture, and which of them the menus show now. */
    void pictures(std::vector<ssgTexture*> &all, ssgTexture *&main, ssgTexture *&background)
    {
        for (const std::string &n : stk_config->m_mainmenu_background) all.push_back(texture(n));
        for (const std::string &n : stk_config->m_menu_background)     all.push_back(texture(n));
        const int index = user_config->getBackgroundIndex();
        main       = texture(stk_config->getMainMenuPicture(index));
        background = texture(stk_config->getBackgroundPicture(index));
    }
}

namespace XboxMenuPictures
{
void keepPicked()
{
    std::vector<ssgTexture*> all;
    ssgTexture *main, *background;
    pictures(all, main, background);
    const float before = gpuUsedMegabytes();
    int freed = 0, loaded = 0;
    for (ssgTexture *t : all)
    {
        if (!t || t == main || t == background || !t->isImageLoaded()) continue;
        t->unloadImage();
        freed++;
    }
    for (ssgTexture *t : {main, background})
    {
        if (!t || t->isImageLoaded()) continue;
        t->reloadImage();
        loaded++;
    }
    if (freed || loaded)
        printf("STK: menu pictures: %d loaded, %d freed: %+.1f MB of the GPU heap\n", loaded, freed,
               gpuUsedMegabytes() - before);
}   // keepPicked

bool pickedLoaded()
{
    std::vector<ssgTexture*> all;
    ssgTexture *main, *background;
    pictures(all, main, background);
    return (!main || main->isImageLoaded()) && (!background || background->isImageLoaded());
}   // pickedLoaded

unsigned int backgroundHandle()
{
    std::vector<ssgTexture*> all;
    ssgTexture *main, *background;
    pictures(all, main, background);
    return background && background->isImageLoaded() ? background->getHandle() : 0;
}   // backgroundHandle

void freeAll(bool keep_background)
{
    std::vector<ssgTexture*> all;
    ssgTexture *main, *background;
    pictures(all, main, background);
    const float before = gpuUsedMegabytes();
    int freed = 0;
    for (ssgTexture *t : all)
    {
        if (!t || !t->isImageLoaded()) continue;
        if (keep_background && t == background) continue;
        t->unloadImage();
        freed++;
    }
    // XODK frees a texture's memory once the GPU has finished with it.
    glFinish();
    if (freed)
        printf("STK: menu pictures: %d freed for the race: %.1f MB of the GPU heap\n", freed,
               before - gpuUsedMegabytes());
}   // freeAll
}   // namespace XboxMenuPictures
