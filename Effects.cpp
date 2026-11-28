/*---------------------------------------------------------*\
| Effects.cpp                                               |
|                                                           |
|   The nine Extra Effects plus noise/color helpers         |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "EffectCore.h"

namespace xfx
{

/*=========================================================*\
| Helpers                                                   |
\*=========================================================*/
Color hsv(float h, float s, float v)
{
    h = h - std::floor(h);
    float hh = h * 6.0f;
    int   i  = (int)hh % 6;
    float f  = hh - std::floor(hh);
    float p  = v * (1.0f - s);
    float q  = v * (1.0f - s * f);
    float t  = v * (1.0f - s * (1.0f - f));

    switch(i)
    {
        case 0:  return Color(v, t, p);
        case 1:  return Color(q, v, p);
        case 2:  return Color(p, v, t);
        case 3:  return Color(p, q, v);
        case 4:  return Color(t, p, v);
        default: return Color(v, p, q);
    }
}

static inline uint32_t hash3(int x, int y, int z, int seed)
{
    uint32_t h = (uint32_t)x * 0x8da6b343u
               ^ (uint32_t)y * 0xd8163841u
               ^ (uint32_t)z * 0xcb1ab31fu
               ^ (uint32_t)(seed + 1) * 0x165667b1u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

static inline float h01(int x, int y, int z, int seed)
{
    return (float)(hash3(x, y, z, seed) & 0xFFFFFFu) / 16777215.0f;
}

static inline float fade(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

float noise3(float x, float y, float z, int seed)
{
    float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
    int   ix = (int)fx,       iy = (int)fy,       iz = (int)fz;
    float tx = fade(x - fx),  ty = fade(y - fy),  tz = fade(z - fz);

    float c000 = h01(ix,     iy,     iz,     seed);
    float c100 = h01(ix + 1, iy,     iz,     seed);
    float c010 = h01(ix,     iy + 1, iz,     seed);
    float c110 = h01(ix + 1, iy + 1, iz,     seed);
    float c001 = h01(ix,     iy,     iz + 1, seed);
    float c101 = h01(ix + 1, iy,     iz + 1, seed);
    float c011 = h01(ix,     iy + 1, iz + 1, seed);
    float c111 = h01(ix + 1, iy + 1, iz + 1, seed);

    float x00 = lerpf(c000, c100, tx);
    float x10 = lerpf(c010, c110, tx);
    float x01 = lerpf(c001, c101, tx);
    float x11 = lerpf(c011, c111, tx);

    return lerpf(lerpf(x00, x10, ty), lerpf(x01, x11, ty), tz);
}

float noise2(float x, float y, int seed)
{
    float fx = std::floor(x), fy = std::floor(y);
    int   ix = (int)fx,       iy = (int)fy;
    float tx = fade(x - fx),  ty = fade(y - fy);

    float a = lerpf(h01(ix, iy,     0, seed), h01(ix + 1, iy,     0, seed), tx);
    float b = lerpf(h01(ix, iy + 1, 0, seed), h01(ix + 1, iy + 1, 0, seed), tx);
    return lerpf(a, b, ty);
}

float noise1(float x, int seed)
{
    float fx = std::floor(x);
    int   ix = (int)fx;
    return lerpf(h01(ix, 0, 0, seed), h01(ix + 1, 0, 0, seed), fade(x - fx));
}

float fbm3(float x, float y, float z, int octaves, int seed)
{
    float sum  = 0.0f;
    float amp  = 0.5f;
    float norm = 0.0f;

    for(int o = 0; o < octaves; o++)
    {
        sum  += amp * noise3(x, y, z, seed + o * 31);
        norm += amp;
        x *= 2.03f; y *= 2.03f; z *= 2.03f;
        amp *= 0.5f;
    }
    return sum / norm;
}

int Effect::spawnCount(float perSecond, float dt)
{
    float expected = std::max(0.0f, perSecond * dt);
    int   n        = (int)expected;
    if(rand01() < (expected - (float)n))
    {
        n++;
    }
    return n;
}

static inline float gauss(float x, float mu, float sigma)
{
    float d = x - mu;
    return std::exp(-(d * d) / (2.0f * sigma * sigma));
}

/* Per-frame decay factor normalized to 30 fps, so trails look the same at any frame rate */
static inline float frameKeep(float keepAt30fps, float dt)
{
    return std::pow(keepAt30fps, std::max(dt, 0.0f) * 30.0f);
}

/*=========================================================*\
| 1. Aurora Borealis                                        |
\*=========================================================*/
class AuroraEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color c1      = p.color("color1");
        Color c2      = p.color("color2");
        Color c3      = p.color("color3");
        Color bg      = p.color("background");
        float scale   = 0.6f + p.get("scale", 50) / 100.0f * 3.4f;
        float shimmer = p.get("shimmer", 50) / 100.0f;
        float t       = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float u     = (x + 0.5f) / W;
                float v     = (H > 1) ? (y + 0.5f) / H : 0.0f;

                float drift = fbm3(u * scale * 0.8f, t * 0.07f, 0.0f, 2, 11);
                float hueN  = fbm3(u * scale + drift * 1.5f, v * 0.6f, t * 0.12f, 3, 3);
                float band  = fbm3(u * scale * 1.6f + 7.3f, t * 0.22f, v * 0.4f, 3, 5);
                float inten = smoothstep(0.30f, 0.65f, band);

                if(H > 1)
                {
                    /* Curtains hang from the top with a wavy lower edge and faint vertical rays */
                    float edge = 0.45f + 0.5f * noise2(u * scale * 1.3f, t * 0.15f, 9);
                    float vert = 1.0f - smoothstep(edge - 0.35f, edge + 0.1f, v);
                    vert      *= 0.55f + 0.45f * (1.0f - v);
                    float rays = 0.75f + 0.25f * std::sin(u * W * 1.7f + t * 0.9f + noise1(u * 8.0f + t * 0.3f, 4) * 6.0f);
                    inten     *= vert * rays;
                }

                inten *= 1.0f - shimmer * 0.6f * noise3(x * 0.9f, y * 0.9f, t * 3.0f, 21);

                float pos = clamp01((hueN - 0.3f) / 0.4f);
                Color col = (pos < 0.5f) ? mix(c1, c2, pos * 2.0f) : mix(c2, c3, (pos - 0.5f) * 2.0f);

                c.at(x, y) = bg + col * inten;
            }
        }
    }
};

