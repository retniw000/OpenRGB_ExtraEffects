/*---------------------------------------------------------*\
| EffectEngine.cpp                                          |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "EffectEngine.h"

#include <chrono>
#include <cstdio>

#include "OpenRGBPluginInterface.h"

using json = nlohmann::json;

static const unsigned int NO_LED = 0xFFFFFFFF;

EffectEngine::EffectEngine(OpenRGBPluginAPIInterface* api_ptr) : api(api_ptr)
{
    for(const xfx::EffectInfo& info : xfx::registry())
    {
        paramSets.push_back(xfx::defaultParams(info));
    }
}

EffectEngine::~EffectEngine()
{
    stop();
}

/*=========================================================*\
| Run control                                               |
\*=========================================================*/
void EffectEngine::start()
{
    if(running.exchange(true))
    {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mtx);
        customModeSet.clear();
        targetsDirty = true;
    }

    worker = std::thread(&EffectEngine::loop, this);
}

void EffectEngine::stop()
{
    if(!running.exchange(false))
    {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(wakeMtx);
    }
    wakeCv.notify_all();

    if(worker.joinable())
    {
        worker.join();
    }
}

float EffectEngine::speedMultiplier(int speed)
{
    /* 1 -> ~0.25x, 50 -> 1x, 100 -> 4x */
    return std::pow(2.0f, (float)(speed - 50) / 25.0f);
}

void EffectEngine::loop()
{
    using clock = std::chrono::steady_clock;

    clock::time_point last       = clock::now();
    double            scaledTime = 0.0;
    double            realTime   = 0.0;

    while(running.load())
    {
        clock::time_point frameStart = clock::now();
        float realDt = std::chrono::duration<float>(frameStart - last).count();
        realDt       = std::min(std::max(realDt, 0.0f), 0.25f);
        last         = frameStart;
        int  fpsNow  = 30;

        {
            std::lock_guard<std::mutex> lock(mtx);

            if(targetsDirty)
            {
                rebuildTargets();
            }

            const std::vector<xfx::EffectInfo>& reg = xfx::registry();
            const xfx::EffectInfo& info = reg[effectIdx];

            float mult  = info.usesSpeed ? speedMultiplier(speedValue) : 1.0f;
            float dt    = realDt * mult;
            scaledTime += dt;
            realTime   += realDt;

            xfx::FrameInfo frame;
            frame.time     = scaledTime;
            frame.dt       = dt;
            frame.realTime = realTime;
            frame.realDt   = realDt;

            const xfx::ParamValues& pv = paramSets[effectIdx];
            float bright = brightValue / 100.0f;

            for(RGBControllerInterface* dev : activeDevices)
            {
                if(customModeSet.insert(dev).second)
                {
                    dev->SetCustomMode();
                }
            }

            for(Target& t : targets)
            {
                t.effect->render(frame, pv, t.canvas);

                std::vector<xfx::Color>& px = t.canvas.pixels();
                for(const std::pair<unsigned int, int>& led : t.leds)
                {
                    t.device->SetColor(led.first, xfx::toRGB(px[led.second] * bright));
                }
            }

            for(RGBControllerInterface* dev : activeDevices)
            {
                dev->UpdateLEDs();
            }

            fpsNow = fpsValue;
        }

        clock::time_point next = frameStart + std::chrono::microseconds(1000000 / std::max(fpsNow, 1));
        std::unique_lock<std::mutex> wl(wakeMtx);
        wakeCv.wait_until(wl, next, [this]{ return !running.load(); });
    }
}

/*=========================================================*\
| Zone mapping                                              |
\*=========================================================*/
DeviceKey EffectEngine::keyOf(RGBControllerInterface* controller)
{
    DeviceKey k;
    k.name     = controller->GetName();
    k.location = controller->GetLocation();
    return k;
}

