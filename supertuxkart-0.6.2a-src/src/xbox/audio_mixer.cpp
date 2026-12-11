// SuperTuxKart for XODK: sound effects and music on SDL_mixer 3 (audio_mixer.hpp).

#include "xbox/audio_mixer.hpp"
#include "xbox/frame_profile.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_mixer.h>

#include <cmath>
#include <cstdio>
#include <atomic>
#include <set>

namespace XboxAudio
{

struct Sound
{
    MIX_Audio *audio;
};

struct Voice
{
    MIX_Track *track;     // made on the first play (most of STK's sound objects never play)
    MIX_Audio *audio;
    float      gain;
    float      pitch;
    bool       music;
    bool       engine;    // a kart's engine: the Sound menu's engine level instead of the effect's own gain
    float      fade;      // 1, or falling to 0 while it fades out (fadeOut; update moves it)
    float      fade_rate; // how much fade falls a second (0: not fading)
    bool       looping;
    bool       started;
    bool       positional;
    float      rolloff;
    float      position[3];
};

namespace
{
    // The music's level against the sound effects, from the Sound menu's music volume (0-10: 0 to 1, linear gain);
    // 5, half (-6 dB), unless changed. Upstream plays both at full gain; on the console the user found the music
    // much louder than the effects (PORT_NOTES.md, the music's level).
    float g_music_level = 0.6f;
    // The effects' level (the Sound menu's effects volume / 10, 0.9 by default) and the engines' level against it
    // (engine level / 10, 0.9 by default; it replaces sfx.config's 0.4 for the two engine sounds).
    float g_effects_level = 0.9f;
    float g_engine_level  = 0.9f;
    // The engines at a race's start (silenceEngines, fadeInEngines): 0 while it loads, rising to 1 as it starts.
    float g_engines_in      = 1.0f;
    float g_engines_in_rate = 0.0f;
    std::set<Voice*> g_voices;  // every voice, for a level change while they play

    /** A fade's progress (0-1) as a gain: squared, an even rise or fall to the ear. */
    float fadeGain(float progress) { return progress * progress; }

    /** What the Sound menu's levels make of a voice's own gain. */
    float levelOf(const Voice *voice)
    {
        if (voice->music) return g_music_level;
        if (voice->engine)
            return g_effects_level * g_engine_level * fadeGain(g_engines_in) * fadeGain(voice->fade);
        return g_effects_level * fadeGain(voice->fade);
    }

    void applyGain(Voice *voice)
    {
        if (voice->track) MIX_SetTrackGain(voice->track, voice->gain * levelOf(voice));
    }

    MIX_Mixer       *g_mixer = NULL;
    std::set<Voice*> g_positional;
    float            g_listener[3]  = {0, 0, 0};
    float            g_front[3]     = {0, 1, 0};
    // Split-screen: a listener per player (their camera), and a sound is heard from the nearest of them,
    // without panning (one set of speakers serves every player). 1: the single listener above.
    const int        MAX_LISTENERS = 4;
    int              g_num_listeners = 1;
    float            g_listeners[MAX_LISTENERS][3] = {};

