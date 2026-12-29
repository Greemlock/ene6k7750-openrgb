/*---------------------------------------------------------*\
| RGBController_ENE6K7750.h                                 |
|                                                           |
|   RGBController for the ENE 6K7750 USB ARGB controller    |
|   (MAXSUN motherboards, USB 0CF2:7750)                    |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "ENE6K7750Controller.h"

class RGBController_ENE6K7750 : public RGBController
{
public:
    RGBController_ENE6K7750(ENE6K7750Controller* controller_ptr);
    ~RGBController_ENE6K7750();

    void        SetupZones();

    void        DeviceConfigureZone(int zone_idx);

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();

private:
    ENE6K7750Controller*    controller;
};
