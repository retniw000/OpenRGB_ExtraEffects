/*---------------------------------------------------------*\
| EffectsPackA.cpp                                          |
|                                                           |
|   Fire, Lava Lamp, Plasma, Game of Life, Fireworks,       |
|   Snowfall, Fairy Lights, Rainbow Vortex, Thunderstorm,   |
|   Larson Scanner                                          |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "EffectUtil.h"

namespace xfx
{
namespace
{

/*=========================================================*\
| Fire                                                      |
\*=========================================================*/
class FireEffect : public Effect
{
    std::vector<float> heat;
    std::vector<float> tmp;
    float              acc = 0.0f;

    static Color palette(int pal, float t)
    {
        static const std::vector<Color> classic = { Color(0,0,0), Color(0.8f,0,0),    Color(1,0.35f,0),  Color(1,0.8f,0.1f), Color(1,1,0.8f) };
        static const std::vector<Color> blue    = { Color(0,0,0), Color(0,0,0.6f),    Color(0,0.4f,1),   Color(0.3f,0.9f,1), Color(0.9f,1,1) };
        static const std::vector<Color> green   = { Color(0,0,0), Color(0,0.5f,0),    Color(0.3f,1,0),   Color(0.8f,1,0.3f), Color(1,1,0.8f) };
        static const std::vector<Color> purple  = { Color(0,0,0), Color(0.4f,0,0.6f), Color(0.8f,0,1),   Color(1,0.5f,1),    Color(1,0.9f,1) };
        switch(pal)
        {
            case 1:  return gradient(blue,   t);
            case 2:  return gradient(green,  t);
            case 3:  return gradient(purple, t);
            default: return gradient(classic, t);
        }
    }

    void step(float cooling, float sparking)
    {
        float cool = ((cooling * 10.0f) / (float)std::max(H, 7) + 2.0f) / 255.0f;

        for(int x = 0; x < W; x++)
        {
            for(int y = 0; y < H; y++)
            {
                float& h = heat[(size_t)y * W + x];
                h = std::max(0.0f, h - rand01() * cool);
            }
            for(int y = 0; y <= H - 3; y++)
            {
                heat[(size_t)y * W + x] = (heat[(size_t)(y + 1) * W + x] + 2.0f * heat[(size_t)(y + 2) * W + x]) / 3.0f;
            }
            if(H == 2)
            {
                heat[x] = heat[(size_t)W + x] * 0.7f;
            }
            if(rand01() < sparking / 255.0f)
            {
                int    y = H - 1 - randInt(0, std::min(2, H - 1));
                float& h = heat[(size_t)y * W + x];
                h = std::min(1.0f, h + randRange(160.0f, 255.0f) / 255.0f);
            }
        }

        if(W > 1 && H > 1)
        {
            tmp = heat;
            for(int y = 0; y < H; y++)
            {
                for(int x = 0; x < W; x++)
                {
                    float l = tmp[(size_t)y * W + std::max(0, x - 1)];
                    float r = tmp[(size_t)y * W + std::min(W - 1, x + 1)];
                    heat[(size_t)y * W + x] = 0.6f * tmp[(size_t)y * W + x] + 0.2f * (l + r);
                }
            }
        }
    }

public:
    void reset(int w, int h) override { Effect::reset(w, h); heat.assign((size_t)W * H, 0.0f); acc = 0.0f; }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float cooling  = p.get("cooling", 55);
        float sparking = p.get("sparking", 120);
        int   pal      = p.choice("palette");

        acc += f.dt;
        int steps = 0;
        while(acc >= 1.0f / 45.0f && steps < 8)
        {
            acc -= 1.0f / 45.0f;
            step(cooling, sparking);
            steps++;
        }
        if(steps == 8) acc = 0.0f;

        for(int y = 0; y < H; y++)
            for(int x = 0; x < W; x++)
                c.at(x, y) = palette(pal, heat[(size_t)y * W + x] * 0.94f);
    }
};