/*=========================================================*\
| 2. Candle Flicker                                         |
\*=========================================================*/
class CandleEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color base    = p.color("color");
        Color ember   = Color(base.r, base.g * 0.45f, base.b * 0.2f);
        float flicker = p.get("flicker", 60) / 100.0f;
        float gust    = p.get("gust", 30) / 100.0f;
        bool  sync    = p.flag("sync");
        float t       = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                int   i = y * W + x;
                float k = sync ? 0.0f : (i * 3.17f + (i % 7) * 11.3f);

                float n = 0.55f * noise1(t * 4.0f  + k,        1)
                        + 0.30f * noise1(t * 11.0f + k * 1.7f, 2)
                        + 0.15f * noise1(t * 23.0f + k * 0.6f, 3);

                float b = 1.0f - flicker * 0.8f * n;

                if(gust > 0.0f)
                {
                    float g    = noise1(t * 0.6f + k * 0.13f, 4);
                    float gthr = 1.0f - gust * 0.5f;
                    b         *= 1.0f - 0.7f * smoothstep(gthr, gthr + 0.15f, g);
                }

                b = std::max(0.05f, std::min(1.0f, b));

                Color col  = mix(ember, base, smoothstep(0.2f, 1.0f, b));
                c.at(x, y) = col * b;
            }
        }
    }
};

