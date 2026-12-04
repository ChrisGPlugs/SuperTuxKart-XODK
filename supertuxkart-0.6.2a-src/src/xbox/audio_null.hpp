// SuperTuxKart for XODK: sound effects and music that play nothing.
//
// The Phase 1 build has no audio backend: STK's OpenAL and libvorbis code (sfx_openal.cpp, music_ogg.cpp) is not
// built, SoundManager reports itself not initialised (so STK loads no sounds), and these stand in for the objects STK
// still makes. PORT_NOTES.md has the plan for the real backend.

#ifndef HEADER_XODK_AUDIO_NULL_HPP
#define HEADER_XODK_AUDIO_NULL_HPP

#include "audio/music.hpp"
#include "audio/sfx_base.hpp"

class SFXNull : public SFXBase
{
public:
    void position(const Vec3 &) {}
    void loop() {}
    void play() {}
    void stop() {}
    void pause() {}
    void resume() {}
    void speed(float) {}
    SFXManager::SFXStatus getStatus() { return SFXManager::SFX_STOPED; }
};

class MusicNull : public Music
{
public:
    bool load(const std::string &) { return true; }
    bool playMusic() { return true; }
    bool stopMusic() { return true; }
    bool pauseMusic() { return true; }
    bool resumeMusic() { return true; }
    void volumeMusic(float) {}
    void updateFading(float) {}
    void updateFaster(float, float) {}
    void update() {}
};

#endif
