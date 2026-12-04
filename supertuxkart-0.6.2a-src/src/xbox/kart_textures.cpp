// SuperTuxKart for XODK: only the racing karts' textures stay in memory during a race (kart_textures.hpp).

#include "xbox/kart_textures.hpp"

#include <cstdio>
#include <set>
#include <string>

#include <plib/ssg.h>
#include <xodk/graphics/gpu.hpp>

#include "karts/kart_model.hpp"
#include "karts/kart_properties.hpp"
#include "karts/kart_properties_manager.hpp"
#include "race_manager.hpp"
#include "xbox/xbox_platform.hpp"

namespace
{
    float gpuUsedMegabytes()
    {
        return xodk::graphics::gpu::GetMemoryStatistics().usedBytes / 1048576.0f;
    }

    /** The textures under e, loaded from a karts/ folder. */
    void collect(ssgEntity *e, std::set<ssgTexture*> &out)
    {
        if (!e) return;
        if (e->isAKindOf(ssgTypeLeaf()))
        {
            ssgState *state = static_cast<ssgLeaf*>(e)->getState();
            if (state && state->isAKindOf(ssgTypeSimpleState()))
            {
                ssgTexture *t = static_cast<ssgSimpleState*>(state)->getTexture();
                const char *f = t ? t->getFilename() : NULL;
                if (f && (std::string(f).find("/karts/") != std::string::npos ||
                          std::string(f).find("\\karts\\") != std::string::npos))
                    out.insert(t);
            }
        }
        else if (e->isAKindOf(ssgTypeBranch()))
        {
            ssgBranch *b = static_cast<ssgBranch*>(e);
            for (int i = 0; i < b->getNumKids(); i++)
                collect(b->getKid(i), out);
        }
    }   // collect

    std::set<ssgTexture*> g_unloaded;
}

namespace XboxKartTextures
{

void keepOnly(const std::vector<std::string> &racing_karts)
{
    std::set<ssgTexture*> keep, all;
    for (unsigned int i = 0; i < kart_properties_manager->getNumberOfKarts(); i++)
    {
        const KartProperties *kp = kart_properties_manager->getKartById(i);
        bool racing = false;
        for (const std::string &r : racing_karts)
            if (r == kp->getIdent()) racing = true;
        collect(kp->getKartModel()->getRoot(), racing ? keep : all);
    }
    printf("STK: karts in the race:");
    for (const std::string &r : racing_karts) printf(" %s", r.c_str());
    printf("\n");
    float before = gpuUsedMegabytes();
    int count = 0;
    for (ssgTexture *t : all)
    {
        if (keep.count(t) || !t->isImageLoaded()) continue;
        t->unloadImage();
        g_unloaded.insert(t);
        count++;
    }
    // XODK frees a texture's memory once the GPU has finished with it: wait for that now, before the track loads.
    glFinish();
    // A racing kart whose textures were freed for an earlier race (a new race that did not pass through the
    // kart-selection screen) gets them back.
    int reloaded = 0;
    for (ssgTexture *t : keep)
    {
        if (t->isImageLoaded()) continue;
        t->reloadImage();
        g_unloaded.erase(t);
        reloaded++;
    }
    if (reloaded) printf("STK: reloaded %d textures of racing karts\n", reloaded);
    printf("STK: freed %d textures of karts not in the race: %.1f MB of the GPU heap\n", count,
           before - gpuUsedMegabytes());
}   // keepOnly

void restoreAll()
{
    if (g_unloaded.empty()) return;
    float before = gpuUsedMegabytes();
    for (ssgTexture *t : g_unloaded)
        t->reloadImage();
    printf("STK: reloaded %d kart textures: %.1f MB of the GPU heap\n", (int)g_unloaded.size(),
           gpuUsedMegabytes() - before);
    g_unloaded.clear();
}   // restoreAll

void testCycle(float dt)
{
    static float time = 0;
    static int step = 0;
    if (step >= 2 || !XboxPlatform::testFlag("kart-texture-test")) return;
    time += dt;
    if (step == 0 && time > 5)
    {
        std::set<ssgTexture*> freed = g_unloaded;
        restoreAll();
        int loaded = 0;
        for (ssgTexture *t : freed) loaded += t->isImageLoaded();
        printf("STK: kart texture test: %d of %d textures loaded again\n", loaded, (int)freed.size());
        step = 1;
    }
    else if (step == 1 && time > 8)
    {
        std::vector<std::string> racing_karts;
        for (unsigned int i = 0; i < race_manager->getNumKarts(); i++)
            racing_karts.push_back(race_manager->getKartName(i));
        keepOnly(racing_karts);
        printf("STK: kart texture test: done\n");
        step = 2;
    }
}   // testCycle

}   // namespace XboxKartTextures
