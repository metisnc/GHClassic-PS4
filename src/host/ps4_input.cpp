#include "host/ps4_input.h"

#ifdef __PS4__

#include <SDL3/SDL.h>

#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/_types/libusb.h>
#include <orbis/libkernel.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <pthread.h>
#include <string>

extern "C" int sceSysmoduleLoadModule(uint16_t id);

// Declared but not laid out in OpenOrbis' libusb.h: libusb's own layout.
struct libusb_endpoint_descriptor
{
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bEndpointAddress;
    uint8_t bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t bInterval;
    uint8_t bRefresh;
    uint8_t bSynchAddress;
    const unsigned char *extra;
    int extra_length;
};

namespace gh2::ps4_input
{
    namespace
    {
        // ---------------------------------------------------------------- the guitar

        // Where a control is in the dongle's report: its byte, and the bits.
        struct Bit
        {
            int byte;
            int mask;
        };

        struct GuitarConfig
        {
            uint16_t vendor[4] = {0x12ba};
            uint16_t product[4] = {0x0100};
            int ids = 1;
            // Green, red, yellow, blue, orange.
            Bit fret[5] = {{0, 0x02}, {0, 0x04}, {0, 0x01}, {0, 0x08}, {0, 0x10}};
            Bit select = {1, 0x01}; // star power
            Bit start = {1, 0x02};
            Bit ps = {1, 0x10};
            int hatByte = 2;      // the strum bar, as a hat: 0x0f at rest
            int whammyByte = 5;   // 0x80 at rest, 0xff pressed all the way
            int tiltByte = 19;    // the accelerometer, 10 bits little-endian
            int tiltRest = -1;    // -1: learnt from the first reports
            int tiltThreshold = 80;
            int tiltDirection = 0; // +1, -1, or 0 for either way
        };
        GuitarConfig s_config;

        bool parseBit(const char *value, Bit &out)
        {
            unsigned byte = 0, mask = 0;
            if (std::sscanf(value, "%x:%x", &byte, &mask) != 2 || byte >= 64 || mask == 0 || mask > 0xff)
                return false;
            out = {static_cast<int>(byte), static_cast<int>(mask)};
            return true;
        }

        // /data/GHClassic/guitar.ini, if there is one, a key a line:
        //   device=12ba:0100   green=0:02 ... orange=0:10   select=1:01 start=1:02 ps=1:10
        //   hat_byte=2 whammy_byte=5 tilt_byte=19 tilt_rest=470 tilt_threshold=80 tilt_direction=-1
        void loadConfig()
        {
            std::FILE *file = std::fopen("/data/GHClassic/guitar.ini", "rb");
            if (!file)
                return;
            char line[160];
            static const char *const kFrets[5] = {"green", "red", "yellow", "blue", "orange"};
            while (std::fgets(line, sizeof line, file))
            {
                char *eq = std::strchr(line, '=');
                if (!eq)
                    continue;
                *eq = 0;
                char *key = line;
                char *value = eq + 1;
                while (*key == ' ' || *key == '\t')
                    ++key;
                for (char *end = key + std::strlen(key); end > key && (end[-1] == ' ' || end[-1] == '\t');)
                    *--end = 0;
                value[std::strcspn(value, "\r\n")] = 0;
                bool fret = false;
                for (int i = 0; i < 5 && !fret; ++i)
                    if (!std::strcmp(key, kFrets[i]))
                        fret = parseBit(value, s_config.fret[i]) || true;
                if (fret)
                    continue;
                if (!std::strcmp(key, "select"))
                    parseBit(value, s_config.select);
                else if (!std::strcmp(key, "start"))
                    parseBit(value, s_config.start);
                else if (!std::strcmp(key, "ps"))
                    parseBit(value, s_config.ps);
                else if (!std::strcmp(key, "hat_byte"))
                    s_config.hatByte = std::atoi(value);
                else if (!std::strcmp(key, "whammy_byte"))
                    s_config.whammyByte = std::atoi(value);
                else if (!std::strcmp(key, "tilt_byte"))
                    s_config.tiltByte = std::atoi(value);
                else if (!std::strcmp(key, "tilt_rest"))
                    s_config.tiltRest = std::atoi(value);
                else if (!std::strcmp(key, "tilt_threshold"))
                    s_config.tiltThreshold = std::atoi(value);
                else if (!std::strcmp(key, "tilt_direction"))
                    s_config.tiltDirection = std::atoi(value);
                else if (!std::strcmp(key, "device") && s_config.ids < 4)
                {
                    unsigned vendor = 0, product = 0;
                    if (std::sscanf(value, "%x:%x", &vendor, &product) == 2)
                    {
                        s_config.vendor[s_config.ids] = static_cast<uint16_t>(vendor);
                        s_config.product[s_config.ids] = static_cast<uint16_t>(product);
                        ++s_config.ids;
                    }
                }
            }
            std::fclose(file);
            std::cerr << "[ps4] guitar.ini read" << std::endl;
        }

