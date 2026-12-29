/*---------------------------------------------------------*\
| ENE6K7750Controller.cpp                                   |
|                                                           |
|   Driver for the ENE 6K7750 USB ARGB controller found on  |
|   MAXSUN motherboards (USB 0CF2:7750, product "MS-ARGB")  |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <cstring>
#include "ENE6K7750Controller.h"
#include "LogManager.h"

using namespace std::chrono_literals;

ENE6K7750Controller::ENE6K7750Controller(libusb_device_handle* dev_handle, const std::string& dev_location, const std::string& dev_serial)
{
    handle      = dev_handle;
    location    = dev_location;
    serial      = dev_serial;

    /*-----------------------------------------------------*\
    | Firmware identification, read as the vendor tool does |
    \*-----------------------------------------------------*/
    unsigned char id[5];

    if(ReadRegister(0xB500, id, sizeof(id)))
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "%02X%02X %02X.%02X.%02X", id[0], id[1], id[2], id[3], id[4]);
        version = buf;
    }

    if(!ReadLayout())
    {
        CloseHandle();
        return;
    }

    keepalive_run    = true;
    keepalive_thread = std::thread(&ENE6K7750Controller::KeepaliveThreadFunction, this);
}

ENE6K7750Controller::~ENE6K7750Controller()
{
    if(keepalive_thread.joinable())
    {
        keepalive_run = false;
        wait_cv.notify_all();
        keepalive_thread.join();
    }

    CloseHandle();
}

bool ENE6K7750Controller::IsValid()
{
    return(handle != nullptr && group_leds.size() > 0);
}

std::string ENE6K7750Controller::GetLocation()
{
    return(location);
}

std::string ENE6K7750Controller::GetSerial()
{
    return(serial);
}

std::string ENE6K7750Controller::GetVersion()
{
    return(version);
}

unsigned int ENE6K7750Controller::GetGroupCount()
{
    return((unsigned int)group_leds.size());
}

unsigned int ENE6K7750Controller::GetGroupLEDCount(unsigned int group)
{
    return(group < group_leds.size() ? group_leds[group] : 0);
}

void ENE6K7750Controller::SetGroupOrder(unsigned int group, const std::string& order)
{
    std::lock_guard<std::mutex> lock(device_mutex);

    if(group < group_order.size() && order.size() == 3)
    {
        group_order[group] = order;
    }
}

void ENE6K7750Controller::SetGroupColors(unsigned int group, const RGBColor* colors, unsigned int count)
{
    std::lock_guard<std::mutex> lock(device_mutex);

    if(group >= frames.size())
    {
        return;
    }

    std::vector<unsigned char>& frame = frames[group];
    const std::string&          order = group_order[group];

    std::fill(frame.begin(), frame.end(), 0);

    if(count > group_leds[group])
    {
        count = group_leds[group];
    }

    for(unsigned int led_idx = 0; led_idx < count && colors != nullptr; led_idx++)
    {
        for(unsigned int byte_idx = 0; byte_idx < 3; byte_idx++)
        {
            unsigned char value;

            switch(order[byte_idx])
            {
                case 'R': value = RGBGetRValue(colors[led_idx]); break;
                case 'G': value = RGBGetGValue(colors[led_idx]); break;
                default:  value = RGBGetBValue(colors[led_idx]); break;
            }

            frame[3 * led_idx + byte_idx] = value;
        }
    }

    frame_set[group] = true;

    WriteFrame(group);
}

/*---------------------------------------------------------*\
| Private functions, called with device_mutex held (except  |
| during construction)                                      |
\*---------------------------------------------------------*/
bool ENE6K7750Controller::ReadRegister(unsigned short reg, unsigned char* data, unsigned short length)
{
    if(handle == nullptr)
    {
        return(false);
    }

    int ret = libusb_control_transfer(handle, ENE6K7750_REQTYPE_READ, ENE6K7750_REQ_READ, 0, reg, data, length, ENE6K7750_TIMEOUT_MS);

    return(ret == length);
}

bool ENE6K7750Controller::WriteRegister(unsigned short reg, const unsigned char* data, unsigned short length)
{
    if(handle == nullptr)
    {
        return(false);
    }

    int ret = libusb_control_transfer(handle, ENE6K7750_REQTYPE_WRITE, ENE6K7750_REQ_WRITE, 0, reg, (unsigned char*)data, length, ENE6K7750_TIMEOUT_MS);

    if(ret == LIBUSB_ERROR_NO_DEVICE || ret == LIBUSB_ERROR_IO)
    {
        /*-------------------------------------------------*\
        | The controller re-enumerates on suspend/resume:   |
        | drop the handle, the keepalive thread reopens it  |
        \*-------------------------------------------------*/
        LOG_WARNING("[ENE 6K7750] Write to %04X failed (%s), reconnecting", reg, libusb_error_name(ret));
        CloseHandle();
    }

    return(ret == length);
}

