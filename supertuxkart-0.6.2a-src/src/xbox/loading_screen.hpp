// SuperTuxKart for XODK: the loading screen shown while the title loads its textures and karts at start, instead of
// a black screen (PORT_NOTES.md, loading screen). The picture is made offline by tools/make_loading.py.
#ifndef HEADER_XBOX_LOADING_SCREEN_HPP
#define HEADER_XBOX_LOADING_SCREEN_HPP

namespace XboxLoading
{
    /** Once the GL context exists: loads the picture and shows it with an empty bar. */
    void begin();
    /** As begin(), but DRAWER draws each picture itself, the bar filled to FILLED (0 to 1), and swaps the buffers
     *  (the race's loading, gui/start_race_feedback.cpp). */
    void beginWith(void (*drawer)(float filled));
    /** The next part of the loading fills the bar from FROM to TO (0 to 1 of the whole). */
    void phase(float from, float to);
    /** How far the current part is, 0 to 1. Redraws at most every 150 ms; does nothing outside begin() .. end(). */
    void progress(float fraction);
    /** As progress(), for the race's loading (its only source: progress() does nothing there). */
    void raceProgress(float fraction);
    /** Shows the full bar once and frees the picture. */
    void end();
}

#endif
