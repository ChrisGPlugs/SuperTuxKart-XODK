// SuperTuxKart for XODK: sound effects and music on SDL_mixer 3 (which XODK plays through the APU).
//
// This header has no SDL types, so STK's files (built against the SDL 1.2 layer in xbox/compat) can use it; only
// audio_mixer.cpp includes SDL3. sfx_mixer.hpp and music_mixer.hpp implement STK's SFXBase and Music on it, in place
// of OpenAL (sfx_openal.cpp) and libvorbis (music_ogg.cpp). PORT_NOTES.md, audio.

#ifndef HEADER_XODK_AUDIO_MIXER_HPP
#define HEADER_XODK_AUDIO_MIXER_HPP

namespace XboxAudio
{
    struct Sound;   // a sound file, kept in memory as it is on disc (WAV)
    struct Voice;   // one playing instance (an SDL_mixer track)

    enum Status { STATUS_INITIAL, STATUS_PLAYING, STATUS_PAUSED, STATUS_STOPPED };

    /** Starts SDL's audio and the mixer. False (with a message) when there is no sound. */
    bool start();
    void stop();

    Sound *loadSound(const char *path);
    void   freeSound(Sound *sound);

    /** A voice for a sound effect (sound != 0) or for a music file streamed from disc (path != 0). */
    Voice *newVoice(Sound *sound);
    Voice *newMusicVoice(const char *path);
    void   deleteVoice(Voice *voice);

    void   play(Voice *voice);                  // from the start, looping if setLooping(true)
    void   setLooping(Voice *voice, bool loop);
    void   stop(Voice *voice);
    void   pause(Voice *voice);
    void   resume(Voice *voice);                // a paused voice goes on, a stopped one starts again
    Status status(Voice *voice);
    void   setGain(Voice *voice, float gain);
    /** The music's level against the effects (0-1; the Sound menu's music volume / 10), for every music voice. */
    void   setMusicLevel(float level);
    /** The effects' level (the Sound menu's effects volume / 10) and the engines' (engine level / 10, a proportion
     *  of the effects' level), for every voice. */
    void   setEffectsLevel(float level);
    void   setEngineLevel(float level);
    /** A kart engine's voice: played at the effects' level x the engine level, its own gain set aside. */
    void   setEngine(Voice *voice);
    void   setPitch(Voice *voice, float ratio); // speed and pitch together, as OpenAL's AL_PITCH

    /** Fades: update moves them on, every frame (menus and results screen too). A voice fades out to silence over
     *  the given seconds (a kart's engine after its finish) until clearFade. The engines are silent while a race
     *  loads (silenceEngines) and come in at its start (fadeInEngines). Music and other effects are left alone. */
    void   fadeOut(Voice *voice, float seconds);
    void   clearFade(Voice *voice);
    void   silenceEngines();
    void   fadeInEngines(float seconds);
    void   update(float dt);

    /** A positional voice: its position in the world and OpenAL's roll-off factor (inverse distance, clamped,
     *  reference distance 1). The mixer gets the position relative to the listener. */
    void   setPositional(Voice *voice, float rolloff);
    void   setPosition(Voice *voice, float x, float y, float z);
    /** The listener (the camera): position and forward direction, Z up as in STK. */
    void   setListener(float x, float y, float z, float front_x, float front_y, float front_z);
    /** Split-screen: the number of players' listeners (1: setListener's alone), and each player's camera. A
     *  positional sound is then heard from the nearest player, by its distance alone (no pan). */
    void   setNumListeners(int count);
    void   setPlayerListener(int index, float x, float y, float z);

    /** Test builds: the loudest sample of the final mix since the last call (0 to 1), from SDL_mixer's post-mix
     *  callback, which the first call installs. */
    float  takePeakLevel();
}

#endif