void EffectEngine::rebuildTargets()
{
    targets.clear();
    activeDevices.clear();
    targetsDirty = false;

    const xfx::EffectInfo& info = xfx::registry()[effectIdx];

    for(RGBControllerInterface* dev : controllers)
    {
        if(selected.find(keyOf(dev)) == selected.end())
        {
            continue;
        }

        bool used = false;

        for(unsigned int z = 0; z < dev->GetZoneCount(); z++)
        {
            unsigned int count = dev->GetZoneLEDsCount(z);
            if(count == 0)
            {
                continue;
            }

            unsigned int start = dev->GetZoneStartIndex(z);
            zone_type    type  = dev->GetZoneType(z);

            Target t;
            t.device = dev;

            bool isMatrix = (type == ZONE_TYPE_MATRIX || type == ZONE_TYPE_MATRIX_LOOP_X || type == ZONE_TYPE_MATRIX_LOOP_Y);

            if(isMatrix)
            {
                matrix_map_type map = dev->GetZoneMatrixMap(z);

                if(map.width > 0 && map.height > 0 && map.map.size() >= (size_t)map.width * map.height)
                {
                    t.w = (int)map.width;
                    t.h = (int)map.height;

                    for(unsigned int y = 0; y < map.height; y++)
                    {
                        for(unsigned int x = 0; x < map.width; x++)
                        {
                            unsigned int v = map.map[y * map.width + x];
                            if(v != NO_LED && v < count)
                            {
                                t.leds.push_back({ start + v, (int)(y * map.width + x) });
                            }
                        }
                    }
                }
            }

            if(t.leds.empty())
            {
                /* Linear, single, segmented, or a matrix without a usable map */
                if(count == 1)               { t.w = 1;          t.h = 1;          }
                else if(info.verticalStrips) { t.w = 1;          t.h = (int)count; }
                else                         { t.w = (int)count; t.h = 1;          }

                for(unsigned int i = 0; i < count; i++)
                {
                    int cell = reverse ? (int)(count - 1 - i) : (int)i;
                    t.leds.push_back({ start + i, cell });
                }
            }

            t.canvas.resize(t.w, t.h);
            t.effect = info.create();
            t.effect->reset(t.w, t.h);

            targets.push_back(std::move(t));
            used = true;
        }

        if(used)
        {
            activeDevices.push_back(dev);
        }
    }
}

/*=========================================================*\
| Configuration                                             |
\*=========================================================*/
int EffectEngine::effectIndex() const
{
    std::lock_guard<std::mutex> lock(mtx);
    return effectIdx;
}

void EffectEngine::setEffectIndex(int idx)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(idx >= 0 && idx < (int)xfx::registry().size() && idx != effectIdx)
    {
        effectIdx    = idx;
        targetsDirty = true;
    }
}

int EffectEngine::speed() const                 { std::lock_guard<std::mutex> l(mtx); return speedValue;  }
int EffectEngine::brightness() const            { std::lock_guard<std::mutex> l(mtx); return brightValue; }
int EffectEngine::fps() const                   { std::lock_guard<std::mutex> l(mtx); return fpsValue;    }
bool EffectEngine::reverseStrips() const        { std::lock_guard<std::mutex> l(mtx); return reverse;     }
bool EffectEngine::autoStart() const            { std::lock_guard<std::mutex> l(mtx); return autostart;   }

void EffectEngine::setSpeed(int v)              { std::lock_guard<std::mutex> l(mtx); speedValue  = std::max(1, std::min(100, v)); }
void EffectEngine::setBrightness(int v)         { std::lock_guard<std::mutex> l(mtx); brightValue = std::max(0, std::min(100, v)); }
void EffectEngine::setFps(int v)                { std::lock_guard<std::mutex> l(mtx); fpsValue    = std::max(5, std::min(60, v));  }
void EffectEngine::setAutoStart(bool v)         { std::lock_guard<std::mutex> l(mtx); autostart   = v; }

