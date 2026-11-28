/*---------------------------------------------------------*\
| EffectsPackC.cpp                                          |
|                                                           |
|   Color Wipe, Gradient Scroll, Kaleidoscope, Noise        |
|   Clouds, Fireflies, Lighthouse, Strobe, Candy Cane,      |
|   Interference, Embers                                    |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "EffectUtil.h"

namespace xfx
{
namespace
{

/*=========================================================*\
| Color Wipe                                                |
\*=========================================================*/
class ColorWipeEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   dir  = p.choice("direction");
        int   mode = p.choice("color_mode");
        Color a    = p.color("color_a");
        Color b    = p.color("color_b");
        bool  soft = p.flag("soft");
        float t    = (float)f.time;

        float cycle = 1.2f + 0.02f * W;
        float k     = std::floor(t / cycle);
        float prog  = fractf(t / cycle);

        auto colorFor = [&](float idx) -> Color
        {
            if(mode == 1) return (((long long)idx % 2) + 2) % 2 ? b : a;
            return hsv(idx * 0.618f, 1.0f, 1.0f);
        };
        Color oldC = colorFor(k - 1.0f), newC = colorFor(k);
        float e    = soft ? 0.08f : 0.001f;

        for(int x = 0; x < W; x++)
        {
            float u = uCoord(x, W), s;
            switch(dir)
            {
                case 1:  s = 1.0f - u;                       break;
                case 2:  s = std::fabs(u - 0.5f) * 2.0f;     break;
                case 3:  s = 1.0f - std::fabs(u - 0.5f) * 2.0f; break;
                default: s = u;                              break;
            }
            float m   = 1.0f - smoothstep(prog - e, prog + e, s);
            Color col = mix(oldC, newC, m);
            for(int y = 0; y < H; y++) c.at(x, y) = col;
        }
    }
};

/*=========================================================*\
| Gradient Scroll                                           |
\*=========================================================*/
class GradientScrollEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        std::vector<Color> stops = { p.color("color1"), p.color("color2"), p.color("color3") };
        float len   = 0.2f + p.get("length", 50) / 100.0f * 2.0f;
        int   angle = p.choice("angle");
        float dirS  = p.flag("reverse") ? -1.0f : 1.0f;
        float t     = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float u = uCoord(x, W), v = (y + 0.5f) / H;
                float s;
                switch(angle)
                {
                    case 1:  s = u + v * ((float)H / W); break;
                    case 2:  s = (H > 1) ? v : u;        break;
                    default: s = u;                      break;
                }
                c.at(x, y) = gradientLoop(stops, s / len - t * 0.15f * dirS);
            }
        }
    }
};

/*=========================================================*\
| Kaleidoscope                                              |
\*=========================================================*/
class KaleidoscopeEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float seg  = std::max(2.0f, std::round(p.get("segments", 6)));
        float sat  = p.get("saturation", 100) / 100.0f;
        int   pal  = p.choice("palette");
        Color a    = p.color("color_a");
        Color b    = p.color("color_b");
        float t    = (float)f.time;
        float wedge = TAU_F / seg;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float px, py;
                centered(x, y, W, H, px, py);
                float r  = std::sqrt(px * px + py * py);
                float an = std::fmod(std::fabs(std::atan2(py, px) + t * 0.1f), wedge);
                if(an > wedge * 0.5f) an = wedge - an;
                float qx = r * std::cos(an) * 6.0f, qy = r * std::sin(an) * 6.0f;
                float n  = fbm3(qx, qy, t * 0.2f, 3, 41);
                c.at(x, y) = (pal == 1) ? gradientLoop({ a, b }, n * 2.5f + t * 0.03f)
                                        : hsv(n * 2.0f + t * 0.03f, sat, 0.4f + 0.6f * smoothstep(0.3f, 0.7f, n));
            }
        }
    }
};