        // libSceUsbd is not loaded for an app: loaded here, each call found by name.
        int32_t (*usbdInit)();
        int32_t (*usbdGetDeviceList)(libusb_device ***list);
        int32_t (*usbdFreeDeviceList)(libusb_device **list);
        int32_t (*usbdGetDeviceDescriptor)(libusb_device *device, libusb_device_descriptor *descriptor);
        int32_t (*usbdOpen)(libusb_device *device, libusb_device_handle **handle);
        void (*usbdClose)(libusb_device_handle *handle);
        int32_t (*usbdGetActiveConfigDescriptor)(libusb_device *device, libusb_config_descriptor **config);
        int32_t (*usbdFreeConfigDescriptor)(libusb_config_descriptor *config);
        int32_t (*usbdKernelDriverActive)(libusb_device_handle *handle, int32_t interface);
        int32_t (*usbdDetachKernelDriver)(libusb_device_handle *handle, int32_t interface);
        int32_t (*usbdClaimInterface)(libusb_device_handle *handle, int32_t interface);
        int32_t (*usbdInterruptTransfer)(libusb_device_handle *handle, unsigned char endpoint, unsigned char *data,
                                         int32_t length, int32_t *transferred, uint32_t timeout);

        bool loadUsbd()
        {
            sceSysmoduleLoadModule(0x00B7); // ORBIS_SYSMODULE_USBD
            int result = 0;
            int handle = static_cast<int>(sceKernelLoadStartModule("libSceUsbd.sprx", 0, nullptr, 0, nullptr, &result));
            if (handle < 0)
                handle = static_cast<int>(
                    sceKernelLoadStartModule("/system/common/lib/libSceUsbd.sprx", 0, nullptr, 0, nullptr, &result));
            if (handle < 0)
            {
                std::cerr << "[ps4] guitar: libSceUsbd would not load (" << handle << ")" << std::endl;
                return false;
            }
            bool found = true;
            const auto resolve = [&](auto &call, const char *name) {
                if (sceKernelDlsym(handle, name, reinterpret_cast<void **>(&call)) != 0 || !call)
                {
                    std::cerr << "[ps4] guitar: no " << name << std::endl;
                    found = false;
                }
            };
            resolve(usbdInit, "sceUsbdInit");
            resolve(usbdGetDeviceList, "sceUsbdGetDeviceList");
            resolve(usbdFreeDeviceList, "sceUsbdFreeDeviceList");
            resolve(usbdGetDeviceDescriptor, "sceUsbdGetDeviceDescriptor");
            resolve(usbdOpen, "sceUsbdOpen");
            resolve(usbdClose, "sceUsbdClose");
            resolve(usbdGetActiveConfigDescriptor, "sceUsbdGetActiveConfigDescriptor");
            resolve(usbdFreeConfigDescriptor, "sceUsbdFreeConfigDescriptor");
            resolve(usbdKernelDriverActive, "sceUsbdKernelDriverActive");
            resolve(usbdDetachKernelDriver, "sceUsbdDetachKernelDriver");
            resolve(usbdClaimInterface, "sceUsbdClaimInterface");
            resolve(usbdInterruptTransfer, "sceUsbdInterruptTransfer");
            return found && usbdInit() == 0;
        }

        enum Hat
        {
            kHatNone,
            kHatUp,
            kHatDown,
            kHatLeft,
            kHatRight,
        };