    /** Gives the mixer the voice's position relative to the listener. SDL_mixer's listener is at the origin, looking
     *  down -Z with +Y up, and attenuates as OpenAL's default model with roll-off 1; STK's sounds have their own
     *  roll-off, so the distance is scaled to the one that gives OpenAL's gain for it, in the same direction. */
    void place(Voice *voice)
    {
        if (g_num_listeners > 1)
        {
            // The nearest player's distance, straight ahead: SDL_mixer's distance gain without a pan.
            float nearest = -1;
            for (int i = 0; i < g_num_listeners; i++)
            {
                float dx = voice->position[0] - g_listeners[i][0], dy = voice->position[1] - g_listeners[i][1],
                      dz = voice->position[2] - g_listeners[i][2];
                float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (nearest < 0 || distance < nearest) nearest = distance;
            }
            float clamped = nearest < 1.0f ? 1.0f : nearest;
            MIX_Point3D point;
            point.x = 0;
            point.y = 0;
            point.z = -(1.0f + voice->rolloff * (clamped - 1.0f));
            if (voice->track) MIX_SetTrack3DPosition(voice->track, &point);
            return;
        }
        float d[3] = {voice->position[0] - g_listener[0], voice->position[1] - g_listener[1],
                      voice->position[2] - g_listener[2]};
        // STK's world has Z up: the listener's frame is front, right (front x up) and up.
        const float up[3]    = {0, 0, 1};
        const float right[3] = {g_front[1] * up[2] - g_front[2] * up[1], g_front[2] * up[0] - g_front[0] * up[2],
                                g_front[0] * up[1] - g_front[1] * up[0]};
        float x = d[0] * right[0] + d[1] * right[1] + d[2] * right[2];
        float y = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        float z = -(d[0] * g_front[0] + d[1] * g_front[1] + d[2] * g_front[2]);
        float distance = std::sqrt(x * x + y * y + z * z);
        MIX_Point3D point;
        if (distance < 1e-4f)
        {
            point.x = 0;
            point.y = 0;
            point.z = -1;   // on the listener: straight ahead, full gain
        }
        else
        {
            float clamped = distance < 1.0f ? 1.0f : distance;
            float scaled  = 1.0f + voice->rolloff * (clamped - 1.0f);
            float factor  = scaled / distance;
            point.x = x * factor;
            point.y = y * factor;
            point.z = z * factor;
        }
        if (voice->track) MIX_SetTrack3DPosition(voice->track, &point);
    }   // place