/*=========================================================*\
| 3. Ocean Waves                                            |
\*=========================================================*/
class OceanEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color deep    = p.color("deep");
        Color shallow = p.color("shallow");
        Color foam    = p.color("foam");
        float size    = 0.4f + p.get("size", 50) / 100.0f * 1.6f;
        float foamAmt = p.get("foam_amount", 40) / 100.0f;
        float t       = (float)f.time;
        float aspect  = (float)H / (float)W;
        const float TAU = 6.2831853f;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float u = (x + 0.5f) / W;
                float v = (H > 1) ? (y + 0.5f) / H : 0.0f;
                float X = u / size;
                float Y = v * aspect / size;

                float h = 0.50f * std::sin(X * TAU * 1.0f            - t * 1.3f)
                        + 0.30f * std::sin(X * TAU * 2.3f + Y * 4.0f - t * 2.1f + 1.3f)
                        + 0.20f * std::sin(X * TAU * 4.1f - Y * 6.0f - t * 3.3f + 4.1f);
                h      += 0.5f * (noise3(X * 3.0f, Y * 3.0f, t * 0.4f, 7) - 0.5f);

                float w   = clamp01(h * 0.5f + 0.5f);
                Color col = mix(deep, shallow, smoothstep(0.15f, 0.85f, w));

                if(H > 1)
                {
                    col = col * (1.0f - 0.35f * v);
                }

                if(foamAmt > 0.0f)
                {
                    float thr = 0.95f - foamAmt * 0.3f;
                    float fm  = smoothstep(thr, thr + 0.07f, w);
                    fm       *= 0.6f + 0.4f * noise3(x * 1.3f, y * 1.3f, t * 4.0f, 8);
                    col       = mix(col, foam, fm);
                }

                c.at(x, y) = col;
            }
        }
    }
};

/*=========================================================*\
| 4. Ripple / Raindrops                                     |
\*=========================================================*/
class RippleEffect : public Effect
{
    struct Drop
    {
        float x, y, age, life;
        Color color;
    };
    std::vector<Drop> drops;

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        drops.clear();
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate      = (0.1f + p.get("rate", 40) / 100.0f * 4.0f) * std::max(1.0f, std::sqrt(W * H / 60.0f));
        float width     = 0.4f + p.get("width", 40) / 100.0f * 2.0f;
        bool  random    = p.choice("color_mode") == 0;
        Color custom    = p.color("color");
        Color bg        = p.color("background");
        float expand    = 4.0f + 0.15f * std::max(W, H);
        float life      = (0.6f * std::max(W, H) + 3.0f) / expand;

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n && drops.size() < 64; i++)
        {
            Drop d;
            d.x     = randRange(0.0f, (float)(W - 1));
            d.y     = (H > 1) ? randRange(0.0f, (float)(H - 1)) : 0.0f;
            d.age   = 0.0f;
            d.life  = life * randRange(0.8f, 1.2f);
            d.color = random ? hsv(rand01(), 0.85f, 1.0f) : custom;
            drops.push_back(d);
        }

        for(Drop& d : drops)
        {
            d.age += f.dt;
        }
        drops.erase(std::remove_if(drops.begin(), drops.end(), [](const Drop& d){ return d.age >= d.life; }), drops.end());

        c.fill(bg);

        for(const Drop& d : drops)
        {
            float r     = d.age * expand;
            float fadeK = 1.0f - d.age / d.life;
            fadeK      *= fadeK;
            float reach = r + width * 3.0f;

            int x0 = std::max(0,     (int)std::floor(d.x - reach));
            int x1 = std::min(W - 1, (int)std::ceil (d.x + reach));
            int y0 = std::max(0,     (int)std::floor(d.y - reach));
            int y1 = std::min(H - 1, (int)std::ceil (d.y + reach));

            for(int y = y0; y <= y1; y++)
            {
                for(int x = x0; x <= x1; x++)
                {
                    float dist = std::hypot(x - d.x, y - d.y);
                    float k    = std::exp(-((dist - r) * (dist - r)) / (width * width));
                    if(d.age < 0.2f)
                    {
                        k += (1.0f - d.age / 0.2f) * std::exp(-(dist * dist) / 0.5f);
                    }
                    c.at(x, y) += d.color * (k * fadeK);
                }
            }
        }
    }
};

/*=========================================================*\
| 5. Bouncing Balls                                         |
\*=========================================================*/
class BouncingBallsEffect : public Effect
{
    struct Ball
    {
        float x, y, vx, vy, v0;
    };
    std::vector<Ball> balls;

    float gravity() const   { return 2.5f * std::max(H, 4); }
    float maxLaunch() const { return std::sqrt(2.0f * gravity() * std::max(H - 1, 1)); }