        // What the reading thread last decoded, for the host thread.
        std::atomic<bool> s_guitarConnected{false};
        std::atomic<int> s_frets{0}; // bit 0..4: green, red, yellow, blue, orange
        std::atomic<bool> s_select{false}, s_start{false}, s_ps{false};
        std::atomic<int> s_hat{kHatNone};
        std::atomic<int> s_whammy{0}; // 0..32767
        std::atomic<int> s_tiltRaw{0}, s_tiltRest{-1};
        // Each strum, up or down, counted as the dongle reports it, about every
        // 8 ms: one shorter than a host frame can come and go between two.
        std::atomic<uint32_t> s_strums{0};
        std::atomic<int> s_lastStrum{kHatNone};
        std::atomic<bool> s_stop{false};

        bool bit(const uint8_t *report, int length, Bit b)
        {
            return b.byte < length && (report[b.byte] & b.mask) == b.mask;
        }

        int hatOf(int value)
        {
            switch (value & 0x0f)
            {
            case 0: case 1: case 7: return kHatUp;     // with the diagonals
            case 3: case 4: case 5: return kHatDown;
            case 2: return kHatRight;
            case 6: return kHatLeft;
            default: return kHatNone; // 0x0f
            }
        }

        void decode(const uint8_t *report, int length)
        {
            const GuitarConfig &c = s_config;
            int frets = 0;
            for (int i = 0; i < 5; ++i)
                if (bit(report, length, c.fret[i]))
                    frets |= 1 << i;
            s_frets = frets;
            s_select = bit(report, length, c.select);
            s_start = bit(report, length, c.start);
            s_ps = bit(report, length, c.ps);
            const int hat = c.hatByte < length ? hatOf(report[c.hatByte]) : kHatNone;
            static int previous = kHatNone;
            if ((hat == kHatUp || hat == kHatDown) && hat != previous)
            {
                s_lastStrum = hat;
                ++s_strums;
            }
            previous = hat;
            s_hat = hat;
            if (c.whammyByte < length)
            {
                const int w = static_cast<int>(report[c.whammyByte]) - 0x80; // 0..127
                s_whammy = w <= 6 ? 0 : w * 32767 / 127;
            }
            if (c.tiltByte + 1 < length)
                s_tiltRaw = static_cast<int>(report[c.tiltByte]) | (static_cast<int>(report[c.tiltByte + 1] & 0x03) << 8);
        }

        libusb_device_handle *openGuitar(unsigned char &endpoint, int &packet, int &interface)
        {
            libusb_device **list = nullptr;
            const int count = usbdGetDeviceList(&list);
            if (count < 0)
                return nullptr;
            libusb_device_handle *handle = nullptr;
            for (int i = 0; i < count && !handle; ++i)
            {
                libusb_device_descriptor descriptor;
                if (usbdGetDeviceDescriptor(list[i], &descriptor) != 0)
                    continue;
                bool known = false;
                for (int k = 0; k < s_config.ids; ++k)
                    known |= descriptor.idVendor == s_config.vendor[k] && descriptor.idProduct == s_config.product[k];
                if (!known || usbdOpen(list[i], &handle) != 0)
                {
                    handle = nullptr;
                    continue;
                }
                // Interface 0's interrupt IN, 0x81, 27-byte reports, unless the
                // descriptor says otherwise.
                endpoint = 0x81;
                packet = 27;
                interface = 0;
                libusb_config_descriptor *config = nullptr;
                if (usbdGetActiveConfigDescriptor(list[i], &config) == 0 && config)
                {
                    for (int f = 0; f < config->bNumInterfaces; ++f)
                    {
                        const libusb_interface &face = config->interface[f];
                        for (int a = 0; a < face.num_altsetting; ++a)
                        {
                            const libusb_interface_descriptor &alt = face.altsetting[a];
                            for (int e = 0; e < alt.bNumEndpoints; ++e)
                            {
                                const libusb_endpoint_descriptor &ep = alt.endpoint[e];
                                if ((ep.bEndpointAddress & 0x80) && (ep.bmAttributes & 3) == 3)
                                {
                                    endpoint = ep.bEndpointAddress;
                                    packet = ep.wMaxPacketSize;
                                    interface = alt.bInterfaceNumber;
                                }
                            }
                        }
                    }
                    usbdFreeConfigDescriptor(config);
                }
                std::cerr << "[ps4] guitar: dongle " << std::hex << descriptor.idVendor << ":" << descriptor.idProduct
                          << std::dec << ", endpoint " << static_cast<int>(endpoint) << std::endl;
            }
            usbdFreeDeviceList(list);
            return handle;
        }