    /** Makes the voice's track when it first plays, with the settings it was given until then. */
    bool ensureTrack(Voice *voice)
    {
        if (voice->track) return true;
        if (!g_mixer || !voice->audio) return false;
        voice->track = MIX_CreateTrack(g_mixer);
        if (!voice->track) return false;
        MIX_SetTrackAudio(voice->track, voice->audio);
        applyGain(voice);
        MIX_SetTrackFrequencyRatio(voice->track, voice->pitch);
        if (voice->positional) place(voice);
        return true;
    }   // ensureTrack
}

bool start()
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        printf("STK: audio disabled: SDL audio: %s\n", SDL_GetError());
        return false;
    }
    if (!MIX_Init())
    {
        printf("STK: audio disabled: SDL_mixer: %s\n", SDL_GetError());
        return false;
    }
    g_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!g_mixer)
    {
        printf("STK: audio disabled: no mixer: %s\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec spec;
    MIX_GetMixerFormat(g_mixer, &spec);
    printf("STK: audio on SDL_mixer: %d Hz, %d channels\n", spec.freq, spec.channels);
    return true;
}   // start

void stop()
{
    if (g_mixer) MIX_DestroyMixer(g_mixer);
    g_mixer = NULL;
    MIX_Quit();
}   // stop

Sound *loadSound(const char *path)
{
    if (!g_mixer) return NULL;
    // Kept as the file is (no predecoding into float samples): WAV costs little to convert as it plays.
    // Sounds load on first use, so in a race this reads the disc: the frame profile counts it.
    const uint64_t started = __builtin_ia32_rdtsc();
    MIX_Audio *audio = MIX_LoadAudio(g_mixer, path, false);
    XboxProfile::noteSoundLoad(__builtin_ia32_rdtsc() - started);
    if (!audio)
    {
        printf("STK: cannot load sound %s: %s\n", path, SDL_GetError());
        return NULL;
    }
    Sound *sound = new Sound;
    sound->audio = audio;
    return sound;
}   // loadSound

void freeSound(Sound *sound)
{
    if (!sound) return;
    MIX_DestroyAudio(sound->audio);
    delete sound;
}   // freeSound

static Voice *makeVoice(bool music)
{
    if (!g_mixer) return NULL;
    Voice *voice = new Voice();
    voice->music   = music;
    voice->engine  = false;
    voice->fade      = 1.0f;
    voice->fade_rate = 0.0f;
    g_voices.insert(voice);
    voice->rolloff = 1.0f;
    voice->gain    = 1.0f;
    voice->pitch   = 1.0f;
    return voice;
}   // makeVoice

Voice *newVoice(Sound *sound)
{
    Voice *voice = makeVoice(false);
    if (voice && sound) voice->audio = sound->audio;
    return voice;
}   // newVoice

Voice *newMusicVoice(const char *path)
{
    // Streamed: decoded from the disc as it plays (a whole Ogg file as samples would be tens of MB).
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    if (!io)
    {
        printf("STK: cannot open music %s: %s\n", path, SDL_GetError());
        return NULL;
    }
    Voice *voice = makeVoice(true);
    if (voice) voice->track = MIX_CreateTrack(g_mixer);
    if (!voice || !voice->track || !MIX_SetTrackIOStream(voice->track, io, true))
    {
        printf("STK: cannot stream music %s: %s\n", path, SDL_GetError());
        if (voice) deleteVoice(voice);
        else SDL_CloseIO(io);
        return NULL;
    }
    applyGain(voice);
    return voice;
}   // newMusicVoice

static float clampLevel(float level)
{
    return level < 0 ? 0 : (level > 1 ? 1 : level);
}

static void applyAll()
{
    for (Voice *voice : g_voices) applyGain(voice);
}

void setMusicLevel(float level)   { g_music_level   = clampLevel(level); applyAll(); }
void setEffectsLevel(float level) { g_effects_level = clampLevel(level); applyAll(); }
void setEngineLevel(float level)  { g_engine_level  = clampLevel(level); applyAll(); }

void fadeOut(Voice *voice, float seconds)
{
    if (!voice || voice->fade_rate > 0) return;
    voice->fade_rate = seconds > 0 ? 1.0f / seconds : 1000.0f;
}   // fadeOut

void clearFade(Voice *voice)
{
    if (!voice) return;
    voice->fade      = 1.0f;
    voice->fade_rate = 0.0f;
    applyGain(voice);
}   // clearFade

void silenceEngines()
{
    g_engines_in      = 0.0f;
    g_engines_in_rate = 0.0f;
    applyAll();
}   // silenceEngines

void fadeInEngines(float seconds)
{
    g_engines_in_rate = seconds > 0 ? 1.0f / seconds : 1000.0f;
}   // fadeInEngines

void update(float dt)
{
    // The first frame after loading has the loading time as its dt: a frame counts for 1/20 s at most.
    if (dt > 0.05f) dt = 0.05f;
    if (dt <= 0) return;
    bool all = false;
    if (g_engines_in_rate > 0)
    {
        g_engines_in += g_engines_in_rate * dt;
        if (g_engines_in >= 1.0f) { g_engines_in = 1.0f; g_engines_in_rate = 0.0f; }
        all = true;
    }
    for (Voice *voice : g_voices)
    {
        if (voice->fade_rate <= 0 || voice->fade <= 0) continue;
        voice->fade -= voice->fade_rate * dt;
        if (voice->fade < 0) voice->fade = 0;
        if (!all) applyGain(voice);
    }
    if (all) applyAll();
}   // update

void setEngine(Voice *voice)
{
    if (!voice) return;
    voice->engine = true;
    voice->gain   = 1.0f;   // the engine level is the whole of it
    applyGain(voice);
}   // setEngine

void deleteVoice(Voice *voice)
{
    if (!voice) return;
    g_positional.erase(voice);
    g_voices.erase(voice);
    if (voice->track) MIX_DestroyTrack(voice->track);
    delete voice;
}   // deleteVoice

void play(Voice *voice)
{
    if (!voice || !ensureTrack(voice)) return;
    SDL_PropertiesID options = SDL_CreateProperties();
    SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, voice->looping ? -1 : 0);
    MIX_PlayTrack(voice->track, options);
    SDL_DestroyProperties(options);
    voice->started = true;
}   // play