void EffectEngine::setReverseStrips(bool v)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(v != reverse)
    {
        reverse      = v;
        targetsDirty = true;
    }
}

xfx::ParamValues EffectEngine::params(int effect) const
{
    std::lock_guard<std::mutex> lock(mtx);
    if(effect < 0 || effect >= (int)paramSets.size())
    {
        return xfx::ParamValues();
    }
    return paramSets[effect];
}

void EffectEngine::setParam(int effect, const std::string& key, float value)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(effect >= 0 && effect < (int)paramSets.size())
    {
        paramSets[effect].num[key] = value;
    }
}

void EffectEngine::setParamColor(int effect, const std::string& key, RGBColor value)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(effect >= 0 && effect < (int)paramSets.size())
    {
        paramSets[effect].col[key] = value;
    }
}

void EffectEngine::resetParams(int effect)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(effect >= 0 && effect < (int)paramSets.size())
    {
        paramSets[effect] = xfx::defaultParams(xfx::registry()[effect]);
    }
}

/*=========================================================*\
| Devices                                                   |
\*=========================================================*/
std::vector<DeviceEntry> EffectEngine::devices() const
{
    std::lock_guard<std::mutex> lock(mtx);
    std::vector<DeviceEntry> list;

    for(RGBControllerInterface* dev : controllers)
    {
        DeviceEntry e;
        e.key      = keyOf(dev);
        e.label    = dev->GetDisplayName();
        if(e.label.empty())
        {
            e.label = e.key.name;
        }
        e.selected = selected.find(e.key) != selected.end();
        list.push_back(e);
    }
    return list;
}

void EffectEngine::setDeviceSelected(const DeviceKey& key, bool sel)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(sel) selected.insert(key);
    else    selected.erase(key);
    selectionInitialized = true;
    targetsDirty         = true;
}

void EffectEngine::setAllSelected(bool sel)
{
    std::lock_guard<std::mutex> lock(mtx);
    if(!sel)
    {
        selected.clear();
    }
    else
    {
        for(RGBControllerInterface* dev : controllers)
        {
            selected.insert(keyOf(dev));
        }
    }
    selectionInitialized = true;
    targetsDirty         = true;
}

void EffectEngine::refreshControllers()
{
    std::vector<RGBControllerInterface*> fresh;
    if(api != nullptr)
    {
        fresh = api->GetRGBControllers();
    }

    std::lock_guard<std::mutex> lock(mtx);
    controllers = fresh;

    /* First run: select every device so Start does something useful */
    if(!selectionInitialized && !controllers.empty())
    {
        for(RGBControllerInterface* dev : controllers)
        {
            selected.insert(keyOf(dev));
        }
        selectionInitialized = true;
    }

    /* Pointers may have been reused by new controllers, so re-apply Direct mode */
    customModeSet.clear();
    targetsDirty = true;
}

void EffectEngine::dropControllers()
{
    std::lock_guard<std::mutex> lock(mtx);
    controllers.clear();
    targets.clear();
    activeDevices.clear();
    customModeSet.clear();
    targetsDirty = true;
}

/*=========================================================*\
| Persistence                                               |
\*=========================================================*/
static std::string colorToHex(RGBColor c)
{
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", RGBGetRValue(c), RGBGetGValue(c), RGBGetBValue(c));
    return buf;
}

static bool hexToColor(const std::string& s, RGBColor& out)
{
    unsigned int r, g, b;
    if(s.size() == 7 && s[0] == '#' && std::sscanf(s.c_str() + 1, "%02x%02x%02x", &r, &g, &b) == 3)
    {
        out = ToRGBColor(r, g, b);
        return true;
    }
    return false;
}

