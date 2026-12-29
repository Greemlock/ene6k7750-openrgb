/*---------------------------------------------------------*\
| RGBController_ENE6K7750.cpp                               |
|                                                           |
|   RGBController for the ENE 6K7750 USB ARGB controller    |
|   (MAXSUN motherboards, USB 0CF2:7750)                    |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_ENE6K7750.h"

/**------------------------------------------------------------------*\
    @name ENE 6K7750 USB ARGB (MAXSUN)
    @category Motherboard
    @type USB
    @save :x:
    @direct :white_check_mark:
    @effects :x:
    @detectors DetectENE6K7750Controllers
    @comment Same VID:PID as the Lian Li Uni Hub; told apart by the
    USB product string "MS-ARGB". Direct mode only, re-sent every second.
\*-------------------------------------------------------------------*/

/*---------------------------------------------------------*\
| Known layout (MAXSUN B760M D4 and B850M PRO): groups of   |
| 128, 128, 1, 1 and 6 LEDs. Byte order measured on the     |
| B850M PRO (2026-12-22): ARGB is R,B,G.                    |
\*---------------------------------------------------------*/
struct ene6k7750_group_info
{
    const char*     name;
    const char*     order;
    bool            resizable;
};

static const ene6k7750_group_info known_groups[] =
{
    { "ARGB Header 1",      "RBG",  true  },
    { "ARGB Header 2",      "RBG",  true  },
    { "12V RGB Header 1",   "RGB",  false },
    { "12V RGB Header 2",   "RGB",  false },
    { "Onboard LEDs",       "RBG",  false },
};

static const unsigned int known_group_leds[] = { 128, 128, 1, 1, 6 };

static bool IsKnownLayout(ENE6K7750Controller* controller)
{
    if(controller->GetGroupCount() != sizeof(known_group_leds) / sizeof(known_group_leds[0]))
    {
        return(false);
    }

    for(unsigned int group = 0; group < controller->GetGroupCount(); group++)
    {
        if(controller->GetGroupLEDCount(group) != known_group_leds[group])
        {
            return(false);
        }
    }

    return(true);
}

RGBController_ENE6K7750::RGBController_ENE6K7750(ENE6K7750Controller* controller_ptr)
{
    controller  = controller_ptr;

    name        = "MAXSUN Motherboard ARGB";
    vendor      = "MAXSUN";
    description = "ENE 6K7750 USB ARGB Controller";
    location    = controller->GetLocation();
    serial      = controller->GetSerial();
    version     = controller->GetVersion();
    type        = DEVICE_TYPE_MOTHERBOARD;

    mode Direct;
    Direct.name       = "Direct";
    Direct.value      = 0;
    Direct.flags      = MODE_FLAG_HAS_PER_LED_COLOR;
    Direct.color_mode = MODE_COLORS_PER_LED;
    modes.push_back(Direct);

    bool known = IsKnownLayout(controller);

    for(unsigned int group = 0; group < controller->GetGroupCount(); group++)
    {
        controller->SetGroupOrder(group, known ? known_groups[group].order : "RBG");
    }

    SetupZones();
}

RGBController_ENE6K7750::~RGBController_ENE6K7750()
{
    Shutdown();

    delete controller;
}

void RGBController_ENE6K7750::SetupZones()
{
    bool first_run = (zones.size() == 0);
    bool known     = IsKnownLayout(controller);

    if(first_run)
    {
        zones.resize(controller->GetGroupCount());
    }

    leds.clear();

    for(unsigned int group = 0; group < zones.size(); group++)
    {
        unsigned int group_leds = controller->GetGroupLEDCount(group);
        bool         resizable  = known ? known_groups[group].resizable : (group_leds > 6);

        if(first_run)
        {
            zones[group].name = known ? known_groups[group].name : ("Group " + std::to_string(group + 1));

            if(resizable)
            {
                /*-----------------------------------------*\
                | ARGB headers: start at the full length so |
                | whatever is connected lights up; the real |
                | length is set in the zone editor          |
                \*-----------------------------------------*/
                zones[group].flags      = ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE
                                        | ZONE_FLAG_MANUALLY_CONFIGURABLE_NAME
                                        | ZONE_FLAG_MANUALLY_CONFIGURABLE_TYPE
                                        | ZONE_FLAG_MANUALLY_CONFIGURABLE_MATRIX_MAP
                                        | ZONE_FLAG_MANUALLY_CONFIGURABLE_SEGMENTS;
                zones[group].leds_min   = 0;
                zones[group].leds_max   = group_leds;
                zones[group].leds_count = group_leds;
            }
            else
            {
                zones[group].flags      = ZONE_FLAG_MANUALLY_CONFIGURABLE_NAME;
                zones[group].leds_min   = group_leds;
                zones[group].leds_max   = group_leds;
                zones[group].leds_count = group_leds;
            }
        }

        if(!(zones[group].flags & ZONE_FLAG_MANUALLY_CONFIGURED_TYPE))
        {
            zones[group].type = (zones[group].leds_max == 1) ? ZONE_TYPE_SINGLE : ZONE_TYPE_LINEAR;
        }

        if(!(zones[group].flags & ZONE_FLAG_MANUALLY_CONFIGURED_MATRIX_MAP))
        {
            zones[group].matrix_map.width  = 0;
            zones[group].matrix_map.height = 0;
            zones[group].matrix_map.map.clear();
        }

        if(zones[group].leds_count > zones[group].leds_max)
        {
            zones[group].leds_count = zones[group].leds_max;
        }

        for(unsigned int led_idx = 0; led_idx < zones[group].leds_count; led_idx++)
        {
            led new_led;

            new_led.name  = zones[group].name + ", LED " + std::to_string(led_idx + 1);
            new_led.value = group;

            leds.push_back(new_led);
        }
    }

    SetupColors();
}

void RGBController_ENE6K7750::DeviceConfigureZone(int zone_idx)
{
    if((std::size_t)zone_idx < zones.size())
    {
        SetupZones();
    }
}

void RGBController_ENE6K7750::DeviceUpdateLEDs()
{
    for(std::size_t zone_idx = 0; zone_idx < zones.size(); zone_idx++)
    {
        DeviceUpdateZoneLEDs((int)zone_idx);
    }
}

void RGBController_ENE6K7750::DeviceUpdateZoneLEDs(int zone)
{
    if((std::size_t)zone < zones.size())
    {
        controller->SetGroupColors((unsigned int)zone, zones[zone].colors, zones[zone].leds_count);
    }
}

void RGBController_ENE6K7750::DeviceUpdateSingleLED(int led)
{
    if((std::size_t)led < leds.size())
    {
        DeviceUpdateZoneLEDs((int)leds[led].value);
    }
}

void RGBController_ENE6K7750::DeviceUpdateMode()
{
    DeviceUpdateLEDs();
}
