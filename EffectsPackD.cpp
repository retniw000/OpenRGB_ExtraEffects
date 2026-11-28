/*---------------------------------------------------------*\
| EffectsPackD.cpp                                          |
|                                                           |
|   Waterfall, Checkerboard, Pixel Dissolve, Loading Bar,   |
|   Thermal, Pendulum Wave, Galaxy Swirl, Christmas Lights, |
|   Glitch, Neon Sign                                       |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "EffectUtil.h"

namespace xfx
{
namespace
{

/*=========================================================*\
| Waterfall                                                 |
\*=========================================================*/
class WaterfallEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color water = p.color("color");
        Color light = p.color("highlight");
        float streak = 0.3f + p.get("streaks", 50) / 100.0f * 1.2f;
        bool  mist  = p.flag("mist");
        float t     = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float v   = (y + 0.5f) / H;
                float n   = fbm3(x * streak, y * 0.25f - t * 2.0f, t * 0.2f, 3, 71);
                Color col = mix(water, light, smoothstep(0.45f, 0.75f, n));
                if(mist && v > 0.8f)
                {
                    float m = (v - 0.8f) / 0.2f * noise3(x * 1.7f, y * 1.7f, t * 3.0f, 72);
                    col = mix(col, white(), clamp01(m * 0.8f));
                }
                c.at(x, y) = col;
            }
        }
    }
};

/*=========================================================*\
| Checkerboard                                              |
\*=========================================================*/
class CheckerboardEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   n    = std::max(1, (int)std::lround(p.get("size", 2)));
        Color a    = p.color("color_a");
        Color b    = p.color("color_b");
        int   mode = p.choice("mode");
        float t    = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float xs  = (mode == 1) ? (float)x + t * 3.0f : (float)x;
                int   cx  = (int)std::floor(xs / n);
                int   cy  = (H > 1) ? y / n : 0;
                bool  par = ((cx + cy) % 2 + 2) % 2 == 1;
                float m;
                if(mode == 2)
                {
                    float px, py;
                    centered(x, y, W, H, px, py);
                    m = 0.5f + 0.5f * std::sin(t * 2.0f - std::sqrt(px * px + py * py) * 20.0f);
                }
                else if(mode == 1)
                {
                    m = 1.0f;
                }
                else
                {
                    m = 0.5f + 0.5f * std::sin(t * 1.5f);
                }
                c.at(x, y) = par ? mix(b, a, m) : mix(a, b, m);
            }
        }
    }
};

/*=========================================================*\
| Pixel Dissolve                                            |
\*=========================================================*/
class DissolveEffect : public Effect
{
    std::vector<float> thr;
    long long          cycle = -1;

public:
    void reset(int w, int h) override { Effect::reset(w, h); thr.assign((size_t)W * H, 0.0f); cycle = -1; }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   mode = p.choice("color_mode");
        Color a    = p.color("color_a");
        Color b    = p.color("color_b");
        bool  soft = p.flag("soft");
        float hold = p.get("hold", 30) / 100.0f * 2.0f;
        float t    = (float)f.time;

        float period = 2.0f + hold;
        long long k  = (long long)std::floor(t / period);
        float prog   = std::min(1.0f, (t - k * period) / 2.0f);

        if(k != cycle)
        {
            cycle = k;
            for(float& v : thr) v = rand01();
        }

        auto colorFor = [&](long long idx) -> Color
        {
            if(mode == 1) return ((idx % 2) + 2) % 2 ? b : a;
            return hsv((float)idx * 0.618f, 1.0f, 1.0f);
        };
        Color oldC = colorFor(k - 1), newC = colorFor(k);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float r = thr[(size_t)y * W + x];
                float m = soft ? smoothstep(r - 0.05f, r + 0.05f, prog * 1.1f) : (prog > r ? 1.0f : 0.0f);
                c.at(x, y) = mix(oldC, newC, m);
            }
        }
    }
};