/*=========================================================*\
| Noise Clouds                                              |
\*=========================================================*/
class NoiseCloudsEffect : public Effect
{
    static const std::vector<Color>& palette(int i)
    {
        static const std::vector<Color> pals[] =
        {
            { Color(0.5f,0,1), Color(0,0.2f,1), Color(1,0,0.6f), Color(1,0.4f,0), Color(1,0.9f,0) },          /* Party  */
            { Color(0,0.15f,0), Color(0,0.5f,0.05f), Color(0.4f,0.8f,0), Color(0.35f,0.2f,0.05f) },          /* Forest */
            { Color(0,0,0.25f), Color(0,0.2f,0.8f), Color(0,0.6f,0.7f), Color(0.3f,1,1), Color(0.9f,1,1) },  /* Ocean  */
            { Color(0,0,0), Color(0.5f,0,0), Color(1,0.1f,0), Color(1,0.5f,0), Color(1,0.9f,0.2f) },         /* Lava   */
            { Color(0,0.3f,1), Color(0.4f,0.7f,1), Color(1,1,1) },                                          /* Cloud  */
            { Color(0.3f,0,0.5f), Color(0.9f,0,0.5f), Color(1,0.4f,0), Color(1,0.85f,0.2f) },                /* Sunset */
        };
        return pals[std::max(0, std::min(5, i))];
    }

public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   pal   = p.choice("palette");
        float scale = 0.5f + p.get("scale", 50) / 100.0f * 4.0f;
        int   oct   = std::max(1, (int)std::lround(p.get("detail", 3)));
        float t     = (float)f.time;
        float M     = (float)std::max(W, H);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float n  = fbm3(x / M * scale * 2.0f, y / M * scale * 2.0f, t * 0.15f, oct, 51);
                float n2 = clamp01((n - 0.25f) / 0.5f);
                c.at(x, y) = (pal == 0) ? gradientLoop(palette(pal), n2 * 1.5f + t * 0.03f) : gradient(palette(pal), n2);
            }
        }
    }
};

/*=========================================================*\
| Fireflies                                                 |
\*=========================================================*/
class FirefliesEffect : public Effect
{
    struct Fly { float sx, sy, period, phase; };
    std::vector<Fly> flies;

public:
    void reset(int w, int h) override { Effect::reset(w, h); flies.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   count = std::max(1, (int)std::lround(p.get("count", 8)));
        Color color = p.color("color");
        Color bg    = p.color("background");
        float size  = 0.4f + p.get("size", 40) / 100.0f * 1.2f;
        float t     = (float)f.time;

        while((int)flies.size() < count) flies.push_back({ rand01() * 100.0f, rand01() * 100.0f, randRange(2.0f, 5.0f), rand01() });
        if((int)flies.size() > count) flies.resize(count);

        c.fill(bg);
        for(const Fly& fl : flies)
        {
            float nx = clamp01((noise1(t * 0.15f + fl.sx, 31) - 0.2f) / 0.6f);
            float ny = clamp01((noise1(t * 0.15f + fl.sy, 32) - 0.2f) / 0.6f);
            float ph = fractf(t / fl.period + fl.phase);
            float s  = ph < 0.35f ? std::sin(PI_F * ph / 0.35f) : 0.0f;
            float env = s * s;
            if(env > 0.001f) splat(c, nx * (W - 1), ny * (H - 1), maxColor(bg, color * env), size);
        }
    }
};

/*=========================================================*\
| Lighthouse                                                |
\*=========================================================*/
class LighthouseEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color beam  = p.color("color");
        Color bg    = p.color("background");
        float width = p.get("width", 30);
        float sharp = 4.0f + (100.0f - width);
        float theta = (float)f.time * 1.6f;
        float face  = std::max(0.0f, std::cos(theta));

        for(int x = 0; x < W; x++)
        {
            float phi = (uCoord(x, W) - 0.5f) * 1.6f;
            float k   = std::pow(std::max(0.0f, std::cos(theta - phi)), sharp);
            Color col = bg + beam * (k + 0.15f * face * face);
            for(int y = 0; y < H; y++) c.at(x, y) = col;
        }
    }
};

/*=========================================================*\
| Strobe                                                    |
\*=========================================================*/
class StrobeEffect : public Effect
{
    double next = 0.0, flashStart = -10.0;

public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color color = p.color("color");
        float rate  = std::max(1.0f, p.get("rate", 8));
        float duty  = p.get("duty", 15) / 100.0f;
        int   mode  = p.choice("mode");
        double rt   = f.realTime;
        bool  on;

        switch(mode)
        {
            case 1:
                if(rt >= next) { flashStart = rt; next = rt + randRange(0.3f, 2.0f) / rate * 2.0f; }
                on = (rt - flashStart) < duty / rate;
                break;
            case 2:
            {
                double burstLen = 4.0 / rate + 0.6;
                double local    = std::fmod(rt, burstLen);
                on = local < 4.0 / rate && fractf((float)(local * rate)) < duty;
                break;
            }
            default:
                on = fractf((float)(rt * rate)) < duty;
                break;
        }
        c.fill(on ? color : Color());
    }
};

/*=========================================================*\
| Candy Cane                                                |
\*=========================================================*/
class CandyCaneEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color a     = p.color("color_a");
        Color b     = p.color("color_b");
        float w     = std::max(1.0f, p.get("width", 3));
        int   angle = p.choice("angle");
        bool  soft  = p.flag("soft");
        float t     = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float s;
                switch(angle)
                {
                    case 1:  s = (float)x;                                  break;
                    case 2:  s = (H > 1) ? (float)y : (float)x;             break;
                    default: s = (float)x + (H > 1 ? (float)y : 0.0f);      break;
                }
                float k = fractf((s - t * 3.0f) / (2.0f * w));
                float m = soft ? 0.5f + 0.5f * std::cos(TAU_F * k) : (k < 0.5f ? 1.0f : 0.0f);
                c.at(x, y) = mix(b, a, m);
            }
        }
    }
};

