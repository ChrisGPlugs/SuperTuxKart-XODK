// SuperTuxKart for XODK: the log file (run_log.hpp).

#include "xbox/run_log.hpp"

#include <SDL3/SDL_timer.h>

#include <cstdio>
#include <cstring>

namespace XboxRunLog
{

void flush();

namespace
{
    // What was printed since the last flush. Written under stdout's lock (picolibc holds it around every call to the
    // stream's put function); flush takes the same lock to take it out.
    const size_t PENDING_BYTES = 16384;
    char         g_pending[PENDING_BYTES];
    size_t       g_pending_length = 0;
    unsigned     g_dropped        = 0;      // characters that did not fit (more than 16 KB between flushes)
    bool         g_line_start     = true;
    char         g_writing[PENDING_BYTES];  // the copy flush writes out, outside the lock

    // The log stops growing here: an hour of racing is about 250 KB.
    const long   MAXIMUM_FILE_BYTES = 4L * 1024 * 1024;
    FILE        *g_file           = NULL;
    long         g_file_bytes     = 0;
    bool         g_full           = false;

    int (*g_console_put)(char, FILE *) = NULL;  // XODK's own for stdout: the debug output (the serial port, the debugger)
    int (*g_error_put)(char, FILE *)   = NULL;  // and for stderr

    void keep(char character)
    {
        if (g_pending_length < PENDING_BYTES) g_pending[g_pending_length++] = character;
        else                                  g_dropped++;
    }   // keep

    void copy(char character)
    {
        if (g_line_start)
        {
            char stamp[16];
            int  length = snprintf(stamp, sizeof(stamp), "[%7.1f] ", SDL_GetTicks() / 1000.0);
            for (int i = 0; i < length; i++) keep(stamp[i]);
            g_line_start = false;
        }
        keep(character);
        if (character == '\n') g_line_start = true;
    }   // copy

    int put(char character, FILE *stream)
    {
        copy(character);
        return g_console_put(character, stream);
    }   // put

    int putError(char character, FILE *stream)
    {
        // stderr has a lock of its own: the copy is made under stdout's, as put's are.
        flockfile(stdout);
        copy(character);
        funlockfile(stdout);
        int result = g_error_put(character, stream);
        // stderr has errors, and a failed assertion's message right before the
        // title stops: each line goes to the file at once.
        if (character == '\n') flush();
        return result;
    }   // putError
}

void start()
{
    if (g_console_put) return;
    g_console_put = stdout->put;
    stdout->put   = put;
    g_error_put   = stderr->put;
    stderr->put   = putError;
}   // start

void openFile(const std::string &folder)
{
    if (g_file || folder.empty()) return;
    std::string path     = folder + "\\stk-log.txt";
    std::string previous = folder + "\\stk-log-previous.txt";
    std::rename(path.c_str(), previous.c_str());   // fails harmlessly on the first run
    g_file = std::fopen(path.c_str(), "wb");
    if (g_file) printf("STK: log file %s (the last run's: stk-log-previous.txt)\n", path.c_str());
    else        printf("STK: cannot write the log file %s\n", path.c_str());
    flush();
}   // openFile

void flush()
{
    // Before the file is open (the first stages), what was printed waits in memory.
    if (!g_console_put || !g_file) return;
    flockfile(stdout);
    size_t   length  = g_pending_length;
    unsigned dropped = g_dropped;
    std::memcpy(g_writing, g_pending, length);
    g_pending_length = 0;
    g_dropped        = 0;
    funlockfile(stdout);

    if (g_full || (length == 0 && dropped == 0)) return;
    if (g_file_bytes + (long)length > MAXIMUM_FILE_BYTES)
    {
        std::fputs("--- the log is full (4 MB): nothing more is written ---\r\n", g_file);
        g_full = true;
    }
    else
    {
        // CR LF, so Notepad on a PC shows the lines.
        for (size_t i = 0; i < length; i++)
        {
            if (g_writing[i] == '\n') std::fputc('\r', g_file);
            std::fputc(g_writing[i], g_file);
        }
        g_file_bytes += (long)length;
        if (dropped) std::fprintf(g_file, "--- %u characters were lost (too much in one second) ---\r\n", dropped);
    }
    // OXOS's file system cache is write-through: the lines are on the disk once this returns.
    std::fflush(g_file);
}   // flush

}   // namespace XboxRunLog