json EffectEngine::toJson() const
{
    std::lock_guard<std::mutex> lock(mtx);
    const std::vector<xfx::EffectInfo>& reg = xfx::registry();

    json j;
    j["version"]               = 1;
    j["effect"]                = reg[effectIdx].id;
    j["speed"]                 = speedValue;
    j["brightness"]            = brightValue;
    j["fps"]                   = fpsValue;
    j["reverse_strips"]        = reverse;
    j["autostart"]             = autostart;
    j["selection_initialized"] = selectionInitialized;

    j["devices"] = json::array();
    for(const DeviceKey& k : selected)
    {
        j["devices"].push_back({ { "name", k.name }, { "location", k.location } });
    }

    json params = json::object();
    for(size_t i = 0; i < reg.size(); i++)
    {
        json pj = json::object();
        for(const xfx::ParamDef& d : reg[i].params)
        {
            if(d.type == xfx::ParamType::Color)
            {
                auto it = paramSets[i].col.find(d.key);
                if(it != paramSets[i].col.end()) pj[d.key] = colorToHex(it->second);
            }
            else
            {
                auto it = paramSets[i].num.find(d.key);
                if(it != paramSets[i].num.end()) pj[d.key] = it->second;
            }
        }
        params[reg[i].id] = pj;
    }
    j["params"] = params;

    return j;
}

void EffectEngine::fromJson(const json& j)
{
    if(!j.is_object())
    {
        return;
    }

    std::lock_guard<std::mutex> lock(mtx);
    const std::vector<xfx::EffectInfo>& reg = xfx::registry();

    try
    {
        if(j.contains("effect") && j["effect"].is_string())
        {
            int idx = xfx::findEffect(j["effect"].get<std::string>());
            if(idx >= 0) effectIdx = idx;
        }
        if(j.contains("speed")          && j["speed"].is_number())          speedValue  = std::max(1, std::min(100, j["speed"].get<int>()));
        if(j.contains("brightness")     && j["brightness"].is_number())     brightValue = std::max(0, std::min(100, j["brightness"].get<int>()));
        if(j.contains("fps")            && j["fps"].is_number())            fpsValue    = std::max(5, std::min(60,  j["fps"].get<int>()));
        if(j.contains("reverse_strips") && j["reverse_strips"].is_boolean()) reverse    = j["reverse_strips"].get<bool>();
        if(j.contains("autostart")      && j["autostart"].is_boolean())     autostart   = j["autostart"].get<bool>();
        if(j.contains("selection_initialized") && j["selection_initialized"].is_boolean())
        {
            selectionInitialized = j["selection_initialized"].get<bool>();
        }

        if(j.contains("devices") && j["devices"].is_array())
        {
            selected.clear();
            for(const json& d : j["devices"])
            {
                if(d.is_object() && d.contains("name") && d["name"].is_string())
                {
                    DeviceKey k;
                    k.name     = d["name"].get<std::string>();
                    k.location = (d.contains("location") && d["location"].is_string()) ? d["location"].get<std::string>() : "";
                    selected.insert(k);
                }
            }
            selectionInitialized = true;
        }

        if(j.contains("params") && j["params"].is_object())
        {
            const json& params = j["params"];
            for(size_t i = 0; i < reg.size(); i++)
            {
                if(!params.contains(reg[i].id) || !params[reg[i].id].is_object()) continue;
                const json& pj = params[reg[i].id];

                for(const xfx::ParamDef& d : reg[i].params)
                {
                    if(!pj.contains(d.key)) continue;

                    if(d.type == xfx::ParamType::Color)
                    {
                        RGBColor c;
                        if(pj[d.key].is_string() && hexToColor(pj[d.key].get<std::string>(), c))
                        {
                            paramSets[i].col[d.key] = c;
                        }
                    }
                    else if(pj[d.key].is_number())
                    {
                        float v = pj[d.key].get<float>();
                        paramSets[i].num[d.key] = std::max(d.min, std::min(d.max, v));
                    }
                }
            }
        }
    }
    catch(const std::exception&)
    {
        /* Ignore malformed settings, keep whatever was parsed */
    }

    targetsDirty = true;
}