    Ball newBall()
    {
        Ball b;
        b.x  = (W > 1) ? randRange(0.0f, (float)(W - 1)) : 0.0f;
        b.y  = (float)(H - 1);
        b.v0 = maxLaunch() * randRange(0.7f, 1.0f);
        b.vy = -b.v0 * randRange(0.6f, 1.0f);   /* stagger so balls don't move in lockstep */
        b.vx = (W > 1) ? randRange(-1.0f, 1.0f) * W * 0.25f : 0.0f;
        return b;
    }

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        balls.clear();
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   count   = std::max(1, (int)std::lround(p.get("balls", 3)));
        float e       = p.get("bounce", 80) / 100.0f;
        float trail   = p.get("trail", 30) / 100.0f;
        bool  rainbow = p.choice("color_mode") == 0;
        Color custom  = p.color("color");
        float g       = gravity();
        float floorY  = (float)(H - 1);

        while((int)balls.size() < count) balls.push_back(newBall());
        if((int)balls.size() > count)    balls.resize(count);

        /* Physics with fixed sub-steps so high speed settings stay stable */
        int   steps = std::max(1, (int)std::ceil(f.dt / 0.008f));
        float h     = f.dt / steps;

        for(Ball& b : balls)
        {
            for(int s = 0; s < steps; s++)
            {
                b.vy += g * h;
                b.y  += b.vy * h;
                b.x  += b.vx * h;

                if(b.y >= floorY)
                {
                    b.y  = floorY;
                    b.vy = -std::fabs(b.vy) * e;
                    if(std::fabs(b.vy) < b.v0 * 0.45f)
                    {
                        b.v0 = maxLaunch() * randRange(0.7f, 1.0f);
                        b.vy = -b.v0;
                    }
                }
                if(b.y < 0.0f)
                {
                    b.y  = 0.0f;
                    b.vy = std::fabs(b.vy) * 0.5f;
                }

                if(W > 1)
                {
                    if(b.x < 0.0f)              { b.x = -b.x;                   b.vx =  std::fabs(b.vx); }
                    if(b.x > (float)(W - 1))    { b.x = 2.0f * (W - 1) - b.x;   b.vx = -std::fabs(b.vx); }
                }
                else
                {
                    b.x = 0.0f;
                }
            }
        }

        if(trail > 0.0f) c.scale(frameKeep(0.55f + 0.4f * trail, f.dt));
        else             c.fill(Color());

        for(size_t i = 0; i < balls.size(); i++)
        {
            const Ball& b  = balls[i];
            Color       bc = rainbow ? hsv((float)i / (float)balls.size(), 1.0f, 1.0f) : custom;

            for(int y = std::max(0, (int)b.y - 2); y <= std::min(H - 1, (int)b.y + 2); y++)
            {
                for(int x = std::max(0, (int)b.x - 2); x <= std::min(W - 1, (int)b.x + 2); x++)
                {
                    float d2 = (x - b.x) * (x - b.x) + (y - b.y) * (y - b.y);
                    c.at(x, y) = maxColor(c.at(x, y), bc * std::exp(-d2 / 0.45f));
                }
            }
        }
    }
};

/*=========================================================*\
| 6. Meteor Shower                                          |
\*=========================================================*/
class MeteorEffect : public Effect
{
    struct Meteor
    {
        float x, vx;
        int   row;
        Color color;
    };
    std::vector<Meteor> meteors;

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        meteors.clear();
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float density  = p.get("density", 35) / 100.0f;
        float tail     = p.get("tail", 50) / 100.0f;
        float sparkle  = p.get("sparkle", 50) / 100.0f;
        int   cmode    = p.choice("color_mode");
        Color custom   = p.color("color");
        int   dir      = p.choice("direction");
        float rate     = (0.2f + density * 3.0f) * std::sqrt((float)std::max(H, 1));

