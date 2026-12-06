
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

// The modern skid smoke (Display Settings, PORT_NOTES.md): puffs left behind
// the wheel that rise, grow as they drift and fade in then out; drawn over
// what is behind them as before (smoke does not glow). Looks only.
static const float MODERN_SMOKE_LIFE = 0.7f;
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

    setState(m_smokepuff);

}   // KartParticleSystem

//-----------------------------------------------------------------------------
Smoke::~Smoke()
{
    ssgDeRefDelete(m_smokepuff);
}   // ~Smoke
//-----------------------------------------------------------------------------
void Smoke::update(float t)
{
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
        const Vec3 xyz = m_kart->getVehicle()->getWheelInfo(modern_wheel)
                                .m_raycastInfo.m_contactPointWS;
        // A third of the kart's speed (left behind), a little spread, rising.
        Vec3 vel(m_kart->getVelocity() * 0.3f);
        vel += Vec3(((rand() % 200) - 100) * 0.008f, ((rand() % 200) - 100) * 0.008f,
                    0.4f + (rand() % 100) * 0.006f);
        sgCopyVec3(p->m_pos, xyz.toFloat());
        sgCopyVec3(p->m_vel, vel.toFloat());
        sgSetVec3(p->m_acc, 0, 0, 0.6f);
        sgSetVec4(p->m_col, 0.85f, 0.85f, 0.85f, 0.0f);
        p->m_size         = 0.35f + (rand() % 30) * 0.01f;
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
        // first 15%, then out; grey lightening a little as it thins.
        float t = 1.0f - particle->m_time_to_live / MODERN_SMOKE_LIFE;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        const float alpha = t < 0.15f ? t / 0.15f : (1.0f - t) / 0.85f;
        particle->m_col[3] = 0.55f * alpha;
        const float grey = 0.8f + 0.15f * t;
        particle->m_col[0] = particle->m_col[1] = particle->m_col[2] = grey;
        particle->m_size  += delta * 1.1f;
        return;
    }
#endif
    particle->m_size    -= delta*.2f;
    particle->m_col[3]  -= delta * 2.0f;
}  // particle_update

