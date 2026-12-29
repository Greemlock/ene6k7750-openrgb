/*---------------------------------------------------------*\
| ENE6K7750Controller.h                                     |
|                                                           |
|   Driver for the ENE 6K7750 USB ARGB controller found on  |
|   MAXSUN motherboards (USB 0CF2:7750, product "MS-ARGB")  |
|                                                           |
|   Protocol from github.com/TeamLocaBit/ene-6k7750-rgb and |
|   github.com/GGboom0408/MaxsunRgb (both MIT)              |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <libusb.h>
#include "RGBControllerInterface.h"

#define ENE6K7750_VID                   0x0CF2
#define ENE6K7750_PID                   0x7750
#define ENE6K7750_PRODUCT               "MS-ARGB"

/*---------------------------------------------------------*\
| Vendor control transfers on endpoint 0, register address  |
| in wIndex                                                 |
\*---------------------------------------------------------*/
#define ENE6K7750_REQTYPE_READ          0xC0
#define ENE6K7750_REQTYPE_WRITE         0x40
#define ENE6K7750_REQ_READ              0x81
#define ENE6K7750_REQ_WRITE             0x80
#define ENE6K7750_TIMEOUT_MS            1000
#define ENE6K7750_CHUNK                 96

/*---------------------------------------------------------*\
| Registers. Group g uses the block at base + 16 * g.       |
| Only LED RAM and the effect-slot registers are written;   |
| fan PWM/tach registers are never touched.                 |
\*---------------------------------------------------------*/
#define ENE6K7750_REG_GROUP_COUNT       0xE0A1
#define ENE6K7750_REG_GROUP_LEDS        0xE0A2  /* + 2 * g, big endian  */
#define ENE6K7750_REG_LED_RAM           0xE300  /* cumulative per group */
#define ENE6K7750_REG_MODE              0xE021  /* + 16 * g             */
#define ENE6K7750_REG_SPEED             0xE022  /* + 16 * g             */
#define ENE6K7750_REG_COMMIT            0xE02F  /* + 16 * g             */
#define ENE6K7750_MODE_DIRECT           0x01
#define ENE6K7750_SPEED_DIRECT          0x1B
#define ENE6K7750_MAX_GROUPS            8
#define ENE6K7750_MAX_GROUP_LEDS        256

/*---------------------------------------------------------*\
| A static frame fades out after 1-2 minutes unless it is   |
| committed again, so every group is re-sent this often.    |
\*---------------------------------------------------------*/
#define ENE6K7750_KEEPALIVE_MS          1000
#define ENE6K7750_RECONNECT_MS          1500

class ENE6K7750Controller
{
public:
    ENE6K7750Controller(libusb_device_handle* dev_handle, const std::string& dev_location, const std::string& dev_serial);
    ~ENE6K7750Controller();

    bool                    IsValid();
    std::string             GetLocation();
    std::string             GetSerial();
    std::string             GetVersion();

    unsigned int            GetGroupCount();
    unsigned int            GetGroupLEDCount(unsigned int group);

    /*-----------------------------------------------------*\
    | Byte order of one LED in RAM, e.g. "RBG": first byte  |
    | is red, second blue, third green                      |
    \*-----------------------------------------------------*/
    void                    SetGroupOrder(unsigned int group, const std::string& order);

    /*-----------------------------------------------------*\
    | Stores the colors of a group (LEDs past count are     |
    | black) and writes them to the device                  |
    \*-----------------------------------------------------*/
    void                    SetGroupColors(unsigned int group, const RGBColor* colors, unsigned int count);

private:
    libusb_device_handle*   handle;
    std::string             location;
    std::string             serial;
    std::string             version;

    std::vector<unsigned int>   group_leds;
    std::vector<unsigned short> group_base;
    std::vector<std::string>    group_order;
    std::vector<std::vector<unsigned char>> frames;
    std::vector<bool>       frame_set;
    std::vector<std::chrono::steady_clock::time_point> last_write;

    std::mutex              device_mutex;
    std::atomic<bool>       keepalive_run;
    std::thread             keepalive_thread;
    std::mutex              wait_mutex;
    std::condition_variable wait_cv;

    bool                    ReadRegister(unsigned short reg, unsigned char* data, unsigned short length);
    bool                    WriteRegister(unsigned short reg, const unsigned char* data, unsigned short length);
    bool                    ReadLayout();
    bool                    WriteFrame(unsigned int group);
    bool                    Reconnect();
    void                    CloseHandle();
    void                    KeepaliveThreadFunction();
};
