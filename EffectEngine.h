/*---------------------------------------------------------*\
| EffectEngine.h                                            |
|                                                           |
|   Owns the render thread, the selected devices, and the   |
|   per-zone effect instances.  All public methods are      |
|   thread-safe.                                            |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <utility>

#include <nlohmann/json.hpp>

#include "EffectCore.h"

class OpenRGBPluginAPIInterface;

struct DeviceKey
{
    std::string name;
    std::string location;

    bool operator<(const DeviceKey& o) const  { return std::tie(name, location) < std::tie(o.name, o.location); }
    bool operator==(const DeviceKey& o) const { return name == o.name && location == o.location; }
};

struct DeviceEntry
{
    DeviceKey   key;
    std::string label;
    bool        selected;
};

class EffectEngine
{
public:
    explicit EffectEngine(OpenRGBPluginAPIInterface* api);
    ~EffectEngine();

    /*-----------------------------------------------------*\
    | Run control                                           |
    \*-----------------------------------------------------*/
    void                        start();
    void                        stop();
    bool                        isRunning() const   { return running.load(); }

    /*-----------------------------------------------------*\
    | Configuration                                         |
    \*-----------------------------------------------------*/
    int                         effectIndex() const;
    void                        setEffectIndex(int idx);
    int                         speed() const;
    void                        setSpeed(int value);            /* 1 - 100, 50 = normal */
    int                         brightness() const;
    void                        setBrightness(int value);       /* 0 - 100              */
    int                         fps() const;
    void                        setFps(int value);              /* 5 - 60               */
    bool                        reverseStrips() const;
    void                        setReverseStrips(bool value);
    bool                        autoStart() const;
    void                        setAutoStart(bool value);

    xfx::ParamValues            params(int effect) const;
    void                        setParam(int effect, const std::string& key, float value);
    void                        setParamColor(int effect, const std::string& key, RGBColor value);
    void                        resetParams(int effect);

    /*-----------------------------------------------------*\
    | Devices                                               |
    \*-----------------------------------------------------*/
    std::vector<DeviceEntry>    devices() const;
    void                        setDeviceSelected(const DeviceKey& key, bool selected);
    void                        setAllSelected(bool selected);
    void                        refreshControllers();           /* re-read the device list from OpenRGB */
    void                        dropControllers();              /* forget all controller pointers       */

    /*-----------------------------------------------------*\
    | Persistence                                           |
    \*-----------------------------------------------------*/
    nlohmann::json              toJson() const;
    void                        fromJson(const nlohmann::json& j);

    static float                speedMultiplier(int speed);

private:
    struct Target
    {
        RGBControllerInterface*                     device = nullptr;
        int                                         w = 1;
        int                                         h = 1;
        std::vector<std::pair<unsigned int, int>>   leds;       /* (device LED index, canvas cell) */
        xfx::Canvas                                 canvas;
        std::unique_ptr<xfx::Effect>                effect;
    };

    void                        loop();
    void                        rebuildTargets();               /* call with mutex held */
    static DeviceKey            keyOf(RGBControllerInterface* controller);

    OpenRGBPluginAPIInterface*              api;

    mutable std::mutex                      mtx;
    std::vector<RGBControllerInterface*>    controllers;
    std::set<DeviceKey>                     selected;
    bool                                    selectionInitialized = false;
    std::vector<Target>                     targets;
    std::vector<RGBControllerInterface*>    activeDevices;
    std::set<RGBControllerInterface*>       customModeSet;
    bool                                    targetsDirty = true;

    int                                     effectIdx   = 0;
    int                                     speedValue  = 50;
    int                                     brightValue = 100;
    int                                     fpsValue    = 30;
    bool                                    reverse     = false;
    bool                                    autostart   = false;
    std::vector<xfx::ParamValues>           paramSets;

    std::atomic<bool>                       running { false };
    std::thread                             worker;
    std::mutex                              wakeMtx;
    std::condition_variable                 wakeCv;
};