bool ENE6K7750Controller::ReadLayout()
{
    unsigned char count;

    if(!ReadRegister(ENE6K7750_REG_GROUP_COUNT, &count, 1) || count == 0 || count > ENE6K7750_MAX_GROUPS)
    {
        LOG_ERROR("[ENE 6K7750] Cannot read the group count");
        return(false);
    }

    std::vector<unsigned int>   leds;
    std::vector<unsigned short> bases;
    unsigned int                address = ENE6K7750_REG_LED_RAM;

    for(unsigned int group = 0; group < count; group++)
    {
        unsigned char value[2];

        if(!ReadRegister((unsigned short)(ENE6K7750_REG_GROUP_LEDS + 2 * group), value, 2))
        {
            LOG_ERROR("[ENE 6K7750] Cannot read the LED count of group %u", group);
            return(false);
        }

        unsigned int group_count = (value[0] << 8) | value[1];

        if(group_count > ENE6K7750_MAX_GROUP_LEDS)
        {
            LOG_ERROR("[ENE 6K7750] Group %u reports %u LEDs, ignoring the device", group, group_count);
            return(false);
        }

        leds.push_back(group_count);
        bases.push_back((unsigned short)address);
        address += 3 * group_count;
    }

    if(group_leds.size() > 0 && leds != group_leds)
    {
        LOG_ERROR("[ENE 6K7750] Group layout changed after reconnect, not writing");
        return(false);
    }

    if(group_leds.size() == 0)
    {
        group_leds = leds;
        group_base = bases;
        group_order.assign(count, "RGB");
        frames.resize(count);
        frame_set.assign(count, false);
        last_write.assign(count, std::chrono::steady_clock::time_point());

        for(unsigned int group = 0; group < count; group++)
        {
            frames[group].assign(3 * group_leds[group], 0);
        }
    }

    return(true);
}

bool ENE6K7750Controller::WriteFrame(unsigned int group)
{
    if(handle == nullptr)
    {
        return(false);
    }

    const std::vector<unsigned char>& frame = frames[group];

    for(std::size_t offset = 0; offset < frame.size(); offset += ENE6K7750_CHUNK)
    {
        unsigned short length = (unsigned short)std::min<std::size_t>(ENE6K7750_CHUNK, frame.size() - offset);

        if(!WriteRegister((unsigned short)(group_base[group] + offset), &frame[offset], length))
        {
            return(false);
        }
    }

    /*-----------------------------------------------------*\
    | Without this commit the controller acknowledges the   |
    | RAM write but the LEDs never change                   |
    \*-----------------------------------------------------*/
    const unsigned char mode   = ENE6K7750_MODE_DIRECT;
    const unsigned char speed  = ENE6K7750_SPEED_DIRECT;
    const unsigned char commit = 0x01;

    if(!WriteRegister((unsigned short)(ENE6K7750_REG_MODE   + 16 * group), &mode,   1)
    || !WriteRegister((unsigned short)(ENE6K7750_REG_SPEED  + 16 * group), &speed,  1)
    || !WriteRegister((unsigned short)(ENE6K7750_REG_COMMIT + 16 * group), &commit, 1))
    {
        return(false);
    }

    last_write[group] = std::chrono::steady_clock::now();

    return(true);
}

void ENE6K7750Controller::CloseHandle()
{
    if(handle != nullptr)
    {
        libusb_close(handle);
        handle = nullptr;
    }
}

bool ENE6K7750Controller::Reconnect()
{
    libusb_device** devices = nullptr;
    ssize_t         count   = libusb_get_device_list(NULL, &devices);

    for(ssize_t idx = 0; idx < count && handle == nullptr; idx++)
    {
        libusb_device_descriptor descriptor;

        if(libusb_get_device_descriptor(devices[idx], &descriptor) < 0
        || descriptor.idVendor != ENE6K7750_VID || descriptor.idProduct != ENE6K7750_PID)
        {
            continue;
        }

        libusb_device_handle* candidate = nullptr;

        if(libusb_open(devices[idx], &candidate) < 0)
        {
            continue;
        }

        unsigned char product[64] = {0};
        unsigned char serial_str[64] = {0};

        libusb_get_string_descriptor_ascii(candidate, descriptor.iProduct, product, sizeof(product) - 1);
        libusb_get_string_descriptor_ascii(candidate, descriptor.iSerialNumber, serial_str, sizeof(serial_str) - 1);

        if(strcmp((const char*)product, ENE6K7750_PRODUCT) == 0 && serial == (const char*)serial_str)
        {
            handle = candidate;
        }
        else
        {
            libusb_close(candidate);
        }
    }

    if(devices != nullptr)
    {
        libusb_free_device_list(devices, 1);
    }

    if(handle != nullptr && !ReadLayout())
    {
        CloseHandle();
    }

    if(handle != nullptr)
    {
        LOG_INFO("[ENE 6K7750] Reconnected");
    }

    return(handle != nullptr);
}

void ENE6K7750Controller::KeepaliveThreadFunction()
{
    std::chrono::steady_clock::time_point next_reconnect;

    while(keepalive_run.load())
    {
        {
            std::unique_lock<std::mutex> wait_lock(wait_mutex);
            wait_cv.wait_for(wait_lock, 250ms, [this]{ return(!keepalive_run.load()); });
        }

        if(!keepalive_run.load())
        {
            break;
        }

        std::lock_guard<std::mutex> lock(device_mutex);
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

        if(handle == nullptr)
        {
            if(now < next_reconnect)
            {
                continue;
            }

            next_reconnect = now + std::chrono::milliseconds(ENE6K7750_RECONNECT_MS);

            if(!Reconnect())
            {
                continue;
            }

            /*---------------------------------------------*\
            | Restore every group right after reconnecting  |
            \*---------------------------------------------*/
            for(std::size_t group = 0; group < last_write.size(); group++)
            {
                last_write[group] = std::chrono::steady_clock::time_point();
            }
        }

        for(unsigned int group = 0; group < frames.size(); group++)
        {
            if(frame_set[group] && now - last_write[group] >= std::chrono::milliseconds(ENE6K7750_KEEPALIVE_MS))
            {
                if(!WriteFrame(group))
                {
                    break;
                }
            }
        }
    }
}