/*=========================================================*\
| Lava Lamp                                                 |
\*=========================================================*/
class LavaLampEffect : public Effect
{
    struct Blob { float fx, fy, px, py, r; };
    std::vector<Blob> blobs;

public:
    void reset(int w, int h) override { Effect::reset(w, h); blobs.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   count = std::max(1, (int)std::lround(p.get("blobs", 5)));
        float size  = 0.03f + p.get("size", 50) / 100.0f * 0.09f;
        Color c1    = p.color("color1");
        Color c2    = p.color("color2");
        Color bg    = p.color("background");
        float t     = (float)f.time;

        while((int)blobs.size() < count)
        {
            blobs.push_back({ randRange(0.11f, 0.23f), randRange(0.07f, 0.17f), rand01() * TAU_F, rand01() * TAU_F, randRange(0.75f, 1.25f) });
        }
        if((int)blobs.size() > count) blobs.resize(count);

        float M  = (float)std::max(W, H);
        float ex = W / M, ey = H / M;

        std::vector<float> bx(blobs.size()), by(blobs.size());
        for(size_t i = 0; i < blobs.size(); i++)
        {
            bx[i] = ex * (0.5f + 0.45f * std::sin(t * blobs[i].fx * TAU_F * 0.4f + blobs[i].px));
            by[i] = ey * (0.5f + 0.45f * std::sin(t * blobs[i].fy * TAU_F * 0.4f + blobs[i].py));
        }

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float sx = (x + 0.5f) / M, sy = (y + 0.5f) / M;
                float field = 0.0f;
                for(size_t i = 0; i < blobs.size(); i++)
                {
                    float r  = size * blobs[i].r;
                    float dx = sx - bx[i], dy = sy - by[i];
                    field   += (r * r) / (dx * dx + dy * dy + 1e-5f);
                }
                float v       = smoothstep(0.85f, 1.15f, field);
                Color blobCol = mix(c1, c2, smoothstep(1.2f, 3.5f, field));
                Color col     = bg + c1 * (clamp01(field) * 0.3f * (1.0f - v));
                c.at(x, y)    = mix(col, blobCol, v);
            }
        }
    }
};

/*=========================================================*\
| Plasma                                                    |
\*=========================================================*/
class PlasmaEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float scale = 0.5f + p.get("scale", 50) / 100.0f * 2.5f;
        int   mode  = p.choice("palette");
        Color a     = p.color("color_a");
        Color b     = p.color("color_b");
        float t     = (float)f.time;
        float M     = (float)std::max(W, H);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float sx = (x + 0.5f) / M * 8.0f * scale;
                float sy = (y + 0.5f) / M * 8.0f * scale;
                float cx = sx + 4.0f * std::sin(t * 0.33f);
                float cy = sy + 4.0f * std::cos(t * 0.5f);

                float v = std::sin(sx + t)
                        + std::sin(sy + t * 1.3f)
                        + std::sin((sx + sy) * 0.7f + t * 0.7f)
                        + std::sin(std::sqrt(cx * cx + cy * cy + 1.0f) * 1.2f - t * 1.1f);
                float n = v / 8.0f + 0.5f;

                switch(mode)
                {
                    case 1:  c.at(x, y) = gradientLoop({ a, b }, n * 1.5f);                          break;
                    case 2:  c.at(x, y) = hsv(n * 2.0f + t * 0.03f, 1.0f, 0.5f + 0.5f * std::sin(v * PI_F)); break;
                    default: c.at(x, y) = hsv(n + t * 0.05f, 1.0f, 1.0f);                           break;
                }
            }
        }
    }
};

/*=========================================================*\
| Game of Life                                              |
\*=========================================================*/
class LifeEffect : public Effect
{
    std::vector<uint8_t> cur, nxt, prev1, prev2;
    std::vector<float>   disp, age;
    float                acc  = 0.0f;
    int                  gens = 0;

    void seed()
    {
        for(auto& v : cur) v = rand01() < 0.35f ? 1 : 0;
        prev1.assign(cur.size(), 2);
        prev2.assign(cur.size(), 2);
        std::fill(age.begin(), age.end(), 0.0f);
        gens = 0;
    }