/*=========================================================*\
| Loading Bar                                               |
\*=========================================================*/
class LoadingBarEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float dur     = std::max(1.0f, p.get("duration", 5));
        Color bar     = p.color("color");
        Color empty   = p.color("empty");
        Color done    = p.color("done");
        bool  shimmer = p.flag("shimmer");
        float t       = (float)f.time;

        float cycle = dur + 1.1f;
        float local = std::fmod(t, cycle);

        for(int x = 0; x < W; x++)
        {
            Color col;
            if(local < dur)
            {
                float q    = local / dur;
                float prog = 1.0f - std::pow(1.0f - q, 1.6f);
                float fill = prog * W;
                float k    = clamp01(fill - (float)x);
                col = mix(empty, bar, k);
                if(shimmer && k > 0.0f)
                {
                    float sh = fractf(t * 0.8f) * std::max(fill, 1.0f);
                    col = col + white() * (0.4f * std::exp(-((x - sh) * (x - sh)) / 2.0f) * k);
                }
            }
            else if(local < dur + 0.8f)
            {
                float d = local - dur;
                col = done * (0.6f + 0.4f * std::cos(d * TAU_F * 2.5f));
            }
            else
            {
                col = empty;
            }
            for(int y = 0; y < H; y++) c.at(x, y) = col;
        }
    }
};

/*=========================================================*\
| Thermal                                                   |
\*=========================================================*/
class ThermalEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        static const std::vector<Color> pal = { Color(0,0,0), Color(0,0,0.5f), Color(0.5f,0,0.6f), Color(0.9f,0,0.2f),
                                                Color(1,0.5f,0), Color(1,0.95f,0.2f), Color(1,1,1) };
        float scale    = 0.5f + p.get("scale", 50) / 100.0f * 4.0f;
        float contrast = 0.5f + p.get("contrast", 50) / 100.0f * 1.5f;
        float t        = (float)f.time;
        float M        = (float)std::max(W, H);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float n = fbm3(x / M * scale * 2.0f, y / M * scale * 2.0f, t * 0.25f, 3, 81);
                c.at(x, y) = gradient(pal, clamp01(0.5f + (n - 0.5f) * 2.0f * contrast));
            }
        }
    }
};

/*=========================================================*\
| Pendulum Wave                                             |
\*=========================================================*/
class PendulumEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float T      = std::max(5.0f, p.get("cycle", 30));
        int   mode   = p.choice("color_mode");
        Color custom = p.color("color");
        float trail  = p.get("trail", 30) / 100.0f;
        float t      = (float)f.time;

        if(H > 1)
        {
            if(trail > 0.0f) c.scale(keep30(0.4f + 0.5f * trail, f.dt));
            else             c.fill(Color());
        }

        for(int x = 0; x < W; x++)
        {
            float fr  = (20.0f + (float)x) / T;
            float s   = std::sin(TAU_F * fr * t);
            Color col = (mode == 1) ? custom : hsv((float)x / std::max(W, 1), 1.0f, 1.0f);

            if(H > 1)
            {
                float yp = (H - 1) * (0.5f + 0.5f * s);
                for(int y = 0; y < H; y++)
                {
                    float k = std::exp(-((y - yp) * (y - yp)) / 0.4f);
                    c.at(x, y) = maxColor(c.at(x, y), col * k);
                }
            }
            else
            {
                float b = 0.5f + 0.5f * s;
                c.at(x, 0) = col * (b * b);
            }
        }
    }
};

/*=========================================================*\
| Galaxy Swirl                                              |
\*=========================================================*/
class GalaxyEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float arms  = std::max(1.0f, std::round(p.get("arms", 2)));
        float twist = 1.0f + p.get("twist", 50) / 100.0f * 5.0f;
        Color armC  = p.color("arm_color");
        Color coreC = p.color("core_color");
        bool  stars = p.flag("stars");
        float t     = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float px, py;
                centered(x, y, W, H, px, py);
                float r    = std::sqrt(px * px + py * py) * 2.0f;
                float a    = std::atan2(py, px);
                float s    = a * arms + std::log(r + 0.05f) * twist - t * 0.6f;
                float armV = std::pow(0.5f + 0.5f * std::cos(s), 3.0f) * std::exp(-r * 2.2f) * 1.6f;
                float core = std::exp(-r * r * 30.0f);
                Color col  = armC * armV + coreC * core;
                if(stars && noise3((float)x, (float)y, 0.0f, 77) > 0.88f)
                {
                    col = maxColor(col, white() * (0.3f + 0.3f * std::sin(t * 3.0f + x * 1.3f + y * 2.1f)));
                }
                c.at(x, y) = col;
            }
        }
    }
};