        /* Decay the trails, randomly breaking them up for a sparkly tail */
        float k        = frameKeep(0.70f + tail * 0.27f, f.dt);
        float sparkleP = sparkle * 0.3f * std::min(1.0f, f.dt * 30.0f);
        for(Color& px : c.pixels())
        {
            px = px * ((sparkle > 0.0f && rand01() < sparkleP) ? k * k * k : k);
        }

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n && meteors.size() < 64; i++)
        {
            Meteor m;
            bool ltr = (dir == 0) || (dir == 2 && rand01() < 0.5f);
            float sp = (8.0f + 0.35f * W) * randRange(0.7f, 1.3f);
            m.row    = randInt(0, H - 1);
            m.x      = ltr ? -1.0f : (float)W;
            m.vx     = ltr ? sp : -sp;
            switch(cmode)
            {
                case 0:  m.color = hsv(rand01(), 0.6f, 1.0f); break;
                case 1:  m.color = custom;                    break;
                default: m.color = Color(1.0f, 1.0f, 1.0f);   break;
            }
            meteors.push_back(m);
        }

        for(Meteor& m : meteors)
        {
            float oldX = m.x;
            m.x       += m.vx * f.dt;

            Color head = mix(m.color, Color(1, 1, 1), 0.35f);
            int   a    = (int)std::floor(std::min(oldX, m.x));
            int   b    = (int)std::floor(std::max(oldX, m.x));
            for(int x = std::max(a, 0); x <= std::min(b, W - 1); x++)
            {
                c.at(x, m.row) = maxColor(c.at(x, m.row), head);
            }
        }

        meteors.erase(std::remove_if(meteors.begin(), meteors.end(), [this](const Meteor& m)
        {
            return (m.vx > 0.0f && m.x > W + 1.0f) || (m.vx < 0.0f && m.x < -2.0f);
        }), meteors.end());
    }
};

/*=========================================================*\
| 7. Matrix Code Rain                                       |
\*=========================================================*/
class MatrixEffect : public Effect
{
    struct Drop
    {
        int   col;
        float y, v;
    };
    std::vector<Drop>   drops;
    std::vector<float>  level;
    std::vector<char>   head;

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        drops.clear();
        level.assign((size_t)W * H, 0.0f);
        head.assign((size_t)W * H, 0);
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color tailC   = p.color("color");
        Color headC   = p.color("head_color");
        float density = p.get("density", 45) / 100.0f;
        float tail    = p.get("tail", 55) / 100.0f;
        float glitch  = p.get("glitch", 20) / 100.0f;
        float rate    = 0.1f + density * 1.4f;

        float k  = frameKeep(0.70f + tail * 0.27f, f.dt);
        float fp = std::min(1.0f, f.dt * 30.0f);
        for(float& l : level)
        {
            l *= k;
            if(glitch > 0.0f && l > 0.15f)
            {
                float r = rand01();
                if(r < glitch * 0.08f * fp)                         l *= randRange(0.3f, 1.0f);
                else if(r < glitch * 0.10f * fp)                    l  = std::min(1.0f, l * 1.6f);
            }
        }
        std::fill(head.begin(), head.end(), 0);

        for(int col = 0; col < W; col++)
        {
            if(spawnCount(rate, f.dt) > 0)
            {
                bool busy = false;
                for(const Drop& d : drops)
                {
                    if(d.col == col && d.y < 2.0f) { busy = true; break; }
                }
                if(!busy)
                {
                    drops.push_back({ col, -1.0f, (4.0f + 0.6f * H) * randRange(0.7f, 1.3f) });
                }
            }
        }

        for(Drop& d : drops)
        {
            float oldY = d.y;
            d.y       += d.v * f.dt;
            int a      = std::max(0,     (int)std::floor(oldY) + 1);
            int b      = std::min(H - 1, (int)std::floor(d.y));
            for(int y = a; y <= b; y++)
            {
                level[(size_t)y * W + d.col] = 1.0f;
            }
            int hy = (int)std::floor(d.y);
            if(hy >= 0 && hy < H)
            {
                level[(size_t)hy * W + d.col] = 1.0f;
                head [(size_t)hy * W + d.col] = 1;
            }
        }
        drops.erase(std::remove_if(drops.begin(), drops.end(), [this](const Drop& d){ return d.y > H + 1.0f; }), drops.end());

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                size_t i = (size_t)y * W + x;
                c.at(x, y) = head[i] ? headC : tailC * std::pow(level[i], 1.6f);
            }
        }
    }
};

/*=========================================================*\
| 8. Heartbeat                                              |
\*=========================================================*/
class HeartbeatEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float bpm    = p.get("bpm", 70);
        Color color  = p.color("color");
        Color bg     = p.color("background");
        float spread = p.get("spread", 40) / 100.0f;
        float second = p.get("second", 60) / 100.0f;

        double base  = f.realTime * bpm / 60.0;
        float  cx    = (W - 1) * 0.5f;
        float  cy    = (H - 1) * 0.5f;
        float  maxd  = std::max(0.5f, std::hypot(W * 0.5f, H * 0.5f));

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float  dn = std::hypot(x - cx, y - cy) / maxd;
                double ph = base - dn * spread * 0.3f;
                float  fr = (float)(ph - std::floor(ph));

                float env = std::max(gauss(fr, 0.06f, 0.035f), gauss(fr - 1.0f, 0.06f, 0.035f))
                          + second * gauss(fr, 0.30f, 0.045f);
                env *= 1.0f - spread * 0.5f * dn;

                c.at(x, y) = mix(bg, color, clamp01(env));
            }
        }
    }
};