    void step()
    {
        if(H == 1)
        {
            /* Rule 30 on a ring */
            for(int x = 0; x < W; x++)
            {
                int l = cur[(x + W - 1) % W], m = cur[x], r = cur[(x + 1) % W];
                nxt[x] = (30 >> ((l << 2) | (m << 1) | r)) & 1;
            }
        }
        else
        {
            for(int y = 0; y < H; y++)
            {
                for(int x = 0; x < W; x++)
                {
                    int n = 0;
                    for(int dy = -1; dy <= 1; dy++)
                        for(int dx = -1; dx <= 1; dx++)
                            if(dx || dy)
                                n += cur[(size_t)((y + dy + H) % H) * W + (x + dx + W) % W];
                    uint8_t alive = cur[(size_t)y * W + x];
                    nxt[(size_t)y * W + x] = (alive && (n == 2 || n == 3)) || (!alive && n == 3);
                }
            }
        }

        prev2 = prev1;
        prev1 = cur;
        cur.swap(nxt);
        for(size_t i = 0; i < cur.size(); i++) age[i] = cur[i] ? age[i] + 1.0f : 0.0f;
        gens++;

        int pop = 0;
        for(uint8_t v : cur) pop += v;

        if(H == 1)
        {
            if(pop == 0 || gens > 4 * W) seed();
        }
        else if(cur == prev1 || cur == prev2 || pop < 3 || gens > 400)
        {
            seed();
        }
    }

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        cur.assign((size_t)W * H, 0);
        nxt  = cur;
        disp.assign((size_t)W * H, 0.0f);
        age.assign((size_t)W * H, 0.0f);
        seed();
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate  = std::max(1.0f, p.get("rate", 6));
        bool  byAge = p.flag("age_colors");
        Color alive = p.color("color");
        Color bg    = p.color("background");

        acc += f.dt;
        int guard = 0;
        while(acc >= 1.0f / rate && guard++ < 10)
        {
            acc -= 1.0f / rate;
            step();
        }

        float k = std::min(1.0f, f.dt * rate * 3.0f);
        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                size_t i = (size_t)y * W + x;
                disp[i] += ((cur[i] ? 1.0f : 0.0f) - disp[i]) * k;
                Color cellCol = byAge ? hsv(0.33f - std::min(age[i], 20.0f) / 20.0f * 0.33f, 1.0f, 1.0f) : alive;
                c.at(x, y) = mix(bg, cellCol, disp[i]);
            }
        }
    }
};

/*=========================================================*\
| Fireworks                                                 |
\*=========================================================*/
class FireworksEffect : public Effect
{
    struct Rocket { float x, y, vy; Color c; };
    struct Spark  { float x, y, vx, vy, life, age; Color c; };
    std::vector<Rocket> rockets;
    std::vector<Spark>  sparks;

public:
    void reset(int w, int h) override { Effect::reset(w, h); rockets.clear(); sparks.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate   = 0.4f + p.get("rate", 40) / 100.0f * 3.0f;
        float sf     = 0.5f + p.get("size", 50) / 100.0f;
        int   cmode  = p.choice("color_mode");
        Color custom = p.color("color");
        float trail  = p.get("trail", 50) / 100.0f;
        float g      = 2.0f * std::max(H, 6);

        c.scale(keep30(0.5f + 0.42f * trail, f.dt));

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n && rockets.size() < 8; i++)
        {
            Rocket r;
            r.x  = (W > 1) ? randRange(0.0f, (float)(W - 1)) : 0.0f;
            r.y  = (float)(H - 1);
            float target = randRange(0.0f, 0.45f * (H - 1));
            r.vy = -std::sqrt(2.0f * g * std::max(r.y - target, 0.5f));
            r.c  = (cmode == 1) ? custom : hsv(rand01(), 0.8f, 1.0f);
            rockets.push_back(r);
        }

