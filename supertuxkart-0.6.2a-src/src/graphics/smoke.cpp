
//  $Id: dust_cloud.cpp 1681 2008-04-09 13:52:48Z hikerstk $
//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2006 SuperTuxKart-Team
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "smoke.hpp"
#include "material_manager.hpp"
#include "karts/kart.hpp"
#include "physics/btKart.hpp"
#include "utils/constants.hpp"
#ifdef XODK
#  include "user_config.hpp"

#  include <vector>

// The modern skid smoke (Display Settings, PORT_NOTES.md): a thin wisp
// smouldering off the back wheels rather than puffs: three times as many
// particles, small and faint, on a plain soft dot (made here) instead of
// smoke.rgb's cloud, left behind the kart, rising and widening slowly as they
// fade in then out. Drawn over what is behind them as before (smoke does not
// glow). Looks only.
static const float MODERN_SMOKE_LIFE = 0.9f;
static const float MODERN_SMOKE_RATE = 1.5f;   // x the classic emission (3 was too thick)
static const float MODERN_SMOKE_FADE_NEAR = 10.0f;   // m from the camera: fading out from here
static const float MODERN_SMOKE_FADE_FAR  = 40.0f;   // gone from here

/** A 32x32 white dot whose alpha falls smoothly from the centre to nothing at
 *  the edge; made once, the first time a modern smoke is drawn, and kept. */