/*=========================================================*\
| 9. Police Strobe                                          |
\*=========================================================*/
class PoliceEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color a        = p.color("color_a");
        Color b        = p.color("color_b");
        int   pattern  = p.choice("pattern");
        int   flashes  = std::max(1, (int)std::lround(p.get("flashes", 3)));
        bool  white    = p.flag("white");

        const float sideDur = 0.6f;
        int    sides  = white ? 3 : 2;
        double cyc    = f.time / sideDur;
        int    side   = (int)((long long)std::floor(cyc) % sides);
        float  local  = (float)(cyc - std::floor(cyc));
        float  slot   = 0.85f / flashes;
        bool   on     = (local < 0.85f) && (std::fmod(local, slot) / slot < 0.55f);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                Color out;
                if(on)
                {
                    if(side == 2)
                    {
                        out = Color(1, 1, 1);
                    }
                    else
                    {
                        float u = (x + 0.5f) / W;
                        float v = (y + 0.5f) / H;
                        int   g;
                        switch(pattern)
                        {
                            case 1:  g = side;                                                          break;  /* whole zone */
                            case 2:  g = (H > 1) ? ((u < 0.5f) != (v < 0.5f)) : ((int)(u * 4.0f) % 2);  break;  /* quadrants  */
                            default: g = (u < 0.5f) ? 0 : 1;                                            break;  /* halves     */
                        }
                        if(g == side)
                        {
                            out = (side == 0) ? a : b;
                        }
                    }
                }
                c.at(x, y) = out;
            }
        }
    }
};

/*=========================================================*\
| Registry                                                  |
\*=========================================================*/
template<class T>
static std::function<std::unique_ptr<Effect>()> maker()
{
    return []() { return std::unique_ptr<Effect>(new T()); };
}