        for(auto it = rockets.begin(); it != rockets.end();)
        {
            it->vy += g * f.dt;
            it->y  += it->vy * f.dt;
            splat(c, it->x, it->y, Color(1.0f, 0.8f, 0.5f), 0.6f);

            if(it->vy >= 0.0f)
            {
                int   count = (W > 1 && H > 1) ? (int)(20 * sf) : 8;
                float R     = (2.0f + 0.15f * std::max(W, H)) * sf;
                for(int k = 0; k < count && sparks.size() < 250; k++)
                {
                    Spark s;
                    s.x = it->x; s.y = it->y;
                    float speed = R * randRange(0.5f, 1.0f) * 1.6f;
                    if(W > 1 && H > 1)
                    {
                        float a = rand01() * TAU_F;
                        s.vx = std::cos(a) * speed;
                        s.vy = std::sin(a) * speed;
                    }
                    else if(W > 1)
                    {
                        s.vx = speed * (rand01() < 0.5f ? -1.0f : 1.0f);
                        s.vy = 0.0f;
                    }
                    else
                    {
                        s.vx = 0.0f;
                        s.vy = speed * (rand01() < 0.5f ? -1.0f : 1.0f);
                    }
                    s.life = randRange(0.7f, 1.2f);
                    s.age  = 0.0f;
                    s.c    = (cmode == 2) ? hsv(rand01(), 0.9f, 1.0f) : it->c;
                    sparks.push_back(s);
                }
                it = rockets.erase(it);
            }
            else
            {
                ++it;
            }
        }

        float drag = std::exp(-1.8f * f.dt);
        for(Spark& s : sparks)
        {
            s.vx *= drag;
            s.vy *= drag;
            if(H > 1) s.vy += g * 0.25f * f.dt;
            s.x  += s.vx * f.dt;
            s.y  += s.vy * f.dt;
            s.age += f.dt;

            float life = 1.0f - s.age / s.life;
            if(life <= 0.0f) continue;
            if(s.age / s.life > 0.6f && rand01() < 0.3f) continue;   /* crackle */
            splat(c, s.x, s.y, s.c * (1.3f * std::pow(life, 1.5f)), 0.8f);
        }
        sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s){ return s.age >= s.life; }), sparks.end());
    }
};

/*=========================================================*\
| Snowfall                                                  |
\*=========================================================*/
class SnowfallEffect : public Effect
{
    struct Flake { float x, y, v, phase, amp, b; };
    std::vector<Flake> flakes;
    std::vector<float> pile;
    bool               melting = false;

public:
    void reset(int w, int h) override { Effect::reset(w, h); flakes.clear(); pile.assign(W, 0.0f); melting = false; }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float density = p.get("density", 40) / 100.0f;
        float wind    = p.get("wind", 0) / 50.0f;
        Color snow    = p.color("color");
        Color bg      = p.color("background");
        bool  pileOn  = p.flag("pile");
        float t       = (float)f.time;
        float rate    = (0.2f + density * 2.5f) * std::max(std::sqrt((float)W), H / 30.0f);

        c.fill(bg);

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n && flakes.size() < 200; i++)
        {
            flakes.push_back({ (W > 1) ? randRange(0.0f, (float)(W - 1)) : 0.0f, -0.5f,
                               (1.5f + 0.08f * H) * randRange(0.6f, 1.4f), rand01() * TAU_F, randRange(0.2f, 1.0f), randRange(0.6f, 1.0f) });
        }

        if(pileOn)
        {
            float maxPile = 0.0f;
            for(float h : pile) maxPile = std::max(maxPile, h);
            if(maxPile > H * 0.5f) melting = true;
            if(maxPile <= 0.01f)   melting = false;
            for(float& h : pile) h = std::max(0.0f, h - f.dt * (melting ? 0.6f : 0.04f));

            for(int x = 0; x < W; x++)
            {
                for(int y = 0; y < H; y++)
                {
                    float amount = clamp01(pile[x] - (float)(H - 1 - y));
                    if(amount > 0.0f) c.at(x, y) = mix(bg, snow * 0.8f, amount);
                }
            }
        }

        for(auto it = flakes.begin(); it != flakes.end();)
        {
            it->y += it->v * f.dt;
            if(W > 1)
            {
                it->x += (wind * 2.0f + std::sin(t * 1.5f + it->phase) * it->amp) * f.dt;
                if(it->x < 0.0f)            it->x += (float)W;
                if(it->x > (float)(W - 1))  it->x -= (float)W;
                it->x = std::max(0.0f, std::min((float)(W - 1), it->x));
            }

            int   col    = std::max(0, std::min(W - 1, (int)std::lround(it->x)));
            float ground = (float)(H - 1) - (pileOn ? pile[col] : 0.0f);

            if(it->y >= ground)
            {
                if(pileOn && !melting) pile[col] += 0.35f * it->b;
                it = flakes.erase(it);
                continue;
            }
            splat(c, it->x, it->y, snow * it->b, 0.55f);
            ++it;
        }
    }
};

