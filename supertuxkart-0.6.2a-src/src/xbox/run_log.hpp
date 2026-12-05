// SuperTuxKart for XODK: a copy of everything the title prints, in a text file on the hard disk, for consoles without a
// serial port. The file is E:\UDATA\53544b06\stk-log.txt (the title's folder, next to its save), fetched over FTP; the
// one before it is kept as stk-log-previous.txt. Each line starts with the seconds since boot.
//
// It takes the characters as stdout and stderr get them (its picolibc stream's put function), keeps them in memory, and writes
// them to the file at the stage markers and once a second (XboxPlatform::frameShown). A crash or a reset loses at most
// the last second.

#ifndef HEADER_XODK_RUN_LOG_HPP
#define HEADER_XODK_RUN_LOG_HPP

#include <string>

namespace XboxRunLog
{
    /** Starts copying stdout into memory (before the log file can be opened). */
    void start();
    /** Opens the log file in folder (no closing slash), keeping the last run's as the previous log. */
    void openFile(const std::string &folder);
    /** Writes what was printed since the last call to the file. */
    void flush();
}

#endif
