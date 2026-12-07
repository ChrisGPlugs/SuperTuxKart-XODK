//  $Id: nitro.cpp 1681 2008-04-09 13:52:48Z hikerstk $
//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2008  Joerg Henrichs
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

#include "graphics/nitro.hpp"

#include "material_manager.hpp"
#include "karts/kart.hpp"
#include "utils/constants.hpp"
#ifdef XODK
#  include "user_config.hpp"
#endif

Nitro::Nitro(Kart* kart)
        : ParticleSystem(200, 0.0f, true, 0.5f),
        m_kart(kart)
{
#ifdef DEBUG
    setName("nitro");
#endif
    bsphere.setCenter(0, 0, 0);
    bsphere.setRadius(1000.0f);
    dirtyBSphere();

    m_nitro_fire = new ssgSimpleState ();
    m_nitro_fire->setTexture(material_manager->getMaterial("nitro-particle.rgb")->getState()->getTexture());
    m_nitro_fire -> setTranslucent    () ;
    m_nitro_fire -> enable            ( GL_TEXTURE_2D ) ;
    m_nitro_fire -> setShadeModel     ( GL_SMOOTH ) ;
    m_nitro_fire -> disable           ( GL_CULL_FACE ) ;
    m_nitro_fire -> enable            ( GL_BLEND ) ;
    m_nitro_fire -> disable           ( GL_ALPHA_TEST ) ;
    m_nitro_fire -> enable            ( GL_LIGHTING ) ;
    m_nitro_fire -> setColourMaterial ( GL_EMISSION ) ;
    m_nitro_fire -> setMaterial       ( GL_AMBIENT, 0, 0, 0, 1 ) ;
    m_nitro_fire -> setMaterial       ( GL_DIFFUSE, 0, 0, 0, 1 ) ;
    m_nitro_fire -> setMaterial       ( GL_SPECULAR, 0, 0, 0, 1 ) ;
    m_nitro_fire -> setShininess      (  0 ) ;
    m_nitro_fire->ref();

#ifdef XODK
    // The nitro fade (Display Settings): lit, with its colour as the emission
    // (m_nitro_fire), OpenGL takes the alpha from the material's diffuse (1),
    // not the particles' colour, so they never fade (upstream's look). Unlit,
    // the colour is the same and each particle's alpha counts: upstream's
    // fade out (classic) or the modern flame's.
    m_nitro_unlit = new ssgSimpleState ();
    m_nitro_unlit->setTexture(m_nitro_fire->getTexture());
    m_nitro_unlit -> setTranslucent    () ;
    m_nitro_unlit -> enable            ( GL_TEXTURE_2D ) ;
    m_nitro_unlit -> setShadeModel     ( GL_SMOOTH ) ;
    m_nitro_unlit -> disable           ( GL_CULL_FACE ) ;
    m_nitro_unlit -> enable            ( GL_BLEND ) ;
    m_nitro_unlit -> disable           ( GL_ALPHA_TEST ) ;
    m_nitro_unlit -> disable           ( GL_LIGHTING ) ;
    m_nitro_unlit -> disable           ( GL_COLOR_MATERIAL ) ;
    m_nitro_unlit->ref();
#endif

    setState(m_nitro_fire);

}   // KartParticleSystem

//-----------------------------------------------------------------------------
Nitro::~Nitro()
{
    ssgDeRefDelete(m_nitro_fire);
#ifdef XODK
    ssgDeRefDelete(m_nitro_unlit);
#endif
}   // ~Nitro

//-----------------------------------------------------------------------------
void Nitro::update(float t)
{
#ifdef XODK
    setAdditive(user_config->getNitroStyle() == UserConfig::NITRO_MODERN);
    setState(user_config->getNitroFade() ? m_nitro_unlit : m_nitro_fire);
#endif
    ParticleSystem::update(t);
}   // update