/*=========================================================*\
| Fairy Lights                                              |
\*=========================================================*/
class FairyLightsEffect : public Effect
{
    struct Bulb { float phase, dur; Color c; bool active; };
    std::vector<Bulb> bulbs;

    Color pick(int mode, const Color& custom)
    {
        switch(mode)
        {
            case 1:  return Color(1.0f, 0.72f, 0.35f);
            case 2:  return custom;
            default: return hsv((float)randInt(0, 6) / 7.0f, 0.9f, 1.0f);
        }
    }

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        bulbs.assign((size_t)W * H, Bulb{ 0.0f, 1.0f, Color(), false });
        for(Bulb& b : bulbs) b.c = hsv((float)randInt(0, 6) / 7.0f, 0.9f, 1.0f);
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate   = 0.05f + p.get("density", 40) / 100.0f * 0.6f;
        float base   = p.get("base", 15) / 100.0f;
        int   mode   = p.choice("color_mode");
        Color custom = p.color("color");

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                Bulb& b = bulbs[(size_t)y * W + x];
                if(mode != 0 && !b.active) b.c = pick(mode, custom);
                if(!b.active && rand01() < rate * f.dt)
                {
                    b.active = true;
                    b.phase  = 0.0f;
                    b.dur    = randRange(0.6f, 1.6f);
                    b.c      = pick(mode, custom);
                }
                float level = base;
                if(b.active)
                {
                    b.phase += f.dt / b.dur;
                    if(b.phase >= 1.0f) b.active = false;
                    float s = std::sin(PI_F * std::min(b.phase, 1.0f));
                    level   = base + (1.0f - base) * s * s;
                }
                c.at(x, y) = b.c * level;
            }
        }
    }
};

/*=========================================================*\
| Rainbow Vortex                                            |
\*=========================================================*/
class VortexEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float arms  = std::max(1.0f, std::round(p.get("arms", 2)));
        float twist = p.get("twist", 40) / 100.0f * 8.0f;
        float sat   = p.get("saturation", 100) / 100.0f;
        float t     = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float px, py;
                centered(x, y, W, H, px, py);
                float r   = std::sqrt(px * px + py * py);
                float a   = std::atan2(py, px);
                float hue = a / TAU_F * arms + r * twist - t * 0.25f;
                c.at(x, y) = hsv(hue, sat, 1.0f);
            }
        }
    }
};

/*=========================================================*\
| Thunderstorm                                              |
\*=========================================================*/
class ThunderstormEffect : public Effect
{
    struct Strike { float age, cx; std::vector<float> bx; std::vector<float> flashes; };
    std::vector<Strike> strikes;

