//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2004 SuperTuxKart-Team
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

#define _WINSOCKAPI_
#include <plib/ssg.h>
#ifdef XODK
#include "xbox/xbox_platform.hpp"
#endif
#include "material_manager.hpp"
#include "material.hpp"
#include "camera.hpp"
#include "modes/world.hpp"
#include "tracks/track.hpp"
#include "user_config.hpp"

#include "btBulletDynamicsCommon.h"
#ifdef HAVE_GLUT
#  ifdef __APPLE__
#    include <GLUT/glut.h>
#  else
#    include <GL/glut.h>
#  endif
#endif

#include "scene.hpp"
#include "karts/kart.hpp"
#include "race_manager.hpp"

#ifdef XODK
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// Test builds (STK_ARGS=...,--xodk-draw-census): every 30 s of race, the frame of that window with the most draws,
// its leaves counted by owner (the track, a kart, anything else: items, effects, the sky) and by texture, opaque and
// translucent. To see where a track's draws come from (PORT_NOTES.md, Phase 4: xr591's draws).
namespace
{
    std::vector<std::pair<ssgLeaf*, int>> g_census_frame;   // this frame's leaves (translucent or not)
    // The window's frame with the most draws, summarised while its leaves exist (some, as smoke, are gone later).
    std::map<std::string, int> g_census_owners, g_census_textures;
    unsigned g_census_worst = 0;
    float g_census_window = 0, g_census_worst_time = 0, g_census_race_time = 0;
    unsigned g_census_frames = 0;
    unsigned long long g_census_draws = 0;

    void censusLeaf(ssgLeaf *leaf, int translucent) { g_census_frame.push_back(std::make_pair(leaf, translucent)); }

    void ownersOf(ssgEntity *e, const std::string &owner, std::map<ssgLeaf*, std::string> &owners)
    {
        if (e->isAKindOf(ssgTypeLeaf()))
        {
            if (!owners.count((ssgLeaf*)e)) owners[(ssgLeaf*)e] = owner;
            return;
        }
        if (!e->isAKindOf(ssgTypeBranch())) return;
        for (int k = 0; k < ((ssgBranch*)e)->getNumKids(); k++) ownersOf(((ssgBranch*)e)->getKid(k), owner, owners);
    }

    std::string textureOf(ssgLeaf *leaf)
    {
        ssgState *state = leaf->getState();
        char what[96];
        if (!state || !state->isAKindOf(ssgTypeSimpleState()))
        {
            snprintf(what, sizeof(what), "(no simple state; %s, %d triangles)", leaf->getTypeName(),
                     leaf->getNumTriangles());
            return what;
        }
        ssgTexture *texture = ((ssgSimpleState*)state)->getTexture();
        const char *name = texture ? texture->getFilename() : NULL;
        if (!name || !*name)
        {
            snprintf(what, sizeof(what), "(no texture; %s, %d triangles)", leaf->getTypeName(), leaf->getNumTriangles());
            return what;
        }
        const char *slash = strrchr(name, '/');
        return slash ? slash + 1 : name;
    }

    /** Summarises this frame's leaves by owner and texture (it has the most draws of the window so far). */
    void censusSummarise(ssgRoot *scene)
    {
        // Owners: the karts' transforms, the largest other entry (the track), and the rest by their top-level entry.
        std::map<ssgLeaf*, std::string> owners;
        for (unsigned i = 0; i < race_manager->getNumKarts(); i++)
            ownersOf(RaceManager::getKart(i)->getModelTransform(), "kart", owners);
        int track = -1, most = -1;
        for (int k = 0; k < scene->getNumKids(); k++)
        {
            std::map<ssgLeaf*, std::string> leaves;
            ownersOf(scene->getKid(k), "", leaves);
            if ((int)leaves.size() > most) { most = (int)leaves.size(); track = k; }
        }
        if (track >= 0) ownersOf(scene->getKid(track), "track", owners);
        for (int k = 0; k < scene->getNumKids(); k++)
        {
            ssgEntity *e = scene->getKid(k);
            ownersOf(e, std::string("other:") + e->getTypeName() + (e->getName() ? std::string("'") + e->getName() + "'" : ""),
                     owners);
        }
        g_census_owners.clear();
        g_census_textures.clear();
        for (auto &d : g_census_frame)
        {
            std::string owner = owners.count(d.first) ? owners[d.first] : "other:(not in the scene graph)";
            std::string kind = owner.compare(0, 6, "other:") == 0 ? "other" : owner;
            g_census_owners[kind + (d.second ? " translucent" : " opaque")]++;
            g_census_textures[owner + " " + (d.second ? "T " : "O ") + textureOf(d.first)]++;
        }
        g_census_worst = (unsigned)g_census_frame.size();
        g_census_worst_time = g_census_race_time;
    }