/*=========================================================*\
| Interference                                              |
\*=========================================================*/
class InterferenceEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   n    = std::max(2, (int)std::lround(p.get("sources", 2)));
        float dens = 2.0f + p.get("density", 50) / 100.0f * 10.0f;
        int   pal  = p.choice("palette");
        Color a    = p.color("color_a");
        Color b    = p.color("color_b");
        float t    = (float)f.time;

        float sx[4], sy[4];
        for(int i = 0; i < n; i++)
        {
            sx[i] = 0.4f * std::sin(t * (0.21f + 0.07f * i) + i * 2.1f);
            sy[i] = 0.4f * std::cos(t * (0.17f + 0.05f * i) + i * 1.3f) * ((float)H / std::max(W, H));
        }

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float px, py;
                centered(x, y, W, H, px, py);
                float v = 0.0f;
                for(int i = 0; i < n; i++)
                {
                    float d = std::sqrt((px - sx[i]) * (px - sx[i]) + (py - sy[i]) * (py - sy[i]));
                    v += std::sin(d * dens * TAU_F - t * 3.0f);
                }
                v /= n;
                float m = 0.5f + 0.5f * v;
                switch(pal)
                {
                    case 1:  c.at(x, y) = mix(a, b, m);                                   break;
                    case 2:  c.at(x, y) = a * (m * m);                                    break;
                    default: c.at(x, y) = hsv(v * 0.5f + t * 0.05f, 1.0f, 0.3f + 0.7f * m); break;
                }
            }
        }
    }
};

/*=========================================================*\
| Embers                                                    |
\*=========================================================*/
class EmbersEffect : public Effect
{
    struct Spark { float x, y, vy, seed, life, age; };
    std::vector<Spark> sparks;

public:
    void reset(int w, int h) override { Effect::reset(w, h); sparks.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate   = (0.3f + p.get("rate", 40) / 100.0f * 4.0f) * std::max(std::sqrt((float)W), H / 20.0f);
        float glow   = p.get("glow", 60) / 100.0f;
        Color coal   = p.color("coal");
        Color sparkC = p.color("spark");
        float t      = (float)f.time;

        int coalRows = (H > 1) ? std::max(1, H / 4) : 0;
        int coalLen  = (W == 1) ? std::max(1, (int)std::lround(H * 0.15f)) : coalRows;

        c.fill(Color());
        for(int y = H - coalLen; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float n = noise3(x * 0.7f, y * 0.7f, t * 0.8f, 61);
                c.at(x, y) = coal * (glow * (0.3f + 0.9f * n));
            }
        }

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n && sparks.size() < 120; i++)
        {
            sparks.push_back({ (W > 1) ? randRange(0.0f, (float)(W - 1)) : 0.0f, (float)(H - coalLen),
                               -(2.0f + 0.1f * H) * randRange(0.6f, 1.4f), rand01() * 50.0f, randRange(1.0f, 2.5f), 0.0f });
        }

        for(Spark& s : sparks)
        {
            s.age += f.dt;
            s.y   += s.vy * f.dt;
            if(W > 1) s.x = std::max(0.0f, std::min((float)(W - 1), s.x + (noise1(t * 1.5f + s.seed, 62) - 0.5f) * 3.0f * f.dt));
            float l = 1.0f - s.age / s.life;
            if(l <= 0.0f) continue;
            Color col = mix(Color(0.8f, 0.1f, 0.0f), sparkC, l) * (l * (0.7f + 0.3f * std::sin(t * 20.0f + s.seed)));
            splat(c, s.x, s.y, col, 0.5f);
        }
        sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s){ return s.age >= s.life || s.y < -1.0f; }), sparks.end());
    }
};

}