    static float intensity(const Strike& s)
    {
        float I = 0.0f;
        for(float tk : s.flashes)
            if(s.age >= tk) I += std::exp(-(s.age - tk) / 0.06f);
        return std::min(I, 1.2f);
    }

public:
    void reset(int w, int h) override { Effect::reset(w, h); strikes.clear(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float freq  = 0.05f + p.get("intensity", 40) / 100.0f * 0.8f;
        Color cloud = p.color("cloud");
        Color flash = p.color("flash");
        float width = 0.5f + p.get("width", 40) / 100.0f * 2.0f;
        float t     = (float)f.time;

        if(spawnCount(freq, f.dt) > 0 && strikes.size() < 3)
        {
            Strike s;
            s.age = 0.0f;
            s.cx  = randRange(0.0f, (float)(W - 1));
            float x = s.cx;
            for(int y = 0; y < H; y++)
            {
                s.bx.push_back(x);
                x = std::max(0.0f, std::min((float)(W - 1), x + randRange(-1.2f, 1.2f)));
            }
            float tk = 0.0f;
            int   k  = randInt(2, 4);
            for(int i = 0; i < k; i++) { s.flashes.push_back(tk); tk += randRange(0.06f, 0.18f); }
            strikes.push_back(s);
        }

        for(Strike& s : strikes) s.age += f.dt;
        strikes.erase(std::remove_if(strikes.begin(), strikes.end(), [](const Strike& s){ return s.age > s.flashes.back() + 0.5f; }), strikes.end());

        float glowR = std::max(1.5f, W * 0.25f * width);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float u = uCoord(x, W), v = (y + 0.5f) / H;
                float n = fbm3(u * 3.0f - t * 0.05f, v * 2.0f, t * 0.1f, 2, 13);
                Color col = cloud * (0.4f + 0.9f * n);

                float total = 0.0f;
                for(const Strike& s : strikes)
                {
                    float I = intensity(s);
                    if(I <= 0.001f) continue;
                    if(H > 1)
                    {
                        float d = std::fabs((float)x - s.bx[y]);
                        total  += I * (std::exp(-(d * d) / 0.35f) + 0.6f * std::exp(-(d * d) / (glowR * glowR)) + 0.15f);
                    }
                    else
                    {
                        float d = std::fabs((float)x - s.cx);
                        float R = 3.0f + W * 0.1f * width;
                        total  += I * (std::exp(-(d * d) / (R * R)) + 0.1f);
                    }
                }
                c.at(x, y) = col + flash * total;
            }
        }
    }
};

/*=========================================================*\
| Larson Scanner                                            |
\*=========================================================*/
class ScannerEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float width = std::max(0.5f, p.get("width", 3));
        float trail = p.get("trail", 60) / 100.0f;
        Color color = p.color("color");
        int   mode  = p.choice("mode");
        float t     = (float)f.time;

        float period = 1.2f + 0.03f * W;
        float phase  = t / period;
        float pos;
        if(mode == 1) pos = fractf(phase) * (W + 2.0f * width) - width;
        else          pos = (W - 1) * (0.5f - 0.5f * std::cos(PI_F * phase));

        c.scale(keep30(0.5f + 0.45f * trail, f.dt));

        for(int x = 0; x < W; x++)
        {
            float d = (float)x - pos;
            float k = std::exp(-(d * d) / (width * width * 0.5f));
            if(mode == 2)
            {
                float d2 = (float)x - ((W - 1) - pos);
                k = std::max(k, std::exp(-(d2 * d2) / (width * width * 0.5f)));
            }
            Color col = mix(color, white(), std::pow(k, 4.0f) * 0.3f) * k;
            for(int y = 0; y < H; y++) c.at(x, y) = maxColor(c.at(x, y), col);
        }
    }
};

}