/*=========================================================*\
| Christmas Lights                                          |
\*=========================================================*/
class ChristmasEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        static const std::vector<Color> classic  = { Color(1,0,0), Color(0,0.8f,0), Color(0,0.2f,1), Color(1,0.65f,0), Color(0.8f,0,0.6f) };
        static const std::vector<Color> redGreen = { Color(1,0,0), Color(0,0.8f,0) };
        static const std::vector<Color> warm     = { Color(1,0.72f,0.35f) };

        int   mode    = p.choice("mode");
        int   palIdx  = p.choice("palette");
        int   spacing = std::max(1, (int)std::lround(p.get("spacing", 1)));
        float t       = (float)f.time;

        const std::vector<Color>& pal = (palIdx == 1) ? redGreen : (palIdx == 2 ? warm : classic);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                int i = x + y * 2;
                if(spacing > 1 && (i % spacing) != 0) { c.at(x, y) = Color(); continue; }
                int bulb = i / spacing;

                float b;
                switch(mode)
                {
                    case 1:  b = 0.3f + 0.7f * smoothstep(0.3f, 0.7f, noise1(t * 1.2f + bulb * 3.1f, 5)); break;
                    case 2:  b = ((bulb + (int)std::floor(t * 4.0f)) % 3 == 0) ? 1.0f : 0.15f;             break;
                    case 3:  b = 0.5f + 0.5f * std::sin(t * 2.0f + (bulb % 2) * PI_F);                     break;
                    default: b = 1.0f;                                                                    break;
                }
                c.at(x, y) = pal[(size_t)bulb % pal.size()] * b;
            }
        }
    }
};

/*=========================================================*\
| Glitch                                                    |
\*=========================================================*/
class GlitchEffect : public Effect
{
    enum Kind { RowShift, Block, Split, Invert };
    struct Event { Kind kind; float life; int row, shift, x0, y0, w, h; Color c; };
    std::vector<Event> events;

    Color base(int mode, const Color& custom, float x, float y, float t)
    {
        float n = noise3(x * 0.4f, y * 0.4f, t * 0.5f, 91);
        switch(mode)
        {
            case 1:  return custom * (0.6f + 0.4f * n);
            case 2:  return Color(0.0f, 0.5f + 0.5f * n, 0.15f);
            default: return hsv((x + 0.5f) / W * 0.6f + t * 0.1f, 0.9f, 0.8f);
        }
    }

public:
    void reset(int w, int h) override { Effect::reset(w, h); events.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   mode      = p.choice("base_mode");
        Color custom    = p.color("color");
        float intensity = p.get("intensity", 50) / 100.0f;
        float t         = (float)f.time;

        if(spawnCount(intensity * 4.0f, f.dt) > 0 && events.size() < 6)
        {
            Event e{};
            e.kind  = (Kind)randInt(0, 3);
            e.life  = randRange(0.05f, 0.25f);
            e.row   = randInt(0, H - 1);
            e.shift = randInt(1, std::max(1, W / 4)) * (rand01() < 0.5f ? -1 : 1);
            e.w     = randInt(1, std::max(1, W / 3));
            e.h     = randInt(1, std::max(1, H / 2));
            e.x0    = randInt(0, std::max(0, W - e.w));
            e.y0    = randInt(0, std::max(0, H - e.h));
            e.c     = hsv(rand01(), 1.0f, 1.0f);
            events.push_back(e);
        }

        bool split = false, invert = false;
        for(const Event& e : events)
        {
            if(e.kind == Split)  split  = true;
            if(e.kind == Invert) invert = true;
        }

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                int sx = x;
                for(const Event& e : events)
                    if(e.kind == RowShift && (e.row == y || H == 1)) sx = ((sx + e.shift) % W + W) % W;

                Color col = base(mode, custom, (float)sx, (float)y, t);
                if(split)
                {
                    Color l = base(mode, custom, (float)std::max(0, sx - 1), (float)y, t);
                    Color r = base(mode, custom, (float)std::min(W - 1, sx + 1), (float)y, t);
                    col = Color(l.r, col.g, r.b);
                }
                for(const Event& e : events)
                    if(e.kind == Block && x >= e.x0 && x < e.x0 + e.w && y >= e.y0 && y < e.y0 + e.h) col = e.c;
                if(invert) col = Color(1.0f - col.r, 1.0f - col.g, 1.0f - col.b);
                c.at(x, y) = col;
            }
        }

        for(Event& e : events) e.life -= f.dt;
        events.erase(std::remove_if(events.begin(), events.end(), [](const Event& e){ return e.life <= 0.0f; }), events.end());
    }
};