        void *guitarThread(void *)
        {
            if (!loadUsbd())
                return nullptr;
            while (!s_stop)
            {
                unsigned char endpoint = 0x81;
                int packet = 27, interface = 0;
                libusb_device_handle *handle = openGuitar(endpoint, packet, interface);
                if (!handle)
                {
                    sceKernelUsleep(2000000);
                    continue;
                }
                if (packet <= 0 || packet > 64)
                    packet = 64;
                if (usbdKernelDriverActive(handle, interface) == 1)
                    usbdDetachKernelDriver(handle, interface);
                if (usbdClaimInterface(handle, interface) != 0)
                {
                    std::cerr << "[ps4] guitar: could not claim its interface" << std::endl;
                    usbdClose(handle);
                    sceKernelUsleep(2000000);
                    continue;
                }
                s_tiltRest = s_config.tiltRest;
                s_guitarConnected = true;
                int failures = 0;
                long restSum = 0;
                int restCount = 0;
                int lastResult = 0;
                while (failures < 20 && !s_stop)
                {
                    uint8_t report[64];
                    int32_t got = 0;
                    const int result = usbdInterruptTransfer(handle, endpoint, report, packet, &got, 100);
                    // What a read that brought nothing said, once each time it
                    // changes: the PS4 answers an idle guitar's with no report
                    // in its own way, which once counted as unplugged and
                    // dropped the guitar every five seconds.
                    if (!(result == 0 && got > 0) && result != lastResult)
                    {
                        std::cerr << "[ps4] guitar: a read gave " << result << " with " << got << " bytes" << std::endl;
                        lastResult = result;
                    }
                    if (result == 0 && got > 0)
                    {
                        failures = 0;
                        decode(report, got);
                        // No tilt_rest given: the first 64 reports', the guitar held as played.
                        if (s_tiltRest < 0)
                        {
                            restSum += s_tiltRaw;
                            if (++restCount == 64)
                                s_tiltRest = static_cast<int>(restSum / restCount);
                        }
                    }
                    // Gone only on libusb's no device (-4), I/O error (-1) or
                    // stall (-9); a timeout or an empty read is the guitar
                    // with nothing new to say.
                    else if (result == -4 || result == -1 || result == -9)
                        ++failures;
                    else
                        sceKernelUsleep(1000);
                }
                // Unplugged, or failing: everything let go, and look again.
                s_guitarConnected = false;
                s_frets = 0;
                s_select = s_start = s_ps = false;
                s_hat = kHatNone;
                s_whammy = 0;
                usbdClose(handle);
                std::cerr << "[ps4] guitar: gone" << std::endl;
                sceKernelUsleep(1000000);
            }
            return nullptr;
        }

        bool tilted()
        {
            const int rest = s_tiltRest;
            if (rest < 0)
                return false;
            const int d = s_tiltRaw - rest;
            const int t = s_config.tiltThreshold;
            return s_config.tiltDirection > 0 ? d > t : s_config.tiltDirection < 0 ? -d > t : (d > t || -d > t);
        }

        // ---------------------------------------------------------------- the DualShock 4

        int s_pad = -1;

        // ---------------------------------------------------------------- virtual gamepads

        struct Virtual
        {
            SDL_JoystickID id = 0;
            SDL_Joystick *joystick = nullptr;
        };
        Virtual s_guitar, s_dualshock;
        uint32_t s_strumsSeen = 0;
        bool s_started = false;