void registerPackA(std::vector<EffectInfo>& list)
{
    list.push_back(makeEffect<FireEffect>("fire", "Fire",
        "Classic rising flames. On strips the flame base is the last LED (use Reverse LED strips to flip).",
        {
            ParamDef::slider("cooling",  "Cooling",  20, 100, 55, "Higher = shorter flames"),
            ParamDef::slider("sparking", "Sparking", 20, 220, 120, "Higher = more active fire"),
            ParamDef::choice("palette",  "Palette",  { "Classic", "Blue", "Green", "Purple" }, 0),
        }, true));

    list.push_back(makeEffect<LavaLampEffect>("lava_lamp", "Lava Lamp",
        "Soft blobs that drift, merge and split like a lava lamp.",
        {
            ParamDef::color ("color1",     "Blob edge",   255, 60, 0),
            ParamDef::color ("color2",     "Blob core",   255, 200, 0),
            ParamDef::color ("background", "Background",  40, 0, 60),
            ParamDef::slider("blobs",      "Blobs",       1, 10, 5),
            ParamDef::slider("size",       "Blob size",   1, 100, 50),
        }));

    list.push_back(makeEffect<PlasmaEffect>("plasma", "Plasma",
        "Classic demoscene plasma: overlapping sine waves turned into flowing color.",
        {
            ParamDef::slider("scale",   "Scale",   1, 100, 50),
            ParamDef::choice("palette", "Palette", { "Rainbow", "Custom colors", "Psychedelic" }, 0),
            ParamDef::color ("color_a", "Color A", 255, 0, 120),
            ParamDef::color ("color_b", "Color B", 0, 120, 255),
        }));

    list.push_back(makeEffect<LifeEffect>("life", "Game of Life",
        "Conway's Game of Life on keyboards/matrices (Rule 30 automaton on strips). Reseeds when it stalls.",
        {
            ParamDef::slider("rate",       "Generations / sec", 1, 20, 6),
            ParamDef::color ("color",      "Cell color",        0, 255, 120),
            ParamDef::color ("background", "Background",        0, 0, 10),
            ParamDef::toggle("age_colors", "Color cells by age", false),
        }));

    list.push_back(makeEffect<FireworksEffect>("fireworks", "Fireworks",
        "Rockets launch from the bottom and burst into falling sparks.",
        {
            ParamDef::slider("rate",       "Launch rate", 1, 100, 40),
            ParamDef::slider("size",       "Burst size",  1, 100, 50),
            ParamDef::slider("trail",      "Trail",       0, 100, 50),
            ParamDef::choice("color_mode", "Colors",      { "Random per rocket", "Custom", "Multicolor sparks" }, 0),
            ParamDef::color ("color",      "Custom color", 255, 180, 60),
        }, true));

    list.push_back(makeEffect<SnowfallEffect>("snowfall", "Snowfall",
        "Gentle snowflakes drifting down, optionally piling up at the bottom.",
        {
            ParamDef::slider("density",    "Density",    1, 100, 40),
            ParamDef::slider("wind",       "Wind",       -50, 50, 0),
            ParamDef::color ("color",      "Snow",       255, 255, 255),
            ParamDef::color ("background", "Night sky",  0, 0, 25),
            ParamDef::toggle("pile",       "Snow piles up", true),
        }, true));

    list.push_back(makeEffect<FairyLightsEffect>("fairy", "Fairy Lights",
        "A string of softly glowing bulbs that twinkle one at a time.",
        {
            ParamDef::slider("density",    "Twinkle rate", 1, 100, 40),
            ParamDef::slider("base",       "Idle glow",    0, 60, 15),
            ParamDef::choice("color_mode", "Colors",       { "Multicolor", "Warm white", "Custom" }, 0),
            ParamDef::color ("color",      "Custom color", 255, 120, 200),
        }));

    list.push_back(makeEffect<VortexEffect>("vortex", "Rainbow Vortex",
        "A rainbow spiral spinning around the center of each device.",
        {
            ParamDef::slider("arms",       "Arms",       1, 6, 2),
            ParamDef::slider("twist",      "Twist",      -100, 100, 40),
            ParamDef::slider("saturation", "Saturation", 0, 100, 100),
        }));

    list.push_back(makeEffect<ThunderstormEffect>("storm", "Thunderstorm",
        "Dark rolling clouds lit up by lightning strikes with flickering flashes.",
        {
            ParamDef::slider("intensity", "Strike frequency", 1, 100, 40),
            ParamDef::slider("width",     "Flash width",      1, 100, 40),
            ParamDef::color ("cloud",     "Cloud color",      20, 20, 45),
            ParamDef::color ("flash",     "Lightning color",  200, 210, 255),
        }));

    list.push_back(makeEffect<ScannerEffect>("scanner", "Larson Scanner",
        "The classic KITT / Cylon eye sweeping back and forth.",
        {
            ParamDef::color ("color", "Color",  255, 0, 0),
            ParamDef::slider("width", "Width",  1, 10, 3),
            ParamDef::slider("trail", "Trail",  0, 100, 60),
            ParamDef::choice("mode",  "Motion", { "Bounce", "Wrap around", "Dual (mirrored)" }, 0),
        }));
}

}