void setLooping(Voice *voice, bool loop)
{
    if (!voice) return;
    voice->looping = loop;
    if (voice->track && (status(voice) == STATUS_PLAYING || status(voice) == STATUS_PAUSED))
        MIX_SetTrackLoops(voice->track, loop ? -1 : 0);
}   // setLooping

void stop(Voice *voice)
{
    if (!voice) return;
    voice->looping = false;
    if (voice->track) MIX_StopTrack(voice->track, 0);
}   // stop

void pause(Voice *voice)
{
    if (voice && voice->track) MIX_PauseTrack(voice->track);
}   // pause

void resume(Voice *voice)
{
    if (!voice) return;
    if (voice->track && MIX_TrackPaused(voice->track)) MIX_ResumeTrack(voice->track);
    else if (!MIX_TrackPlaying(voice->track)) play(voice);
}   // resume

Status status(Voice *voice)
{
    if (!voice || !voice->started || !voice->track) return STATUS_INITIAL;
    if (MIX_TrackPaused(voice->track)) return STATUS_PAUSED;
    if (MIX_TrackPlaying(voice->track)) return STATUS_PLAYING;
    return STATUS_STOPPED;
}   // status

void setGain(Voice *voice, float gain)
{
    if (!voice) return;
    voice->gain = gain < 0 ? 0 : gain;
    applyGain(voice);
}   // setGain

void setPitch(Voice *voice, float ratio)
{
    if (!voice) return;
    voice->pitch = ratio;
    if (voice->track) MIX_SetTrackFrequencyRatio(voice->track, ratio);
}   // setPitch

void setPositional(Voice *voice, float rolloff)
{
    if (!voice) return;
    voice->positional = true;
    voice->rolloff = rolloff;
    g_positional.insert(voice);
    place(voice);
}   // setPositional

void setPosition(Voice *voice, float x, float y, float z)
{
    if (!voice || !voice->positional) return;
    voice->position[0] = x;
    voice->position[1] = y;
    voice->position[2] = z;
    place(voice);
}   // setPosition

void setListener(float x, float y, float z, float front_x, float front_y, float front_z)
{
    g_listener[0] = x;
    g_listener[1] = y;
    g_listener[2] = z;
    // The mixer pans in the horizontal plane: the listener's front without its up component.
    float length = std::sqrt(front_x * front_x + front_y * front_y);
    if (length > 1e-4f)
    {
        g_front[0] = front_x / length;
        g_front[1] = front_y / length;
        g_front[2] = 0;
    }
    (void)front_z;
    for (Voice *voice : g_positional)
        place(voice);
}   // setListener

void setNumListeners(int count)
{
    g_num_listeners = count < 1 ? 1 : (count > MAX_LISTENERS ? MAX_LISTENERS : count);
}   // setNumListeners

void setPlayerListener(int index, float x, float y, float z)
{
    if (index < 0 || index >= g_num_listeners) return;
    g_listeners[index][0] = x;
    g_listeners[index][1] = y;
    g_listeners[index][2] = z;
    // The cameras move one after another each frame: the sounds are placed once, after the last.
    if (index == g_num_listeners - 1)
        for (Voice *voice : g_positional)
            place(voice);
}   // setPlayerListener

namespace
{
    std::atomic<float> g_peak(0.0f);

    void SDLCALL measure(void *, MIX_Mixer *, const SDL_AudioSpec *, float *pcm, int samples)
    {
        float peak = g_peak.load();
        for (int i = 0; i < samples; i++)
        {
            float value = pcm[i] < 0 ? -pcm[i] : pcm[i];
            if (value > peak) peak = value;
        }
        g_peak.store(peak);
    }   // measure
}

float takePeakLevel()
{
    static bool installed = false;
    if (!g_mixer) return 0.0f;
    if (!installed)
    {
        MIX_SetPostMixCallback(g_mixer, measure, NULL);
        installed = true;
    }
    return g_peak.exchange(0.0f);
}   // takePeakLevel

}   // namespace XboxAudio