    void censusReport()
    {
        printf("STK: draw census: %.0f s window: average %.0f draws a frame; most %u at %.1f s:",
               g_census_window, g_census_frames ? (double)g_census_draws / g_census_frames : 0.0,
               g_census_worst, g_census_worst_time);
        for (auto &o : g_census_owners) printf(" %s %d,", o.first.c_str(), o.second);
        printf("\n");
        std::vector<std::pair<int, std::string>> textures;
        for (auto &t : g_census_textures) textures.push_back(std::make_pair(t.second, t.first));
        std::sort(textures.rbegin(), textures.rend());
        for (size_t i = 0; i < textures.size() && i < 30; i++)
            printf("STK: draw census:   %4d  %s\n", textures[i].first, textures[i].second.c_str());
    }

    void censusFrame(ssgRoot *scene, float dt)
    {
        static int on = -1;
        if (on < 0)
        {
            on = XboxPlatform::testFlag("draw-census") ? 1 : 0;
            if (on) ssgXodkLeafDrawn = censusLeaf;
        }
        if (!on) return;
        World *world = RaceManager::getWorld();
        if (world && world->isRacePhase())
        {
            g_census_race_time += dt;
            g_census_window += dt;
            g_census_frames++;
            g_census_draws += g_census_frame.size();
            if (g_census_frame.size() > g_census_worst) censusSummarise(scene);
            if (g_census_window >= 30.0f)
            {
                censusReport();
                g_census_worst = 0;
                g_census_window = 0;
                g_census_frames = 0;
                g_census_draws = 0;
            }
        }
        g_census_frame.clear();
    }
}
#endif

Scene *scene = 0;

Scene::Scene() : m_scenegraph(new ssgRoot)
{
}

//-----------------------------------------------------------------------------
Scene::~Scene ()
{
    delete m_scenegraph;
}

//-----------------------------------------------------------------------------
void Scene::clear ()
{
    if(m_scenegraph != 0)
    {
        m_scenegraph->removeAllKids();
    }

    for (Cameras::iterator i = m_cameras.begin(); i != m_cameras.end(); ++i)
        delete *i;

    m_cameras.clear();
}

//-----------------------------------------------------------------------------

Camera *Scene::createCamera(int playerId, const Kart* kart)
{
  Camera *cam = new Camera(playerId, kart);

  m_cameras.push_back(cam);

  return cam;
}

//-----------------------------------------------------------------------------
void Scene::add(ssgEntity *kid)
{
    m_scenegraph->addKid( kid );
}

//-----------------------------------------------------------------------------
void Scene::remove(ssgEntity *kid)
{
    m_scenegraph->removeKid( kid );
}

//-----------------------------------------------------------------------------
void Scene::reset()
{
    /** Note: the cameras are reset in player_kart. This is necessary since
     *  the camera needs the correct starting position and rotation of the
     *  kart (to avoid that the camera jumps in the first frame).    */
}   // reset