static unsigned int softDot()
{
    static GLuint texture = 0;
    if (texture) return texture;
    const int SIZE = 32;
    std::vector<unsigned char> pixels(SIZE * SIZE * 4);
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
        {
            const float dx = (x + 0.5f) / SIZE * 2 - 1, dy = (y + 0.5f) / SIZE * 2 - 1;
            float a = 1.0f - (dx * dx + dy * dy);
            a = a < 0 ? 0 : a * a;
            unsigned char *p = &pixels[(y * SIZE + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = (unsigned char)(a * 255.0f + 0.5f);
        }
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SIZE, SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
    glBindTexture(GL_TEXTURE_2D, previous);
    return texture;
}   // softDot
#endif

Smoke::Smoke(Kart* kart)
        : ParticleSystem(200, 0.0f, true, 0.75f),
        m_kart(kart)
{
#ifdef DEBUG
    setName("smoke");
#endif
    bsphere.setCenter(0, 0, 0);
    bsphere.setRadius(1000.0f);
    dirtyBSphere();

    m_smokepuff = new ssgSimpleState ();
    m_smokepuff->setTexture(material_manager->getMaterial("smoke.rgb")->getState()->getTexture());
    m_smokepuff -> setTranslucent    () ;
    m_smokepuff -> enable            ( GL_TEXTURE_2D ) ;
    m_smokepuff -> setShadeModel     ( GL_SMOOTH ) ;
    m_smokepuff -> disable           ( GL_CULL_FACE ) ;
    m_smokepuff -> enable            ( GL_BLEND ) ;
    m_smokepuff -> disable           ( GL_ALPHA_TEST ) ;
    m_smokepuff -> enable            ( GL_LIGHTING ) ;
    m_smokepuff -> setColourMaterial ( GL_EMISSION ) ;
    m_smokepuff -> setMaterial       ( GL_AMBIENT, 0, 0, 0, 1 ) ;
    m_smokepuff -> setMaterial       ( GL_DIFFUSE, 0, 0, 0, 1 ) ;
    m_smokepuff -> setMaterial       ( GL_SPECULAR, 0, 0, 0, 1 ) ;
    m_smokepuff -> setShininess      (  0 ) ;
    m_smokepuff->ref();

#ifdef XODK
    // The modern smoke is drawn unlit. Lit, with its colour as the emission
    // (m_smokepuff), OpenGL takes the alpha from the material's diffuse (1),
    // not the particles' colour: every particle was drawn opaque, whatever
    // its fade or the density setting. Unlit, the colour is the same (the
    // material's other terms are black) and the alpha is the particle's.
    m_modern_state = new ssgSimpleState ();
    m_modern_state->setTexture(m_smokepuff->getTexture());
    m_modern_state -> setTranslucent    () ;
    m_modern_state -> enable            ( GL_TEXTURE_2D ) ;
    m_modern_state -> setShadeModel     ( GL_SMOOTH ) ;
    m_modern_state -> disable           ( GL_CULL_FACE ) ;
    m_modern_state -> enable            ( GL_BLEND ) ;
    m_modern_state -> disable           ( GL_ALPHA_TEST ) ;
    m_modern_state -> disable           ( GL_LIGHTING ) ;
    m_modern_state -> disable           ( GL_COLOR_MATERIAL ) ;
    m_modern_state->ref();
#endif

    setState(m_smokepuff);

}   // KartParticleSystem

//-----------------------------------------------------------------------------
Smoke::~Smoke()
{
    ssgDeRefDelete(m_smokepuff);
#ifdef XODK
    ssgDeRefDelete(m_modern_state);
#endif
}   // ~Smoke
//-----------------------------------------------------------------------------
void Smoke::update(float t)
{
#ifdef XODK
    if (user_config->getSmokeStyle() == UserConfig::NITRO_MODERN)
    {
        setState(m_modern_state);
        setTextureOverride(softDot());
        setDistanceFade(MODERN_SMOKE_FADE_NEAR, MODERN_SMOKE_FADE_FAR);
        const float rate = getCreationRate();   // the kart sets it each frame
        setCreationRate(rate * MODERN_SMOKE_RATE);
        ParticleSystem::update(t);
        setCreationRate(rate);
        return;
    }
    setState(m_smokepuff);
    setTextureOverride(0);
    setDistanceFade(0, 0);
#endif
    ParticleSystem::update(t);
}   // update

//-----------------------------------------------------------------------------
void Smoke::particle_create(int, Particle *p)
{
#ifdef XODK
    if (user_config->getSmokeStyle() == UserConfig::NITRO_MODERN)
    {
        static int modern_wheel = 2;
        modern_wheel = 5 - modern_wheel;   // the two back wheels in turn, as upstream
        // 0.2 m above the tyre's contact point: a point sprite is drawn at its
        // centre's depth, so one on the road loses its lower half to the road
        // nearer the camera (flat-bottomed, stacked like steps).
        const btVector3 up = m_kart->getTrans().getBasis().getColumn(2);
        const Vec3 xyz(btVector3(m_kart->getVehicle()->getWheelInfo(modern_wheel)
                                 .m_raycastInfo.m_contactPointWS) + up * 0.2f);
        // A seventh of the kart's speed (left behind in a streak), a little
        // spread, rising slowly.
        Vec3 vel(m_kart->getVelocity() * 0.15f);
        vel += Vec3(((rand() % 200) - 100) * 0.003f, ((rand() % 200) - 100) * 0.003f,
                    0.2f + (rand() % 100) * 0.003f);
        sgCopyVec3(p->m_pos, xyz.toFloat());
        sgCopyVec3(p->m_vel, vel.toFloat());
        sgSetVec3(p->m_acc, 0, 0, 0.4f);
        sgSetVec4(p->m_col, 0.75f, 0.75f, 0.75f, 0.0f);
        p->m_size         = 0.25f + (rand() % 15) * 0.01f;
        p->m_time_to_live = MODERN_SMOKE_LIFE * (0.8f + (rand() % 40) * 0.01f);
        p->m_user_data    = (void*)1;   // made modern
        bsphere.setCenter ( xyz.getX(), xyz.getY(), xyz.getZ() ) ;
        return;
    }
    p->m_user_data = NULL;
#endif
    sgSetVec4(p->m_col, 1, 1, 1, 1 ); /* initially white */
    sgSetVec3(p->m_vel, 0, 0, 0 );
    sgSetVec3(p->m_acc, 0, 0, 2.0f ); /* Gravity */
    p->m_size         = 0.5f;
    p->m_time_to_live = 0.4f;

    // Change from left to right wheel and back for each new particle
    static int wheel_number = 2;
    wheel_number            = 5 - wheel_number;
    Vec3 xyz=m_kart->getVehicle()->getWheelInfo(wheel_number).m_raycastInfo.m_contactPointWS;

    sgCopyVec3 (p->m_pos, xyz.toFloat());
    p->m_vel[0] += cos(DEGREE_TO_RAD(rand()%180));
    p->m_vel[1] += sin(DEGREE_TO_RAD(rand()%180));
    p->m_vel[2] += sin(DEGREE_TO_RAD(rand()%100));

    bsphere.setCenter ( xyz.getX(), xyz.getY(), xyz.getZ() ) ;
}   // particle_create

//-----------------------------------------------------------------------------
void Smoke::particle_update(float delta, int,
                            Particle * particle)
{
#ifdef XODK
    if (particle->m_user_data)
    {
        // Age 0 at birth, 1 at the end of a MODERN_SMOKE_LIFE: in over the
        // first 10%, then out; grey lightening as it thins.
        float t = 1.0f - particle->m_time_to_live / MODERN_SMOKE_LIFE;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        const float alpha = t < 0.1f ? t / 0.1f : (1.0f - t) / 0.9f;
        // Display Settings' smoke density: the peak alpha (100 %: opaque, as
        // every particle was drawn while the state was lit).
        particle->m_col[3] = alpha * user_config->getSmokeDensity() * 0.01f;
        const float grey = 0.75f + 0.2f * t;
        particle->m_col[0] = particle->m_col[1] = particle->m_col[2] = grey;
        particle->m_size  += delta * 0.8f;
        return;
    }
#endif
    particle->m_size    -= delta*.2f;
    particle->m_col[3]  -= delta * 2.0f;
}  // particle_update

