/*---------------------------------------------------------*\
| EffectUtil.h                                              |
|                                                           |
|   Small helpers shared by the effect packs                |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "EffectCore.h"

namespace xfx
{

constexpr float PI_F  = 3.14159265f;
constexpr float TAU_F = 6.28318531f;

inline float fractf(float x)                        { return x - std::floor(x); }
inline float gaussf(float x, float mu, float s)     { float d = x - mu; return std::exp(-(d * d) / (2.0f * s * s)); }

/* Per-frame decay normalized to 30 fps */
inline float keep30(float k, float dt)              { return std::pow(k, std::max(dt, 0.0f) * 30.0f); }

inline Color white()                                { return Color(1.0f, 1.0f, 1.0f); }

/* Clamped gradient through the stops, t in 0..1 */
inline Color gradient(const std::vector<Color>& stops, float t)
{
    if(stops.empty())     return Color();
    if(stops.size() == 1) return stops[0];
    t       = clamp01(t);
    float f = t * (float)(stops.size() - 1);
    int   i = std::min((int)f, (int)stops.size() - 2);
    return mix(stops[i], stops[i + 1], f - (float)i);
}

/* Looping gradient, t wraps */
inline Color gradientLoop(const std::vector<Color>& stops, float t)
{
    if(stops.empty()) return Color();
    int   n = (int)stops.size();
    float f = fractf(t) * (float)n;
    int   i = (int)f % n;
    return mix(stops[i], stops[(i + 1) % n], f - std::floor(f));
}

/* Soft dot, max-blended */
inline void splat(Canvas& c, float x, float y, const Color& col, float radius = 0.7f)
{
    int   r  = (int)std::ceil(radius * 2.5f);
    int   x0 = std::max(0, (int)std::floor(x) - r), x1 = std::min(c.width()  - 1, (int)std::ceil(x) + r);
    int   y0 = std::max(0, (int)std::floor(y) - r), y1 = std::min(c.height() - 1, (int)std::ceil(y) + r);
    float r2 = radius * radius;
    for(int yy = y0; yy <= y1; yy++)
    {
        for(int xx = x0; xx <= x1; xx++)
        {
            float d2 = (xx - x) * (xx - x) + (yy - y) * (yy - y);
            c.at(xx, yy) = maxColor(c.at(xx, yy), col * std::exp(-d2 / r2));
        }
    }
}

/* Centered, aspect-correct coordinates: roughly -0.5 .. 0.5 on the long side */
inline void centered(int x, int y, int W, int H, float& px, float& py)
{
    float M = (float)std::max(W, H);
    px = ((float)x - (W - 1) * 0.5f) / M;
    py = ((float)y - (H - 1) * 0.5f) / M;
}

inline float uCoord(int x, int W)                   { return (x + 0.5f) / (float)W; }

/* Build an EffectInfo in one line */
template<class T>
EffectInfo makeEffect(const char* id, const char* name, const char* desc, std::vector<ParamDef> params,
                      bool verticalStrips = false, bool usesSpeed = true)
{
    EffectInfo e;
    e.id             = id;
    e.name           = name;
    e.description    = desc;
    e.params         = std::move(params);
    e.verticalStrips = verticalStrips;
    e.usesSpeed      = usesSpeed;
    e.create         = []() { return std::unique_ptr<Effect>(new T()); };
    return e;
}

}
