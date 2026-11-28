/*---------------------------------------------------------*\
| EffectCore.h                                              |
|                                                           |
|   Shared types for OpenRGB Extra Effects: colors, the     |
|   per-zone canvas, effect parameters and the Effect base  |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "RGBControllerInterface.h"

namespace xfx
{

/*---------------------------------------------------------*\
| Floating point color, 0.0 - 1.0 per channel               |
\*---------------------------------------------------------*/
struct Color
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;

    Color() = default;
    Color(float r_, float g_, float b_) : r(r_), g(g_), b(b_) {}

    Color operator+(const Color& o) const { return Color(r + o.r, g + o.g, b + o.b); }
    Color operator*(float s)        const { return Color(r * s, g * s, b * s); }
    Color& operator+=(const Color& o)     { r += o.r; g += o.g; b += o.b; return *this; }
};

inline float clamp01(float v)               { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float lerpf(float a, float b, float t){ return a + (b - a) * t; }

inline float smoothstep(float e0, float e1, float x)
{
    float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

inline Color mix(const Color& a, const Color& b, float t)
{
    return Color(lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t));
}

inline Color maxColor(const Color& a, const Color& b)
{
    return Color(std::max(a.r, b.r), std::max(a.g, b.g), std::max(a.b, b.b));
}

inline Color fromRGB(RGBColor c)
{
    return Color(RGBGetRValue(c) / 255.0f, RGBGetGValue(c) / 255.0f, RGBGetBValue(c) / 255.0f);
}

inline RGBColor toRGB(const Color& c)
{
    unsigned int r = (unsigned int)std::lround(clamp01(c.r) * 255.0f);
    unsigned int g = (unsigned int)std::lround(clamp01(c.g) * 255.0f);
    unsigned int b = (unsigned int)std::lround(clamp01(c.b) * 255.0f);
    return ToRGBColor(r, g, b);
}

Color hsv(float h, float s, float v);       /* h in 0..1 (wraps)          */

/*---------------------------------------------------------*\
| Smooth value noise (deterministic, seedable)              |
\*---------------------------------------------------------*/
float noise1(float x, int seed = 0);
float noise2(float x, float y, int seed = 0);
float noise3(float x, float y, float z, int seed = 0);
float fbm3(float x, float y, float z, int octaves, int seed = 0);

/*---------------------------------------------------------*\
| Canvas: one per zone, persists between frames so effects  |
| can keep trails.  (0,0) is the top-left cell.             |
\*---------------------------------------------------------*/
class Canvas
{
public:
    void            resize(int w, int h)            { W = std::max(w, 1); H = std::max(h, 1); px.assign((size_t)W * H, Color()); }
    int             width()  const                  { return W; }
    int             height() const                  { return H; }
    Color&          at(int x, int y)                { return px[(size_t)y * W + x]; }
    const Color&    at(int x, int y) const          { return px[(size_t)y * W + x]; }
    bool            inside(int x, int y) const      { return x >= 0 && y >= 0 && x < W && y < H; }
    void            fill(const Color& c)            { std::fill(px.begin(), px.end(), c); }
    void            scale(float s)                  { for(Color& c : px) c = c * s; }
    std::vector<Color>& pixels()                    { return px; }

private:
    int                 W = 1;
    int                 H = 1;
    std::vector<Color>  px = std::vector<Color>(1);
};

/*---------------------------------------------------------*\
| Effect parameters                                         |
\*---------------------------------------------------------*/
enum class ParamType
{
    Slider,         /* integer slider min..max                */
    Color,          /* color picker                           */
    Toggle,         /* checkbox, 0 or 1                       */
    Choice          /* combo box, index into choices          */
};

struct ParamDef
{
    std::string                 key;
    std::string                 label;
    ParamType                   type        = ParamType::Slider;
    float                       min         = 0.0f;
    float                       max         = 100.0f;
    float                       def         = 50.0f;
    RGBColor                    defColor    = 0;
    std::vector<std::string>    choices;
    std::string                 tooltip;

    static ParamDef slider(std::string k, std::string l, float mn, float mx, float d, std::string tip = "")
    {
        ParamDef p; p.key = k; p.label = l; p.type = ParamType::Slider; p.min = mn; p.max = mx; p.def = d; p.tooltip = tip; return p;
    }
    static ParamDef color(std::string k, std::string l, unsigned int r, unsigned int g, unsigned int b, std::string tip = "")
    {
        ParamDef p; p.key = k; p.label = l; p.type = ParamType::Color; p.defColor = ToRGBColor(r, g, b); p.tooltip = tip; return p;
    }
    static ParamDef toggle(std::string k, std::string l, bool d, std::string tip = "")
    {
        ParamDef p; p.key = k; p.label = l; p.type = ParamType::Toggle; p.min = 0; p.max = 1; p.def = d ? 1.0f : 0.0f; p.tooltip = tip; return p;
    }
    static ParamDef choice(std::string k, std::string l, std::vector<std::string> c, int d, std::string tip = "")
    {
        ParamDef p; p.key = k; p.label = l; p.type = ParamType::Choice; p.choices = c; p.min = 0; p.max = (float)c.size() - 1; p.def = (float)d; p.tooltip = tip; return p;
    }
};

struct ParamValues
{
    std::map<std::string, float>    num;
    std::map<std::string, RGBColor> col;

    float   get(const std::string& k, float fallback = 0.0f) const
    {
        auto it = num.find(k);
        return it == num.end() ? fallback : it->second;
    }
    int     choice(const std::string& k) const  { return (int)std::lround(get(k)); }
    bool    flag(const std::string& k) const    { return get(k) > 0.5f; }
    Color   color(const std::string& k) const
    {
        auto it = col.find(k);
        return it == col.end() ? Color(1, 1, 1) : fromRGB(it->second);
    }
};

/*---------------------------------------------------------*\
| Per-frame timing.  'time' and 'dt' are scaled by the      |
| global speed slider; 'realTime'/'realDt' are not.         |
\*---------------------------------------------------------*/
struct FrameInfo
{
    double  time     = 0.0;
    float   dt       = 0.0f;
    double  realTime = 0.0;
    float   realDt   = 0.0f;
};

/*---------------------------------------------------------*\
| Effect base.  One instance is created per zone so effects |
| can keep their own state (balls, drops, meteors...).      |
\*---------------------------------------------------------*/
class Effect
{
public:
    explicit Effect(uint32_t seed = 0) : rng(seed ? seed : std::random_device{}()) {}
    virtual ~Effect() = default;

    /* Called whenever the zone geometry changes (and before the first frame) */
    virtual void    reset(int w, int h)     { W = std::max(w, 1); H = std::max(h, 1); }

    virtual void    render(const FrameInfo& f, const ParamValues& p, Canvas& c) = 0;

protected:
    float           rand01()                { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng); }
    float           randRange(float a, float b) { return a + (b - a) * rand01(); }
    int             randInt(int a, int b)   { return std::uniform_int_distribution<int>(a, b)(rng); }

    /* Converts a per-second rate into a spawn count for this frame */
    int             spawnCount(float perSecond, float dt);

    int             W = 1;
    int             H = 1;
    std::mt19937    rng;
};

/*---------------------------------------------------------*\
| Effect registry                                           |
\*---------------------------------------------------------*/
struct EffectInfo
{
    std::string                             id;
    std::string                             name;
    std::string                             description;
    bool                                    verticalStrips  = false;   /* map linear zones as 1 x N column */
    bool                                    usesSpeed       = true;    /* global speed slider applies       */
    std::vector<ParamDef>                   params;
    std::function<std::unique_ptr<Effect>()> create;
};

const std::vector<EffectInfo>&  registry();
void                            registerPackA(std::vector<EffectInfo>& list);
void                            registerPackB(std::vector<EffectInfo>& list);
void                            registerPackC(std::vector<EffectInfo>& list);
void                            registerPackD(std::vector<EffectInfo>& list);
int                             findEffect(const std::string& id);
ParamValues                     defaultParams(const EffectInfo& info);

}