        bool attach(Virtual &v, uint16_t vendor, uint16_t product, const char *name)
        {
            SDL_VirtualJoystickDesc desc;
            SDL_INIT_INTERFACE(&desc);
            desc.type = SDL_JOYSTICK_TYPE_GAMEPAD; // so SDL lays it out as one
            desc.vendor_id = vendor;
            desc.product_id = product;
            desc.name = name;
            desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
            desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
            desc.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1u;
            desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1u;
            v.id = SDL_AttachVirtualJoystick(&desc);
            v.joystick = v.id ? SDL_OpenJoystick(v.id) : nullptr;
            if (!v.joystick)
            {
                std::cerr << "[ps4] " << name << ": " << SDL_GetError() << std::endl;
                if (v.id)
                    SDL_DetachVirtualJoystick(v.id);
                v = {};
                return false;
            }
            std::cerr << "[ps4] " << name << " connected" << std::endl;
            return true;
        }

        void detach(Virtual &v)
        {
            if (v.joystick)
                SDL_CloseJoystick(v.joystick);
            if (v.id)
                SDL_DetachVirtualJoystick(v.id);
            v = {};
        }

        void press(Virtual &v, SDL_GamepadButton button, bool down)
        {
            SDL_SetJoystickVirtualButton(v.joystick, button, down);
        }

        void axis(Virtual &v, SDL_GamepadAxis which, int value)
        {
            SDL_SetJoystickVirtualAxis(v.joystick, which, static_cast<Sint16>(value < -32768 ? -32768 : value > 32767 ? 32767 : value));
        }

        // The guitar as SDL's PS3 driver lays a Guitar Hero guitar out, which
        // host/profiles.cpp's ps3GuitarHero reads: frets on South, East,
        // West, North and the left shoulder, strum on the d-pad, star power
        // on Back, tilt on the right shoulder, whammy on RIGHTX from 0.
        bool updateGuitar()
        {
            const bool connected = s_guitarConnected;
            if (connected != (s_guitar.joystick != nullptr))
            {
                if (connected)
                    attach(s_guitar, 0x12ba, 0x0100, "Guitar Hero PS3 guitar (dongle)");
                else
                    detach(s_guitar);
                return true;
            }
            if (!s_guitar.joystick)
                return false;
            const int frets = s_frets;
            press(s_guitar, SDL_GAMEPAD_BUTTON_SOUTH, frets & 0x01);
            press(s_guitar, SDL_GAMEPAD_BUTTON_EAST, frets & 0x02);
            press(s_guitar, SDL_GAMEPAD_BUTTON_WEST, frets & 0x04);
            press(s_guitar, SDL_GAMEPAD_BUTTON_NORTH, frets & 0x08);
            press(s_guitar, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, frets & 0x10);
            press(s_guitar, SDL_GAMEPAD_BUTTON_BACK, s_select);
            press(s_guitar, SDL_GAMEPAD_BUTTON_START, s_start);
            press(s_guitar, SDL_GAMEPAD_BUTTON_GUIDE, s_ps);
            press(s_guitar, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, tilted());
            // A strum that came and went since the last frame is held for
            // this one, so the game sees every strum.
            int hat = s_hat;
            const uint32_t strums = s_strums;
            if (strums != s_strumsSeen && hat != kHatUp && hat != kHatDown)
                hat = s_lastStrum;
            s_strumsSeen = strums;
            press(s_guitar, SDL_GAMEPAD_BUTTON_DPAD_UP, hat == kHatUp);
            press(s_guitar, SDL_GAMEPAD_BUTTON_DPAD_DOWN, hat == kHatDown);
            press(s_guitar, SDL_GAMEPAD_BUTTON_DPAD_LEFT, hat == kHatLeft);
            press(s_guitar, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, hat == kHatRight);
            axis(s_guitar, SDL_GAMEPAD_AXIS_RIGHTX, s_whammy);

            // What is held, in the log when it changes: with no picture yet,
            // how a player sees the guitar read.
            char held[96];
            std::snprintf(held, sizeof held, "%c%c%c%c%c%s%s%s%s%s whammy %d%%",
                          frets & 0x01 ? 'G' : '-', frets & 0x02 ? 'R' : '-', frets & 0x04 ? 'Y' : '-',
                          frets & 0x08 ? 'B' : '-', frets & 0x10 ? 'O' : '-',
                          hat == kHatUp ? " strum up" : hat == kHatDown ? " strum down" : "",
                          s_select ? " star power" : "", s_start ? " start" : "", s_ps ? " PS" : "",
                          tilted() ? " tilt" : "", s_whammy * 100 / 32767 / 25 * 25);
            static std::string s_held;
            if (s_held != held)
            {
                s_held = held;
                std::cerr << "[ps4] guitar: " << held << std::endl;
            }
            return false;
        }