const std::vector<EffectInfo>& registry()
{
    static const std::vector<EffectInfo> effects = []()
    {
        std::vector<EffectInfo> list;

        {
            EffectInfo e;
            e.id = "aurora"; e.name = "Aurora Borealis";
            e.description = "Slow curtains of green, teal and purple light drifting across your devices.";
            e.params = {
                ParamDef::color ("color1",     "Color 1",    0, 255, 120),
                ParamDef::color ("color2",     "Color 2",    0, 200, 255),
                ParamDef::color ("color3",     "Color 3",    140, 60, 255),
                ParamDef::color ("background", "Sky",        0, 0, 10, "Color shown where there is no aurora"),
                ParamDef::slider("scale",      "Curtains",   1, 100, 50, "How many curtains fit across a zone"),
                ParamDef::slider("shimmer",    "Shimmer",    0, 100, 50),
            };
            e.create = maker<AuroraEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "candle"; e.name = "Candle Flicker";
            e.description = "Warm, independently flickering flames with occasional gusts.";
            e.params = {
                ParamDef::color ("color",   "Flame color",  255, 120, 20),
                ParamDef::slider("flicker", "Flicker",      0, 100, 60),
                ParamDef::slider("gust",    "Wind gusts",   0, 100, 30, "How often the flame dips sharply"),
                ParamDef::toggle("sync",    "Same flame on every LED", false),
            };
            e.create = maker<CandleEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "ocean"; e.name = "Ocean Waves";
            e.description = "Layered blue waves rolling across, with foam on the crests.";
            e.params = {
                ParamDef::color ("deep",        "Deep water",    0, 20, 90),
                ParamDef::color ("shallow",     "Shallow water", 0, 170, 220),
                ParamDef::color ("foam",        "Foam",          200, 240, 255),
                ParamDef::slider("size",        "Wave size",     1, 100, 50),
                ParamDef::slider("foam_amount", "Foam",          0, 100, 40),
            };
            e.create = maker<OceanEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "ripple"; e.name = "Ripple / Raindrops";
            e.description = "Drops land at random spots and send rings expanding outward.";
            e.params = {
                ParamDef::slider("rate",       "Drop rate",   1, 100, 40),
                ParamDef::slider("width",      "Ring width",  1, 100, 40),
                ParamDef::choice("color_mode", "Colors",      { "Random", "Custom" }, 0),
                ParamDef::color ("color",      "Custom color", 0, 160, 255),
                ParamDef::color ("background", "Background",  0, 0, 8),
            };
            e.create = maker<RippleEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "balls"; e.name = "Bouncing Balls";
            e.description = "Balls under gravity bouncing off the floor (and the walls on keyboards and matrices).";
            e.verticalStrips = true;
            e.params = {
                ParamDef::slider("balls",      "Balls",       1, 10, 3),
                ParamDef::slider("bounce",     "Bounciness",  50, 95, 80),
                ParamDef::slider("trail",      "Trail",       0, 100, 30),
                ParamDef::choice("color_mode", "Colors",      { "Rainbow", "Custom" }, 0),
                ParamDef::color ("color",      "Custom color", 255, 60, 0),
            };
            e.create = maker<BouncingBallsEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "meteor"; e.name = "Meteor Shower";
            e.description = "Comets with glowing, sparkling tails shooting across at random.";
            e.params = {
                ParamDef::slider("density",    "Density",     1, 100, 35),
                ParamDef::slider("tail",       "Tail length", 1, 100, 50),
                ParamDef::slider("sparkle",    "Tail sparkle", 0, 100, 50),
                ParamDef::choice("color_mode", "Colors",      { "Random", "Custom", "White" }, 0),
                ParamDef::color ("color",      "Custom color", 255, 200, 120),
                ParamDef::choice("direction",  "Direction",   { "Left to right", "Right to left", "Both" }, 0),
            };
            e.create = maker<MeteorEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "matrix"; e.name = "Matrix Code Rain";
            e.description = "Falling green streaks with bright heads and fading tails.";
            e.verticalStrips = true;
            e.params = {
                ParamDef::color ("color",      "Rain color",  0, 255, 70),
                ParamDef::color ("head_color", "Head color",  200, 255, 200),
                ParamDef::slider("density",    "Density",     1, 100, 45),
                ParamDef::slider("tail",       "Tail length", 1, 100, 55),
                ParamDef::slider("glitch",     "Glitch",      0, 100, 20, "Random flicker in the trails"),
            };
            e.create = maker<MatrixEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "heartbeat"; e.name = "Heartbeat";
            e.description = "A double-thump pulse at the BPM you choose, optionally spreading from the center.";
            e.usesSpeed = false;
            e.params = {
                ParamDef::slider("bpm",        "BPM",         40, 180, 70),
                ParamDef::color ("color",      "Pulse color", 255, 0, 30),
                ParamDef::color ("background", "Resting color", 20, 0, 2),
                ParamDef::slider("second",     "Second beat", 0, 100, 60, "Strength of the second thump"),
                ParamDef::slider("spread",     "Spread from center", 0, 100, 40),
            };
            e.create = maker<HeartbeatEffect>();
            list.push_back(e);
        }
        {
            EffectInfo e;
            e.id = "police"; e.name = "Police Strobe";
            e.description = "Alternating red and blue strobe bursts.";
            e.params = {
                ParamDef::color ("color_a", "Color A", 255, 0, 0),
                ParamDef::color ("color_b", "Color B", 0, 0, 255),
                ParamDef::choice("pattern", "Pattern", { "Split halves", "Whole zone", "Quadrants" }, 0),
                ParamDef::slider("flashes", "Flashes per side", 1, 6, 3),
                ParamDef::toggle("white",   "Add white burst", false),
            };
            e.create = maker<PoliceEffect>();
            list.push_back(e);
        }

        registerPackA(list);
        registerPackB(list);
        registerPackC(list);
        registerPackD(list);

        return list;
    }();

    return effects;
}

int findEffect(const std::string& id)
{
    const std::vector<EffectInfo>& r = registry();
    for(size_t i = 0; i < r.size(); i++)
    {
        if(r[i].id == id) return (int)i;
    }
    return -1;
}

ParamValues defaultParams(const EffectInfo& info)
{
    ParamValues v;
    for(const ParamDef& d : info.params)
    {
        if(d.type == ParamType::Color) v.col[d.key] = d.defColor;
        else                           v.num[d.key] = d.def;
    }
    return v;
}

}
