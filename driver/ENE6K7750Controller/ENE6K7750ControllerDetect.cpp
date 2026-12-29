/*---------------------------------------------------------*\
| ENE6K7750ControllerDetect.cpp                             |
|                                                           |
|   Detector for the ENE 6K7750 USB ARGB controller         |
|   (MAXSUN motherboards, USB 0CF2:7750, "MS-ARGB")         |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <cstring>
#include <string>
#include <libusb.h>
#include "DetectionManager.h"
#include "ENE6K7750Controller.h"
#include "RGBController_ENE6K7750.h"

/*---------------------------------------------------------*\
| The Lian Li Uni Hub uses the same VID:PID; only devices   |
| whose product string is "MS-ARGB" are taken here (the Uni |
| Hub detector skips them). The HID interface is a decoy:   |
| everything goes through vendor control transfers, so no   |
| interface is claimed.                                     |
\*---------------------------------------------------------*/
DetectedControllers DetectENE6K7750Controllers()
{
    DetectedControllers detected_controllers;
    libusb_device**     devices = nullptr;

    if(libusb_init(NULL) < 0)
    {
        return(detected_controllers);
    }

    ssize_t count = libusb_get_device_list(NULL, &devices);

    for(ssize_t idx = 0; idx < count; idx++)
    {
        libusb_device*              device = devices[idx];
        libusb_device_descriptor    descriptor;

        if(libusb_get_device_descriptor(device, &descriptor) < 0
        || descriptor.idVendor != ENE6K7750_VID || descriptor.idProduct != ENE6K7750_PID)
        {
            continue;
        }

        libusb_device_handle* handle = nullptr;

        if(libusb_open(device, &handle) < 0)
        {
            continue;
        }

        unsigned char product[64] = {0};
        unsigned char serial[64]  = {0};

        libusb_get_string_descriptor_ascii(handle, descriptor.iProduct, product, sizeof(product) - 1);
        libusb_get_string_descriptor_ascii(handle, descriptor.iSerialNumber, serial, sizeof(serial) - 1);

        if(strcmp((const char*)product, ENE6K7750_PRODUCT) != 0)
        {
            libusb_close(handle);
            continue;
        }

        std::string location = "USB: ";
        uint8_t     ports[7];
        int         port_count = libusb_get_port_numbers(device, ports, sizeof(ports));

        for(int port_idx = 0; port_idx < port_count; port_idx++)
        {
            location += std::to_string(ports[port_idx]);
            location += (port_idx + 1 < port_count) ? ":" : "";
        }

        ENE6K7750Controller* controller = new ENE6K7750Controller(handle, location, (const char*)serial);

        if(controller->IsValid())
        {
            detected_controllers.push_back(new RGBController_ENE6K7750(controller));
        }
        else
        {
            delete controller;
        }
    }

    if(devices != nullptr)
    {
        libusb_free_device_list(devices, 1);
    }

    return(detected_controllers);
}

REGISTER_DETECTOR("ENE 6K7750 ARGB (MAXSUN)", DetectENE6K7750Controllers);