//-----------------------------------------------------------------------------
void Scene::draw(float dt)
{
    glEnable ( GL_DEPTH_TEST ) ;

    const Track* TRACK = RaceManager::getTrack();

    ssgGetLight ( 0 ) -> setPosition ( TRACK->getSunPos() ) ;
    ssgGetLight ( 0 ) -> setColour ( GL_AMBIENT , TRACK->getAmbientCol()  ) ;
    ssgGetLight ( 0 ) -> setColour ( GL_DIFFUSE , TRACK->getDiffuseCol() ) ;
    ssgGetLight ( 0 ) -> setColour ( GL_SPECULAR, TRACK->getSpecularCol() ) ;

    if (TRACK->useFog())
    {
        glEnable ( GL_FOG ) ;

        glFogf ( GL_FOG_DENSITY, TRACK->getFogDensity() ) ;
        glFogfv( GL_FOG_COLOR  , TRACK->getFogColor() ) ;
        glFogf ( GL_FOG_START  , TRACK->getFogStart() ) ;
        glFogf ( GL_FOG_END    , TRACK->getFogEnd() ) ;
        glFogi ( GL_FOG_MODE   , GL_EXP2   ) ;
        glHint ( GL_FOG_HINT   , GL_NICEST ) ;

        /* Clear the screen */
        glClearColor (TRACK->getFogColor()[0],
                      TRACK->getFogColor()[1],
                      TRACK->getFogColor()[2],
                      TRACK->getFogColor()[3]);
    }
    else
    {
        /* Clear the screen */
        glClearColor (TRACK->getSkyColor()[0],
                      TRACK->getSkyColor()[1],
                      TRACK->getSkyColor()[2],
                      TRACK->getSkyColor()[3]);
    }

    glClear      ( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT ) ;

#ifdef XODK
    // Test builds (STK_ARGS=...,--xodk-dump-scene): 5 s into the race, the scene graph's top-level entries with their
    // leaves and triangles, to see what the draws are.
    static float dump_time = 0;
    if(XboxPlatform::testFlag("dump-scene") && dump_time >= 0 && (dump_time += dt) > 5.0f)
    {
        dump_time = -1;
        struct Count { static void leaves(ssgEntity *e, int *l, int *t)
        {
            if(e->isAKindOf(ssgTypeLeaf())) { (*l)++; *t += ((ssgLeaf*)e)->getNumTriangles(); return; }
            if(!e->isAKindOf(ssgTypeBranch())) return;
            for(int k=0; k<((ssgBranch*)e)->getNumKids(); k++) leaves(((ssgBranch*)e)->getKid(k), l, t);
        } };
        for(int k=0; k<m_scenegraph->getNumKids(); k++)
        {
            ssgEntity *e = m_scenegraph->getKid(k);
            int l = 0, t = 0;
            Count::leaves(e, &l, &t);
            printf("STK: scene %d: %s '%s', %d leaves, %d triangles\n", k, e->getTypeName(),
                   e->getName() ? e->getName() : "", l, t);
        }
    }
#endif
#ifdef XODK
    // Test builds (STK_ARGS=...,--xodk-follow-ai): the first camera follows the first computer-driven kart, so a test
    // race shows the track as a racing kart sees it (the player's kart stands at the start).
    if (XboxPlatform::testFlag("follow-ai") && !m_cameras.empty() && RaceManager::getWorld())
    {
        for (unsigned int k = 0; k < race_manager->getNumKarts(); k++)
        {
            if (!RaceManager::getKart(k)->isPlayerKart())
            {
                m_cameras[0]->setKart(RaceManager::getKart(k));
                break;
            }
        }
    }
#endif
    for (Cameras::iterator i = m_cameras.begin(); i != m_cameras.end(); ++i)
    {
        (*i)->update(dt);
        (*i)->apply ();

        if(!user_config->m_bullet_debug)
        {
            // Use this for faster profiling by disabling drawing the scene graph
            //if(!user_config->m_profile)ssgCullAndDraw ( m_scenegraph );
            ssgCullAndDraw ( m_scenegraph );
        }
#ifdef HAVE_GLUT
        else
        {
            // Use bullets debug drawer
            GLfloat light_ambient[] = { 0.0, 0.0, 0.0, 1.0 };
            GLfloat light_diffuse[] = { 1.0, 1.0, 1.0, 1.0 };
            GLfloat light_specular[] = { 1.0, 1.0, 1.0, 1.0 };
            /*	light_position is NOT default value	*/
            GLfloat light_position0[] = { 1.0, 1.0, 1.0, 0.0 };
            GLfloat light_position1[] = { -1.0, -1.0, -1.0, 0.0 };
            
            glLightfv(GL_LIGHT0, GL_AMBIENT, light_ambient);
            glLightfv(GL_LIGHT0, GL_DIFFUSE, light_diffuse);
            glLightfv(GL_LIGHT0, GL_SPECULAR, light_specular);
            glLightfv(GL_LIGHT0, GL_POSITION, light_position0);
            
            glLightfv(GL_LIGHT1, GL_AMBIENT, light_ambient);
            glLightfv(GL_LIGHT1, GL_DIFFUSE, light_diffuse);
            glLightfv(GL_LIGHT1, GL_SPECULAR, light_specular);
            glLightfv(GL_LIGHT1, GL_POSITION, light_position1);
            
            glEnable(GL_LIGHTING);
            glEnable(GL_LIGHT0);
            glEnable(GL_LIGHT1);
            
            glShadeModel(GL_SMOOTH);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            
            glClearColor(0.8,0.8,0.8,0);
            
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            float f=2.0f;
            glFrustum(-f, f, -f, f, 1.0, 1000.0);
            
            Vec3 xyz = RaceManager::getKart(race_manager->getNumKarts()-1)->getXYZ();
            gluLookAt(xyz.getX(), xyz.getY()-5.f, xyz.getZ()+4,
                      xyz.getX(), xyz.getY(),     xyz.getZ(),
                      0.0f, 0.0f, 1.0f);
            glMatrixMode(GL_MODELVIEW);
            
            for (unsigned int i = 0 ; i < race_manager->getNumKarts(); ++i)
            {
                Kart *kart=RaceManager::getKart((int)i);
                if(!kart->isEliminated()) kart->draw();
            }
            RaceManager::getWorld()->getPhysics()->draw();
        }   //  bullet_debug
#endif
    }   // for cameras
#ifdef XODK
    glDisable ( GL_SCISSOR_TEST ) ;   // set by Camera::apply for split screen
#endif

    if (TRACK->useFog())
    {
        glDisable ( GL_FOG ) ;
    }

    glViewport ( 0, 0, user_config->m_width, user_config->m_height ) ;
#ifdef XODK
    censusFrame(m_scenegraph, dt);
#endif
}

