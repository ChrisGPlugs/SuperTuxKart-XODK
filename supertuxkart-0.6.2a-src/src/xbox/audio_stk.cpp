// SuperTuxKart for XODK: SFXBase and Music on SDL_mixer (audio_stk.hpp).

#include "xbox/audio_stk.hpp"

#include "audio/sfx_manager.hpp"
#include "xbox/xbox_platform.hpp"

#include <cstdio>

// ---------------------------------------------------------------------------- sound effects (as sfx_openal.cpp)
SFXMixer::SFXMixer(XboxAudio::Sound *sound, bool positional, float rolloff, float gain)
{
    m_sound = sound;
    m_voice      = XboxAudio::newVoice(sound);
    m_positional = positional;
    XboxAudio::setGain(m_voice, gain);
    // A sound that is not positional plays at the listener (OpenAL: AL_SOURCE_RELATIVE at 0, 0, 0).
    if (positional) XboxAudio::setPositional(m_voice, rolloff);
}   // SFXMixer

SFXMixer::~SFXMixer()
{
    XboxAudio::deleteVoice(m_voice);
}   // ~SFXMixer

void SFXMixer::speed(float factor)
{
    if (!sfx_manager->sfxAllowed()) return;
    // OpenAL only accepts pitches in the range of 0.5 to 2.0.
    if (factor > 2.0f) factor = 2.0f;
    if (factor < 0.5f) factor = 0.5f;
    XboxAudio::setPitch(m_voice, factor);
}   // speed

void SFXMixer::loop()
{
    XboxAudio::setLooping(m_voice, true);
}   // loop

void SFXMixer::stop()
{
    if (!sfx_manager->sfxAllowed()) return;
    XboxAudio::stop(m_voice);
}   // stop

void SFXMixer::pause()
{
    XboxAudio::pause(m_voice);
}   // pause

void SFXMixer::resume()
{
    if (!sfx_manager->sfxAllowed()) return;
    XboxAudio::resume(m_voice);
}   // resume

void SFXMixer::play()
{
    if (!sfx_manager->sfxAllowed()) return;
    // Test builds (STK_ARGS=--xodk-log-sounds): each sound effect started.
    if (XboxPlatform::testFlag("log-sounds")) printf("STK: sound %p play\n", (void*)m_sound);
    XboxAudio::play(m_voice);
}   // play

void SFXMixer::position(const Vec3 &position)
{
    if (!sfx_manager->sfxAllowed() || !m_positional) return;
    XboxAudio::setPosition(m_voice, position.getX(), position.getY(), position.getZ());
}   // position

SFXManager::SFXStatus SFXMixer::getStatus()
{
    if (!sfx_manager->sfxAllowed() || !m_voice) return SFXManager::SFX_UNKNOWN;
    switch (XboxAudio::status(m_voice))
    {
    case XboxAudio::STATUS_INITIAL: return SFXManager::SFX_INITIAL;
    case XboxAudio::STATUS_PLAYING: return SFXManager::SFX_PLAYING;
    case XboxAudio::STATUS_PAUSED:  return SFXManager::SFX_PAUSED;
    default:                        return SFXManager::SFX_STOPED;
    }
}   // getStatus

// ---------------------------------------------------------------------------- music (as music_ogg.cpp)
MusicMixer::MusicMixer() : m_voice(NULL)
{
}   // MusicMixer

MusicMixer::~MusicMixer()
{
    stopMusic();
}   // ~MusicMixer

bool MusicMixer::load(const std::string &filename)
{
    stopMusic();
    m_filename = filename;
    if (m_filename == "") return false;
    m_voice = XboxAudio::newMusicVoice(filename.c_str());
    if (!m_voice)
    {
        printf("Loading Music: %s failed\n", m_filename.c_str());
        m_filename = "";
        return false;
    }
    printf("STK: music %s\n", filename.c_str());
    // The music loops: music_ogg.cpp seeks back to the start at the end of the file.
    XboxAudio::setLooping(m_voice, true);
    return true;
}   // load

bool MusicMixer::playMusic()
{
    if (!m_voice) return false;
    if (XboxAudio::status(m_voice) == XboxAudio::STATUS_PLAYING) return true;
    XboxAudio::play(m_voice);
    return true;
}   // playMusic

bool MusicMixer::stopMusic()
{
    // As music_ogg.cpp: stopping releases the stream.
    XboxAudio::deleteVoice(m_voice);
    m_voice = NULL;
    m_filename = "";
    return true;
}   // stopMusic

bool MusicMixer::pauseMusic()
{
    XboxAudio::pause(m_voice);
    return true;
}   // pauseMusic

bool MusicMixer::resumeMusic()
{
    XboxAudio::resume(m_voice);
    return true;
}   // resumeMusic

void MusicMixer::volumeMusic(float gain)
{
    XboxAudio::setGain(m_voice, gain);
}   // volumeMusic

void MusicMixer::updateFading(float percent)
{
    XboxAudio::setGain(m_voice, percent);
}   // updateFading

void MusicMixer::updateFaster(float percent, float max_pitch)
{
    XboxAudio::setPitch(m_voice, 1 + max_pitch * percent);
}   // updateFaster

void MusicMixer::update()
{
    // SDL_mixer streams and loops on its own; music_ogg.cpp refilled OpenAL's buffers here. The log notes when the
    // music stops or pauses on its own account, as the user heard it stop once on the console.
    const int status = m_voice ? (int)XboxAudio::status(m_voice) : -1;
    if (status != m_logged_status)
    {
        static const char *const NAMES[] = {"initial", "playing", "paused", "stopped"};
        printf("STK: music %s: %s\n", m_filename.c_str(), status >= 0 && status < 4 ? NAMES[status] : "none");
        m_logged_status = status;
    }
}   // update