        int stickAxis(uint8_t value) { return (static_cast<int>(value) - 128) * 256; }

        // The DualShock 4 as SDL lays one out. Its touchpad's click is Back,
        // Select in GH2's joypad layout (star power): the Share button is the
        // PS4's own.
        bool updateDualShock()
        {
            if (s_pad < 0)
                return false;
            OrbisPadData data;
            std::memset(&data, 0, sizeof data);
            const bool connected = scePadReadState(s_pad, &data) == 0 && data.connected;
            if (connected != (s_dualshock.joystick != nullptr))
            {
                if (connected)
                    attach(s_dualshock, 0x054c, 0x09cc, "DualShock 4");
                else
                    detach(s_dualshock);
                return true;
            }
            if (!s_dualshock.joystick)
                return false;
            const uint32_t b = data.buttons;
            press(s_dualshock, SDL_GAMEPAD_BUTTON_SOUTH, b & ORBIS_PAD_BUTTON_CROSS);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_EAST, b & ORBIS_PAD_BUTTON_CIRCLE);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_WEST, b & ORBIS_PAD_BUTTON_SQUARE);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_NORTH, b & ORBIS_PAD_BUTTON_TRIANGLE);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, b & ORBIS_PAD_BUTTON_L1);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, b & ORBIS_PAD_BUTTON_R1);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_LEFT_STICK, b & ORBIS_PAD_BUTTON_L3);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_RIGHT_STICK, b & ORBIS_PAD_BUTTON_R3);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_START, b & ORBIS_PAD_BUTTON_OPTIONS);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_BACK, b & ORBIS_PAD_BUTTON_TOUCH_PAD);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_DPAD_UP, b & ORBIS_PAD_BUTTON_UP);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_DPAD_DOWN, b & ORBIS_PAD_BUTTON_DOWN);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_DPAD_LEFT, b & ORBIS_PAD_BUTTON_LEFT);
            press(s_dualshock, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, b & ORBIS_PAD_BUTTON_RIGHT);
            axis(s_dualshock, SDL_GAMEPAD_AXIS_LEFTX, stickAxis(data.leftStick.x));
            axis(s_dualshock, SDL_GAMEPAD_AXIS_LEFTY, stickAxis(data.leftStick.y));
            axis(s_dualshock, SDL_GAMEPAD_AXIS_RIGHTX, stickAxis(data.rightStick.x));
            axis(s_dualshock, SDL_GAMEPAD_AXIS_RIGHTY, stickAxis(data.rightStick.y));
            axis(s_dualshock, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, data.analogButtons.l2 * 32767 / 255);
            axis(s_dualshock, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, data.analogButtons.r2 * 32767 / 255);
            return false;
        }

        pthread_t s_thread;
        bool s_threadStarted = false;
    }

    void start()
    {
        if (s_started)
            return;
        s_started = true;
        loadConfig();
        s_stop = false;
        s_threadStarted = pthread_create(&s_thread, nullptr, guitarThread, nullptr) == 0;

        // Already initialised by the system for some apps, which is fine.
        sceUserServiceInitialize(nullptr);
        int32_t user = -1;
        if (scePadInit() == 0 && sceUserServiceGetInitialUser(&user) == 0)
            s_pad = scePadOpen(user, 0, 0, nullptr);
        if (s_pad < 0)
            std::cerr << "[ps4] DualShock 4: scePadOpen " << s_pad << std::endl;
    }

    bool update()
    {
        if (!s_started || !SDL_WasInit(SDL_INIT_JOYSTICK))
            return false;
        const bool guitar = updateGuitar();
        const bool dualshock = updateDualShock();
        return guitar || dualshock;
    }

    void stop()
    {
        if (!s_started)
            return;
        s_stop = true;
        if (s_threadStarted)
            pthread_join(s_thread, nullptr);
        detach(s_guitar);
        detach(s_dualshock);
        s_started = false;
    }
}

#else

namespace gh2::ps4_input
{
    void start() {}
    bool update() { return false; }
    void stop() {}
}

#endif