/*=========================================================*\
| Neon Sign                                                 |
\*=========================================================*/
class NeonEffect : public Effect
{
    std::vector<float> onAt;     /* power-on time per segment */
    std::vector<float> deadFor;  /* remaining failure time    */
    float              clock = 0.0f;
    int                segCount = 0;

public:
    void reset(int w, int h) override { Effect::reset(w, h); onAt.clear(); deadFor.clear(); clock = 0.0f; segCount = 0; }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color a       = p.color("color_a");
        Color b       = p.color("color_b");
        bool  twoTone = p.flag("two_tone");
        int   segLen  = std::max(2, (int)std::lround(p.get("segment", 4)));
        float flicker = p.get("flicker", 30) / 100.0f;
        float rt      = (float)f.realTime;

        int segs = (W + segLen - 1) / segLen;
        if(segs != segCount)
        {
            segCount = segs;
            onAt.resize(segs);
            deadFor.assign(segs, 0.0f);
            for(float& o : onAt) o = randRange(0.1f, 1.5f);
            clock = 0.0f;
        }
        clock += f.realDt;

        std::vector<float> level(segs);
        for(int s = 0; s < segs; s++)
        {
            float lv;
            if(clock < onAt[s])
            {
                lv = (clock > onAt[s] - 0.3f && rand01() < 0.5f) ? 1.0f : 0.0f;
            }
            else
            {
                if(deadFor[s] > 0.0f)
                {
                    deadFor[s] -= f.realDt;
                    lv = (rand01() < 0.3f) ? 1.0f : 0.05f;
                }
                else
                {
                    if(rand01() < flicker * 0.02f * f.realDt) deadFor[s] = randRange(0.3f, 1.5f);
                    lv = 1.0f - flicker * 0.15f * noise1(rt * 30.0f + s * 13.0f, 93);
                }
            }
            level[s] = lv;
        }

        for(int x = 0; x < W; x++)
        {
            int   s   = x / segLen;
            bool  gap = (segLen >= 3) && (x % segLen == segLen - 1);
            Color col = (twoTone && (s % 2)) ? b : a;
            Color out = gap ? col * (0.05f * level[s]) : mix(col, white(), 0.15f) * level[s];
            for(int y = 0; y < H; y++) c.at(x, y) = out;
        }
    }
};

}

