#pragma once

// The PS4's controllers, which SDL has no driver for there, handed to SDL as
// virtual gamepads with their real USB IDs, so input reads them as on a PC
// and the built-in layouts (host/profiles.cpp) apply as they are:
//
//   - a Guitar Hero PS3 guitar's dongle (12ba:0100), which the PS4 itself
//     turns away ("unknown device", so not through scePad), read off USB
//     through libSceUsbd: the PS3 Guitar Hero guitar's layout;
//   - the DualShock 4, through scePad: GH2's joypad layout.
//
// The guitar's report and the way to reach it come from Clone Hero PS4's GH
// PS3 fork (github.com/metisnc/Clone-Hero-PS4-GHPS3, gh_guitar.h), where they
// were read off a real Warriors of Rock guitar. /data/GHClassic/guitar.ini
// takes the same keys as that fork's guitar.ini, for another guitar's bytes.

namespace gh2::ps4_input
{
    // Starts reading: the guitar's dongle on a thread of its own, and the
    // DualShock 4 of the user who started the game. After openInput().
    void start();

    // On the host thread, before SDL's events are pumped: the controllers'
    // state onto their virtual gamepads, which come and go with them. True
    // when one came or went.
    bool update();

    void stop();
}
