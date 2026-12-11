// SuperTuxKart for XODK: STK's sound effect (SFXBase) and music (Music) interfaces on SDL_mixer (audio_mixer.hpp), in
// place of OpenAL (sfx_openal.cpp) and libvorbis (music_ogg.cpp). They keep those files' behaviour: the same calls,
// the same pitch range, OpenAL's distance model with each sound's roll-off. PORT_NOTES.md, audio.

#ifndef HEADER_XODK_AUDIO_STK_HPP
#define HEADER_XODK_AUDIO_STK_HPP

#include <string>

#include "audio/music.hpp"
#include "audio/sfx_base.hpp"
#include "xbox/audio_mixer.hpp"

class SFXMixer : public SFXBase
{
public:
    /** A kart's engine: the Sound menu's engine level sets its volume (XboxAudio::setEngine). */
    void setEngine() { XboxAudio::setEngine(m_voice); }
    /** Fades the sound out over the given seconds (a kart's engine after the finish), or back to full. */
    void fadeOut(float seconds) { XboxAudio::fadeOut(m_voice, seconds); }
    void clearFade()            { XboxAudio::clearFade(m_voice); }
private:
    XboxAudio::Voice *m_voice;
    XboxAudio::Sound *m_sound;
    bool              m_positional;
public:
             SFXMixer(XboxAudio::Sound *sound, bool positional, float rolloff, float gain);
    virtual ~SFXMixer();
    virtual void position(const Vec3 &position);
    virtual void loop();
    virtual void play();
    virtual void stop();
    virtual void pause();
    virtual void resume();
    virtual void speed(float factor);
    virtual SFXManager::SFXStatus getStatus();
};

class MusicMixer : public Music
{
    XboxAudio::Voice *m_voice;
    std::string       m_filename;
    int               m_logged_status = -2;   // the status last logged (update)
public:
             MusicMixer();
    virtual ~MusicMixer();
    virtual bool load(const std::string &filename);
    virtual bool playMusic();
    virtual bool stopMusic();
    virtual bool pauseMusic();
    virtual bool resumeMusic();
    virtual void volumeMusic(float gain);
    virtual void updateFading(float percent);
    virtual void updateFaster(float percent, float max_pitch);
    virtual void update();
};

#endif