void registerPackD(std::vector<EffectInfo>& list)
{
    list.push_back(makeEffect<WaterfallEffect>("waterfall", "Waterfall",
        "Streaming water pouring downward with mist at the bottom.",
        {
            ParamDef::color ("color",     "Water",     0, 70, 200),
            ParamDef::color ("highlight", "Highlight", 170, 230, 255),
            ParamDef::slider("streaks",   "Streaks",   1, 100, 50),
            ParamDef::toggle("mist",      "Mist at bottom", true),
        }, true));

    list.push_back(makeEffect<CheckerboardEffect>("checker", "Checkerboard",
        "A two-color checker pattern that swaps, scrolls or ripples.",
        {
            ParamDef::slider("size",    "Square size", 1, 6, 2),
            ParamDef::color ("color_a", "Color A", 255, 0, 120),
            ParamDef::color ("color_b", "Color B", 0, 120, 255),
            ParamDef::choice("mode",    "Motion", { "Fade swap", "Scroll", "Ripple" }, 0),
        }));

    list.push_back(makeEffect<DissolveEffect>("dissolve", "Pixel Dissolve",
        "Random pixels switch to the next color until the whole device has changed.",
        {
            ParamDef::choice("color_mode", "Colors", { "Rainbow sequence", "Two colors" }, 0),
            ParamDef::color ("color_a",    "Color A", 255, 60, 0),
            ParamDef::color ("color_b",    "Color B", 0, 160, 255),
            ParamDef::slider("hold",       "Hold time", 0, 100, 30),
            ParamDef::toggle("soft",       "Soft pixels", true),
        }));

    list.push_back(makeEffect<LoadingBarEffect>("loading", "Loading Bar",
        "A progress bar that fills, flashes complete, then starts over.",
        {
            ParamDef::slider("duration", "Fill time (s)", 1, 20, 5),
            ParamDef::color ("color",    "Bar",      0, 200, 255),
            ParamDef::color ("empty",    "Empty",    8, 8, 20),
            ParamDef::color ("done",     "Complete", 0, 255, 100),
            ParamDef::toggle("shimmer",  "Shimmer",  true),
        }));

    list.push_back(makeEffect<ThermalEffect>("thermal", "Thermal",
        "Moving heat blobs in thermal-camera colors.",
        {
            ParamDef::slider("scale",    "Scale",    1, 100, 50),
            ParamDef::slider("contrast", "Contrast", 1, 100, 50),
        }));

    list.push_back(makeEffect<PendulumEffect>("pendulum", "Pendulum Wave",
        "Pendulums of slightly different lengths drifting in and out of sync.",
        {
            ParamDef::slider("cycle",      "Cycle length (s)", 10, 60, 30),
            ParamDef::choice("color_mode", "Colors", { "Rainbow", "Custom" }, 0),
            ParamDef::color ("color",      "Custom color", 0, 200, 255),
            ParamDef::slider("trail",      "Trail", 0, 100, 30),
        }));

    list.push_back(makeEffect<GalaxyEffect>("galaxy", "Galaxy Swirl",
        "Spiral galaxy arms rotating around a bright core, with twinkling stars.",
        {
            ParamDef::slider("arms",       "Arms",  1, 5, 2),
            ParamDef::slider("twist",      "Twist", 1, 100, 50),
            ParamDef::color ("arm_color",  "Arms",  120, 80, 255),
            ParamDef::color ("core_color", "Core",  255, 220, 180),
            ParamDef::toggle("stars",      "Stars", true),
        }));

    list.push_back(makeEffect<ChristmasEffect>("christmas", "Christmas Lights",
        "Old-school colored bulbs: steady, twinkling, chasing or fading.",
        {
            ParamDef::choice("mode",    "Mode",    { "Steady", "Twinkle", "Chase", "Alternate fade" }, 1),
            ParamDef::choice("palette", "Bulbs",   { "Classic multicolor", "Red & green", "Warm white" }, 0),
            ParamDef::slider("spacing", "Bulb spacing", 1, 3, 1),
        }));

    list.push_back(makeEffect<GlitchEffect>("glitch", "Glitch",
        "Digital glitches: shifted rows, color splits, random blocks and inversions.",
        {
            ParamDef::choice("base_mode", "Base",      { "Rainbow", "Custom color", "Terminal green" }, 0),
            ParamDef::color ("color",     "Custom color", 0, 150, 255),
            ParamDef::slider("intensity", "Intensity", 1, 100, 50),
        }));

    list.push_back(makeEffect<NeonEffect>("neon", "Neon Sign",
        "Neon tube segments that power on with a stutter, buzz, and occasionally fail.",
        {
            ParamDef::color ("color_a",  "Neon color",   255, 30, 150),
            ParamDef::color ("color_b",  "Second color", 0, 200, 255),
            ParamDef::toggle("two_tone", "Alternate colors", true),
            ParamDef::slider("segment",  "Segment length", 2, 10, 4),
            ParamDef::slider("flicker",  "Flicker",        0, 100, 30),
        }, false, false));
}

}
