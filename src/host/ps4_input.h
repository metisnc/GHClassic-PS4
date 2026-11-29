#pragma once

// A Guitar Hero PS3 guitar's dongle (12ba:0100) on the PS4, which the system
// turns away ("unknown device", so neither scePad nor SDL's PS4 joystick
// driver sees it): read off USB through libSceUsbd, and handed to SDL as a
// virtual gamepad with its real USB IDs, so input reads it as on a PC and the
// built-in PS3 Guitar Hero layout (host/profiles.cpp) applies as it is. The
// DualShock 4 is SDL's own (cmake/ps4.cmake's patched SDL).
//
// The guitar's report and the way to reach it come from Clone Hero PS4's GH
// PS3 fork (github.com/metisnc/Clone-Hero-PS4-GHPS3, gh_guitar.h), where they
// were read off a real Warriors of Rock guitar. /data/GHClassic/guitar.ini
// takes the same keys as that fork's guitar.ini, for another guitar's bytes.

namespace gh2::ps4_input
{
    // Starts reading the guitar's dongle, on a thread of its own. After
    // openInput().
    void start();

    // On the host thread, before SDL's events are pumped: the guitar's
    // state onto its virtual gamepad, which comes and goes with it. True
    // when it came or went.
    bool update();

    void stop();
}