#ifdef XODK
// The modern nitro (Display Settings, PORT_NOTES.md): a jet from the back of
// the kart that glows (drawn adding light), its particles white-hot at birth,
// then cyan, blue and violet as they fade. Looks only: the boost is the same.
// (Toned down at the user's request: pale cyan at birth, not white, and 0.65
// opaque at most, not 0.9.)
static const float MODERN_LIFE = 0.45f;

static void modernCreate(Kart *kart, Particle *p)
{
    const btMatrix3x3 &basis = kart->getTrans().getBasis();
    const btVector3 forward = basis.getColumn(1);   // STK's karts face +Y
    const btVector3 up      = basis.getColumn(2);
    const Vec3 xyz(btVector3(kart->getXYZ()) - forward * (kart->getKartLength() * 0.5f) + up * 0.25f);
    // The kart's own speed less a jet of 6 m/s backwards, a little spread:
    // the particles trail behind it about 3 m.
    Vec3 vel(kart->getVelocity() - forward * 6.0f);
    vel += Vec3(((rand() % 200) - 100) * 0.006f, ((rand() % 200) - 100) * 0.006f,
                ((rand() % 100)) * 0.006f);
    sgCopyVec3(p->m_pos, xyz.toFloat());
    sgCopyVec3(p->m_vel, vel.toFloat());
    sgSetVec3(p->m_acc, 0, 0, 0.5f);
    sgSetVec4(p->m_col, 0.6f, 0.95f, 1.0f, 0.65f);
    p->m_size         = 0.5f;
    p->m_time_to_live = MODERN_LIFE * (0.8f + (rand() % 40) * 0.01f);
    p->m_user_data    = (void*)1;   // made modern: keeps its colours if the setting changes
}   // modernCreate

static void modernUpdate(float delta, Particle *p)
{
    // Age 0 at birth, 1 at the end of a MODERN_LIFE.
    float t = 1.0f - p->m_time_to_live / MODERN_LIFE;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    // pale cyan -> cyan -> blue -> violet
    static const float RAMP[4][3] = { {0.6f, 0.95f, 1.0f}, {0.3f, 0.8f, 1.0f},
                                      {0.2f, 0.4f, 1.0f}, {0.55f, 0.2f, 0.9f} };
    const float x = t * 3.0f;
    const int   i = x >= 3.0f ? 2 : (int)x;
    const float f = x - i;
    for (int c = 0; c < 3; c++)
        p->m_col[c] = RAMP[i][c] + (RAMP[i + 1][c] - RAMP[i][c]) * f;
    p->m_col[3] = 0.65f * (1.0f - t);
    p->m_size  += delta * 1.2f;   // the flame widens as it goes
}   // modernUpdate
#endif

//-----------------------------------------------------------------------------
void Nitro::particle_create(int, Particle *p)
{
#ifdef XODK
    if (user_config->getNitroStyle() == UserConfig::NITRO_MODERN)
    {
        modernCreate(m_kart, p);
        return;
    }
    p->m_user_data = NULL;
#endif
    sgSetVec4(p->m_col, 1, 1, 1, 1 ); /* initially white */
    sgSetVec3(p->m_vel, 0, 0, 0 );
    sgSetVec3(p->m_acc, 0, 0, 2.0f ); /* Gravity */
    p->m_size         = 1.0f;
    p->m_time_to_live = 0.8f;

    Vec3 xyz       = m_kart->getXYZ();
    const Vec3 vel = -m_kart->getVelocity()*0.2f;
    sgCopyVec3(p->m_vel, vel.toFloat());
    sgCopyVec3(p->m_pos, xyz.toFloat());
    p->m_vel[0] += 2*cos(DEGREE_TO_RAD(rand()% 180));
    p->m_vel[1] += 2*sin(DEGREE_TO_RAD(rand()% 180));
    p->m_vel[2] = 0;
}   // particle_create

//-----------------------------------------------------------------------------
void Nitro::particle_update(float delta, int,
                            Particle * particle)
{
#ifdef XODK
    if (particle->m_user_data)
    {
        modernUpdate(delta, particle);
        return;
    }
#endif
    particle->m_size    -= delta*.2f;
    particle->m_col[3]  -= delta * 2.0f;
}  // particle_update