void registerPackC(std::vector<EffectInfo>& list)
{
    list.push_back(makeEffect<ColorWipeEffect>("wipe", "Color Wipe",
        "Each new color wipes across, replacing the last.",
        {
            ParamDef::choice("direction",  "Direction", { "Left to right", "Right to left", "Center out", "Edges in" }, 0),
            ParamDef::choice("color_mode", "Colors",    { "Rainbow sequence", "Two colors" }, 0),
            ParamDef::color ("color_a",    "Color A",   255, 0, 80),
            ParamDef::color ("color_b",    "Color B",   0, 180, 255),
            ParamDef::toggle("soft",       "Soft edge", true),
        }));

    list.push_back(makeEffect<GradientScrollEffect>("gradient", "Gradient Scroll",
        "Your own three-color gradient scrolling across.",
        {
            ParamDef::color ("color1",  "Color 1", 255, 0, 128),
            ParamDef::color ("color2",  "Color 2", 0, 128, 255),
            ParamDef::color ("color3",  "Color 3", 0, 255, 128),
            ParamDef::slider("length",  "Gradient length", 1, 100, 50),
            ParamDef::choice("angle",   "Angle", { "Horizontal", "Diagonal", "Vertical" }, 0),
            ParamDef::toggle("reverse", "Reverse direction", false),
        }));

    list.push_back(makeEffect<KaleidoscopeEffect>("kaleidoscope", "Kaleidoscope",
        "Mirrored, slowly morphing color patterns.",
        {
            ParamDef::slider("segments",   "Mirror segments", 2, 12, 6),
            ParamDef::choice("palette",    "Palette", { "Rainbow", "Two colors" }, 0),
            ParamDef::color ("color_a",    "Color A", 255, 0, 150),
            ParamDef::color ("color_b",    "Color B", 0, 220, 255),
            ParamDef::slider("saturation", "Saturation", 0, 100, 100),
        }));

    list.push_back(makeEffect<NoiseCloudsEffect>("clouds", "Noise Clouds",
        "Smooth flowing noise colored by a palette (Party, Forest, Ocean, Lava, Cloud, Sunset).",
        {
            ParamDef::choice("palette", "Palette", { "Party", "Forest", "Ocean", "Lava", "Cloud", "Sunset" }, 0),
            ParamDef::slider("scale",   "Scale",   1, 100, 50),
            ParamDef::slider("detail",  "Detail",  1, 4, 3),
        }));

    list.push_back(makeEffect<FirefliesEffect>("fireflies", "Fireflies",
        "Glowing fireflies wandering and blinking on a dark background.",
        {
            ParamDef::slider("count",      "Fireflies", 1, 30, 8),
            ParamDef::color ("color",      "Glow",      180, 255, 40),
            ParamDef::color ("background", "Background", 0, 6, 0),
            ParamDef::slider("size",       "Glow size", 1, 100, 40),
        }));

    list.push_back(makeEffect<LighthouseEffect>("lighthouse", "Lighthouse",
        "A rotating beam sweeping past, then turning away into darkness.",
        {
            ParamDef::color ("color",      "Beam",  255, 240, 200),
            ParamDef::color ("background", "Night", 0, 4, 20),
            ParamDef::slider("width",      "Beam width", 1, 100, 30),
        }));

    list.push_back(makeEffect<StrobeEffect>("strobe", "Strobe",
        "Fast flashing light. Warning: can be uncomfortable for people sensitive to flashing light.",
        {
            ParamDef::color ("color", "Color",       255, 255, 255),
            ParamDef::slider("rate",  "Flashes / sec", 1, 25, 8),
            ParamDef::slider("duty",  "Flash length", 5, 60, 15),
            ParamDef::choice("mode",  "Pattern",     { "Steady", "Random", "Bursts" }, 0),
        }, false, false));

    list.push_back(makeEffect<CandyCaneEffect>("candy", "Candy Cane",
        "Moving two-color stripes.",
        {
            ParamDef::color ("color_a", "Stripe A", 255, 0, 0),
            ParamDef::color ("color_b", "Stripe B", 255, 255, 255),
            ParamDef::slider("width",   "Stripe width", 1, 10, 3),
            ParamDef::choice("angle",   "Angle", { "Diagonal", "Horizontal", "Vertical" }, 0),
            ParamDef::toggle("soft",    "Soft edges", false),
        }));

    list.push_back(makeEffect<InterferenceEffect>("interference", "Interference",
        "Waves from moving sources overlap into shifting moire patterns.",
        {
            ParamDef::slider("sources", "Wave sources", 2, 4, 2),
            ParamDef::slider("density", "Wave density", 1, 100, 50),
            ParamDef::choice("palette", "Palette", { "Rainbow", "Two colors", "Single color" }, 0),
            ParamDef::color ("color_a", "Color A", 0, 200, 255),
            ParamDef::color ("color_b", "Color B", 255, 0, 120),
        }));

    list.push_back(makeEffect<EmbersEffect>("embers", "Embers",
        "Glowing coals at the bottom with sparks drifting upward.",
        {
            ParamDef::slider("rate",  "Spark rate", 1, 100, 40),
            ParamDef::slider("glow",  "Coal glow",  0, 100, 60),
            ParamDef::color ("coal",  "Coal color", 200, 40, 0),
            ParamDef::color ("spark", "Spark color", 255, 190, 70),
        }, true));
}

}
