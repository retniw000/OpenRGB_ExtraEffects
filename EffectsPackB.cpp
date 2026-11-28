/*---------------------------------------------------------*\
| EffectsPackB.cpp                                          |
|                                                           |
|   Theater Chase, Rainbow Rings, Glitter, Confetti,        |
|   DNA Helix, Block Stack, Snake, Pong, Fake Equalizer,    |
|   Radar Sweep                                             |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <deque>

#include "EffectUtil.h"

namespace xfx
{
namespace
{

/*=========================================================*\
| Theater Chase                                             |
\*=========================================================*/
class TheaterChaseEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float spacing = std::max(2.0f, std::round(p.get("spacing", 3)));
        int   mode    = p.choice("color_mode");
        Color a       = p.color("color_a");
        Color b       = p.color("color_b");
        Color bg      = p.color("background");
        bool  soft    = p.flag("soft");
        float t       = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float s   = (float)x + (H > 1 ? (float)y : 0.0f);
                float pos = s - t * 6.0f;
                float k   = fractf(pos / spacing);
                float br  = soft ? std::pow(0.5f + 0.5f * std::cos(TAU_F * k), 3.0f) : (k * spacing < 1.0f ? 1.0f : 0.0f);

                Color col;
                switch(mode)
                {
                    case 1:  col = a; break;
                    case 2:  col = (((int)std::floor(pos / spacing) % 2 + 2) % 2) ? b : a; break;
                    default: col = hsv(s / (float)std::max(W, 8) + t * 0.1f, 1.0f, 1.0f); break;
                }
                c.at(x, y) = mix(bg, col, br);
            }
        }
    }
};

/*=========================================================*\
| Rainbow Rings                                             |
\*=========================================================*/
class RainbowRingsEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float density  = 1.0f + p.get("density", 50) / 100.0f * 6.0f;
        float contrast = p.get("contrast", 50) / 100.0f;
        float sat      = p.get("saturation", 100) / 100.0f;
        float t        = (float)f.time;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                float px, py;
                centered(x, y, W, H, px, py);
                float r    = std::sqrt(px * px + py * py) * 2.0f;
                float band = 0.5f + 0.5f * std::sin(TAU_F * (r * density - t * 0.8f));
                c.at(x, y) = hsv(r * density * 0.5f - t * 0.4f, sat, 1.0f - contrast * (1.0f - band));
            }
        }
    }
};

/*=========================================================*\
| Glitter                                                   |
\*=========================================================*/
class GlitterEffect : public Effect
{
    std::vector<float> sparkle;

public:
    void reset(int w, int h) override { Effect::reset(w, h); sparkle.assign((size_t)W * H, 0.0f); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   mode    = p.choice("base_mode");
        Color base    = p.color("base");
        Color spark   = p.color("sparkle");
        float rate    = (0.02f + p.get("density", 40) / 100.0f * 0.3f) * (float)(W * H);
        float bb      = p.get("base_brightness", 60) / 100.0f;
        float t       = (float)f.time;

        float k = keep30(0.75f, f.dt);
        for(float& s : sparkle) s *= k;

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n; i++) sparkle[(size_t)randInt(0, W * H - 1)] = 1.0f;

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                Color b;
                switch(mode)
                {
                    case 1:  b = hsv(t * 0.05f, 1.0f, bb);                       break;
                    case 2:  b = hsv(uCoord(x, W) * 0.5f + t * 0.05f, 1.0f, bb); break;
                    default: b = base * bb;                                      break;
                }
                c.at(x, y) = mix(b, spark, sparkle[(size_t)y * W + x]);
            }
        }
    }
};

/*=========================================================*\
| Confetti                                                  |
\*=========================================================*/
class ConfettiEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float rate = (1.0f + p.get("density", 40) / 100.0f * 30.0f) * (float)(W * H) / 60.0f;
        float fade = p.get("fade", 40) / 100.0f;
        int   pal  = p.choice("palette");
        float t    = (float)f.time;

        c.scale(keep30(0.97f - fade * 0.25f, f.dt));

        int n = spawnCount(rate, f.dt);
        for(int i = 0; i < n; i++)
        {
            float h, s = 1.0f;
            switch(pal)
            {
                case 1:  h = rand01() < 0.8f ? randRange(0.0f, 0.12f) : randRange(0.92f, 1.0f); break;
                case 2:  h = randRange(0.45f, 0.75f);                                           break;
                case 3:  h = rand01(); s = 0.4f;                                                break;
                default: h = t * 0.05f + randRange(0.0f, 0.4f);                                 break;
            }
            int x = randInt(0, W - 1), y = randInt(0, H - 1);
            c.at(x, y) = maxColor(c.at(x, y), hsv(h, s, 1.0f));
        }
    }
};

/*=========================================================*\
| DNA Helix                                                 |
\*=========================================================*/
class DnaEffect : public Effect
{
public:
    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color a      = p.color("color_a");
        Color b      = p.color("color_b");
        float lambda = 4.0f + (100.0f - p.get("twist", 50)) / 100.0f * 16.0f;
        bool  rungs  = p.flag("rungs");
        float t      = (float)f.time;

        for(int x = 0; x < W; x++)
        {
            float ph = TAU_F * (float)x / lambda - t * 2.0f;
            float sv = std::sin(ph), cv = std::cos(ph);

            if(H > 1)
            {
                float cy  = (H - 1) * 0.5f, amp = (H - 1) * 0.5f * 0.9f;
                float y1  = cy + amp * sv, y2 = cy - amp * sv;
                float b1  = 0.55f + 0.45f * cv, b2 = 0.55f - 0.45f * cv;
                for(int y = 0; y < H; y++)
                {
                    float k1 = std::exp(-((y - y1) * (y - y1)) / 0.5f) * b1;
                    float k2 = std::exp(-((y - y2) * (y - y2)) / 0.5f) * b2;
                    Color col = (k1 >= k2) ? a * k1 : b * k2;
                    if(rungs && (x % 2 == 0))
                    {
                        float lo = std::min(y1, y2), hi = std::max(y1, y2);
                        if(y > lo && y < hi)
                        {
                            float m = (y - y1) / (y2 - y1 + 1e-4f);
                            col = maxColor(col, mix(a, b, clamp01(m)) * 0.25f);
                        }
                    }
                    c.at(x, y) = col;
                }
            }
            else
            {
                c.at(x, 0) = mix(b, a, 0.5f + 0.5f * sv) * (0.25f + 0.75f * std::fabs(sv));
            }
        }
    }
};

/*=========================================================*\
| Block Stack                                               |
\*=========================================================*/
class BlockStackEffect : public Effect
{
    std::vector<char>  occ;
    std::vector<Color> cols;
    struct Piece { int x, len; float y; Color c; bool active; } piece { 0, 1, -1.0f, Color(), false };
    std::vector<int>   clearing;
    float              clearTimer = 0.0f;
    float              resetTimer = 0.0f;
    int                colorIdx   = 0;

    int top(int x) const
    {
        for(int y = 0; y < H; y++) if(occ[(size_t)y * W + x]) return y;
        return H;
    }
    int landRow(int x0, int len) const
    {
        int r = H;
        for(int x = x0; x < x0 + len; x++) r = std::min(r, top(x));
        return r - 1;
    }

    void newPiece(int mode, const Color& custom)
    {
        piece.len = (W >= 3) ? randInt(1, std::min(3, W)) : 1;
        int best = -2, bestX = 0, ties = 0;
        for(int x0 = 0; x0 <= W - piece.len; x0++)
        {
            int lr = landRow(x0, piece.len);
            if(lr > best)          { best = lr; bestX = x0; ties = 1; }
            else if(lr == best)    { ties++; if(randInt(1, ties) == 1) bestX = x0; }
        }
        piece.x      = (rand01() < 0.8f) ? bestX : randInt(0, W - piece.len);
        piece.y      = -1.0f;
        piece.c      = (mode == 1) ? custom : hsv((float)(colorIdx++ % 7) / 7.0f, 0.9f, 1.0f);
        piece.active = true;
    }

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        occ.assign((size_t)W * H, 0);
        cols.assign((size_t)W * H, Color());
        piece.active = false;
        clearing.clear();
        clearTimer = resetTimer = 0.0f;
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        int   mode   = p.choice("color_mode");
        Color custom = p.color("color");
        Color bg     = p.color("background");
        float v      = 4.0f + 0.3f * H;
        float fadeK  = 1.0f;

        if(resetTimer > 0.0f)
        {
            resetTimer -= f.dt;
            fadeK = std::max(0.0f, resetTimer / 0.6f);
            if(resetTimer <= 0.0f) { std::fill(occ.begin(), occ.end(), 0); piece.active = false; }
        }
        else if(clearTimer > 0.0f)
        {
            clearTimer -= f.dt;
            if(clearTimer <= 0.0f)
            {
                for(int row : clearing)
                {
                    for(int y = row; y > 0; y--)
                        for(int x = 0; x < W; x++)
                        {
                            occ [(size_t)y * W + x] = occ [(size_t)(y - 1) * W + x];
                            cols[(size_t)y * W + x] = cols[(size_t)(y - 1) * W + x];
                        }
                    for(int x = 0; x < W; x++) occ[x] = 0;
                }
                clearing.clear();
            }
        }
        else
        {
            if(!piece.active) newPiece(mode, custom);

            int target = landRow(piece.x, piece.len);
            if(target < 0)
            {
                resetTimer   = 0.6f;
                piece.active = false;
            }
            else
            {
                piece.y += v * f.dt;
                if(piece.y >= (float)target)
                {
                    for(int x = piece.x; x < piece.x + piece.len; x++)
                    {
                        occ [(size_t)target * W + x] = 1;
                        cols[(size_t)target * W + x] = piece.c;
                    }
                    piece.active = false;

                    for(int y = 0; y < H; y++)
                    {
                        bool full = true;
                        for(int x = 0; x < W && full; x++) full = occ[(size_t)y * W + x] != 0;
                        if(full) clearing.push_back(y);
                    }
                    if(!clearing.empty()) clearTimer = 0.3f;
                }
            }
        }

        c.fill(bg);
        for(int y = 0; y < H; y++)
            for(int x = 0; x < W; x++)
                if(occ[(size_t)y * W + x]) c.at(x, y) = cols[(size_t)y * W + x] * fadeK;

        if(clearTimer > 0.0f)
        {
            float fl = 0.5f + 0.5f * std::cos(clearTimer * 40.0f);
            for(int row : clearing)
                for(int x = 0; x < W; x++) c.at(x, row) = mix(c.at(x, row), white(), fl);
        }

        if(piece.active)
        {
            int py = (int)std::floor(piece.y);
            if(py >= 0 && py < H)
                for(int x = piece.x; x < piece.x + piece.len; x++) c.at(x, py) = piece.c;
        }
    }
};

/*=========================================================*\
| Snake                                                     |
\*=========================================================*/
class SnakeEffect : public Effect
{
    std::deque<int>   body;
    std::vector<char> occ;
    int               food   = -1;
    int               dir    = 0;
    float             acc    = 0.0f;
    float             death  = 0.0f;

    void placeFood()
    {
        std::vector<int> free;
        for(int i = 0; i < W * H; i++) if(!occ[i]) free.push_back(i);
        food = free.empty() ? -1 : free[randInt(0, (int)free.size() - 1)];
    }

    void init()
    {
        body.clear();
        occ.assign((size_t)W * H, 0);
        int cy = H / 2, cx = W / 2;
        for(int i = 0; i < std::min(3, W); i++)
        {
            int x = std::max(0, cx - i);
            int idx = cy * W + x;
            if(!occ[idx]) { body.push_back(idx); occ[idx] = 1; }
        }
        dir   = 0;
        death = 0.0f;
        placeFood();
    }

    int torusDist(int a, int b) const
    {
        int ax = a % W, ay = a / W, bx = b % W, by = b / W;
        int dx = std::abs(ax - bx), dy = std::abs(ay - by);
        return std::min(dx, W - dx) + std::min(dy, H - dy);
    }

    void step()
    {
        static const int DX[4] = { 1, 0, -1, 0 };
        static const int DY[4] = { 0, 1, 0, -1 };

        int head = body.front();
        int hx = head % W, hy = head / W;

        std::vector<int> options;
        int bestD = 1 << 30;
        std::vector<int> best;
        for(int d = 0; d < 4; d++)
        {
            if(H == 1 && (d == 1 || d == 3)) continue;
            if(d == (dir + 2) % 4 && body.size() > 1) continue;
            int nx = (hx + DX[d] + W) % W, ny = (hy + DY[d] + H) % H;
            int ni = ny * W + nx;
            bool tailMoves = (ni == body.back() && ni != food);
            if(occ[ni] && !tailMoves) continue;
            options.push_back(d);
            int dist = (food >= 0) ? torusDist(ni, food) : 0;
            if(dist < bestD) { bestD = dist; best.assign(1, d); }
            else if(dist == bestD) best.push_back(d);
        }

        if(options.empty()) { death = 0.8f; return; }

        int d = (rand01() < 0.1f) ? options[randInt(0, (int)options.size() - 1)] : best[randInt(0, (int)best.size() - 1)];
        dir = d;
        int ni = ((hy + DY[d] + H) % H) * W + (hx + DX[d] + W) % W;

        if(ni == food)
        {
            body.push_front(ni);
            occ[ni] = 1;
            placeFood();
            if((int)body.size() >= (W * H * 6) / 10 || food < 0) death = 0.8f;
        }
        else
        {
            occ[body.back()] = 0;
            body.pop_back();
            body.push_front(ni);
            occ[ni] = 1;
        }
    }

public:
    void reset(int w, int h) override { Effect::reset(w, h); init(); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color snake   = p.color("color");
        Color headC   = p.color("head_color");
        Color foodC   = p.color("food_color");
        bool  rainbow = p.flag("rainbow");
        float t       = (float)f.time;
        float rate    = 6.0f + 0.1f * std::max(W, H);

        if(death > 0.0f)
        {
            death -= f.dt;
            if(death <= 0.0f) init();
        }
        else
        {
            acc += f.dt;
            int guard = 0;
            while(acc >= 1.0f / rate && guard++ < 8 && death <= 0.0f)
            {
                acc -= 1.0f / rate;
                step();
            }
        }

        c.fill(Color());

        if(food >= 0) c.at(food % W, food / W) = foodC * (0.6f + 0.4f * std::sin(t * 8.0f));

        int i = 0;
        for(int idx : body)
        {
            Color col = (i == 0) ? headC : (rainbow ? hsv(i * 0.04f + t * 0.1f, 1.0f, 1.0f) : snake * std::max(0.35f, 1.0f - i * 0.02f));
            if(death > 0.0f) col = (std::fmod(death, 0.2f) < 0.1f) ? Color(1, 0, 0) : white();
            c.at(idx % W, idx / W) = col;
            i++;
        }
    }
};

/*=========================================================*\
| Pong                                                      |
\*=========================================================*/
class PongEffect : public Effect
{
    float bx = 0, by = 0, vx = 0, vy = 0, p1 = 0, p2 = 0;
    float flash = 0.0f;
    int   flashSide = 0;

    void serve(int toward)
    {
        bx = (W - 1) * 0.5f;
        by = (H - 1) * 0.5f;
        float sp = 4.0f + 0.3f * W;
        vx = sp * (float)toward;
        vy = (H > 1) ? randRange(-0.6f, 0.6f) * sp : 0.0f;
    }

public:
    void reset(int w, int h) override
    {
        Effect::reset(w, h);
        p1 = p2 = (H - 1) * 0.5f;
        serve(rand01() < 0.5f ? -1 : 1);
    }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color ballC   = p.color("ball_color");
        Color paddleC = p.color("paddle_color");
        float trail   = p.get("trail", 40) / 100.0f;
        bool  arena   = (H > 1 && W > 3);

        int   steps = std::max(1, (int)std::ceil(f.dt / 0.01f));
        float h     = f.dt / steps;

        for(int s = 0; s < steps; s++)
        {
            bx += vx * h;
            by += vy * h;

            if(arena)
            {
                if(by < 0.0f)            { by = -by;                 vy =  std::fabs(vy); }
                if(by > (float)(H - 1))  { by = 2.0f * (H - 1) - by; vy = -std::fabs(vy); }

                float ph  = std::max(1.0f, H / 3.0f);
                float spd = 2.0f + 0.6f * H;
                float tgt1 = (vx < 0) ? by : (H - 1) * 0.5f;
                float tgt2 = (vx > 0) ? by : (H - 1) * 0.5f;
                p1 += std::max(-spd * h, std::min(spd * h, tgt1 - p1));
                p2 += std::max(-spd * h, std::min(spd * h, tgt2 - p2));

                if(bx <= 1.0f && vx < 0.0f)
                {
                    if(std::fabs(by - p1) <= ph * 0.5f + 0.5f) { bx = 1.0f; vx = std::fabs(vx) * 1.04f; vy += (by - p1) * 1.5f; }
                    else { flash = 0.4f; flashSide = 0; serve(1); }
                }
                if(bx >= (float)(W - 2) && vx > 0.0f)
                {
                    if(std::fabs(by - p2) <= ph * 0.5f + 0.5f) { bx = (float)(W - 2); vx = -std::fabs(vx) * 1.04f; vy += (by - p2) * 1.5f; }
                    else { flash = 0.4f; flashSide = 1; serve(-1); }
                }
                if(std::fabs(vx) > 3.0f * (4.0f + 0.3f * W)) serve(vx > 0 ? -1 : 1);
            }
            else
            {
                if(bx <= 0.0f && vx < 0.0f)            { bx = 0.0f;           vx =  std::fabs(vx) * 1.05f; flash = 0.15f; flashSide = 0; }
                if(bx >= (float)(W - 1) && vx > 0.0f)  { bx = (float)(W - 1); vx = -std::fabs(vx) * 1.05f; flash = 0.15f; flashSide = 1; }
                if(std::fabs(vx) > 4.0f * (4.0f + 0.3f * W)) serve(vx > 0 ? 1 : -1);
            }
        }
        flash = std::max(0.0f, flash - f.dt);

        if(trail > 0.0f) c.scale(keep30(0.4f + 0.5f * trail, f.dt));
        else             c.fill(Color());

        if(arena)
        {
            float ph = std::max(1.0f, H / 3.0f);
            for(int y = 0; y < H; y++)
            {
                if(std::fabs(y - p1) <= ph * 0.5f) c.at(0, y)     = paddleC;
                if(std::fabs(y - p2) <= ph * 0.5f) c.at(W - 1, y) = paddleC;
            }
            if(flash > 0.0f)
            {
                int x = (flashSide == 0) ? 0 : W - 1;
                for(int y = 0; y < H; y++) c.at(x, y) = Color(1, 0, 0) * (flash / 0.4f);
            }
        }
        else if(flash > 0.0f)
        {
            int x = (flashSide == 0) ? 0 : W - 1;
            for(int y = 0; y < H; y++) c.at(x, y) = paddleC;
        }

        splat(c, bx, by, ballC, 0.6f);
    }
};

/*=========================================================*\
| Fake Equalizer                                            |
\*=========================================================*/
class EqualizerEffect : public Effect
{
    std::vector<float> level, peak, hold;

public:
    void reset(int w, int h) override { Effect::reset(w, h); level.assign(W, 0.0f); peak.assign(W, 0.0f); hold.assign(W, 0.0f); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        float energy  = p.get("energy", 60) / 100.0f;
        int   mode    = p.choice("color_mode");
        Color custom  = p.color("color");
        bool  peaksOn = p.flag("peaks");
        float t       = (float)f.time;
        float beat    = std::exp(-fractf(t * 2.0f) * 5.0f);

        static const std::vector<Color> gyr = { Color(0, 1, 0), Color(1, 1, 0), Color(1, 0, 0) };

        c.fill(Color());

        for(int x = 0; x < W; x++)
        {
            float n  = clamp01((noise1(t * 2.5f + x * 1.7f, x + 5) - 0.2f) / 0.6f);
            float wl = (W > 1) ? 1.0f - 0.5f * (float)x / (W - 1) : 1.0f;
            float target = clamp01(0.1f + 0.6f * n * (0.6f + 0.4f * energy) + beat * 0.45f * energy * wl);

            if(target > level[x]) level[x] += (target - level[x]) * std::min(1.0f, f.dt * 25.0f);
            else                  level[x]  = std::max(target, level[x] - f.dt * 1.2f);

            if(level[x] >= peak[x]) { peak[x] = level[x]; hold[x] = 0.3f; }
            else if(hold[x] > 0.0f) hold[x] -= f.dt;
            else                    peak[x] = std::max(0.0f, peak[x] - f.dt * 0.4f);

            for(int y = 0; y < H; y++)
            {
                float fromBottom = (float)(H - 1 - y);
                float fill       = clamp01(level[x] * H - fromBottom);
                if(fill <= 0.0f) continue;
                float hgt = (H > 1) ? fromBottom / (H - 1) : level[x];
                Color col;
                switch(mode)
                {
                    case 1:  col = hsv((W > 1 ? (float)x / W : hgt) * 0.8f, 1.0f, 1.0f); break;
                    case 2:  col = custom;                                              break;
                    default: col = gradient(gyr, hgt);                                  break;
                }
                c.at(x, y) = col * fill;
            }

            if(peaksOn && peak[x] > 0.02f)
            {
                int py = H - 1 - std::min(H - 1, (int)std::floor(peak[x] * H - 1e-3f));
                c.at(x, py) = maxColor(c.at(x, py), Color(0.9f, 0.9f, 1.0f));
            }
        }
    }
};

/*=========================================================*\
| Radar Sweep                                               |
\*=========================================================*/
class RadarEffect : public Effect
{
    std::vector<float> blip;
    std::vector<float> target;

public:
    void reset(int w, int h) override { Effect::reset(w, h); blip.assign((size_t)W * H, 0.0f); target.assign((size_t)W * H, 0.0f); }

    void render(const FrameInfo& f, const ParamValues& p, Canvas& c) override
    {
        Color beam   = p.color("color");
        Color blipC  = p.color("blip_color");
        float trail  = p.get("trail", 50) / 100.0f;
        bool  blips  = p.flag("blips");
        float t      = (float)f.time;
        float theta  = t * 2.0f;
        float spread = 0.15f + trail * 1.2f;

        if(blips && spawnCount(0.6f, f.dt) > 0)
        {
            target[(size_t)randInt(0, W * H - 1)] = 3.0f;
        }

        float bk = keep30(0.93f, f.dt);

        for(int y = 0; y < H; y++)
        {
            for(int x = 0; x < W; x++)
            {
                size_t i = (size_t)y * W + x;
                float diff;
                if(H > 1)
                {
                    float px, py;
                    centered(x, y, W, H, px, py);
                    float a = std::atan2(py, px);
                    diff = std::fmod(theta - a + 4.0f * TAU_F, TAU_F);
                }
                else
                {
                    float s = fractf(t * 0.4f) * W;
                    diff = std::fmod(s - (float)x + 2.0f * W, (float)W) / W * TAU_F;
                }

                float k = std::exp(-diff / spread);

                if(target[i] > 0.0f)
                {
                    target[i] -= f.dt;
                    if(diff < 0.25f) blip[i] = 1.0f;
                }
                blip[i] *= bk;

                c.at(x, y) = maxColor(beam * k, blipC * blip[i]);
            }
        }
    }
};

}

void registerPackB(std::vector<EffectInfo>& list)
{
    list.push_back(makeEffect<TheaterChaseEffect>("theater", "Theater Chase",
        "Marquee-style lights chasing along, every Nth LED lit.",
        {
            ParamDef::slider("spacing",    "Spacing",   2, 8, 3),
            ParamDef::choice("color_mode", "Colors",    { "Rainbow", "Custom", "Two colors" }, 0),
            ParamDef::color ("color_a",    "Color A",   255, 180, 40),
            ParamDef::color ("color_b",    "Color B",   255, 0, 60),
            ParamDef::color ("background", "Background", 0, 0, 0),
            ParamDef::toggle("soft",       "Soft edges", false),
        }));

    list.push_back(makeEffect<RainbowRingsEffect>("rings", "Rainbow Rings",
        "Concentric rainbow rings flowing out from the center.",
        {
            ParamDef::slider("density",    "Ring density", 1, 100, 50),
            ParamDef::slider("contrast",   "Ring contrast", 0, 100, 50),
            ParamDef::slider("saturation", "Saturation",   0, 100, 100),
        }));

    list.push_back(makeEffect<GlitterEffect>("glitter", "Glitter",
        "A base color with bright sparkles popping on random LEDs.",
        {
            ParamDef::choice("base_mode",       "Base",            { "Custom color", "Rainbow cycle", "Rainbow wave" }, 0),
            ParamDef::color ("base",            "Base color",      0, 40, 140),
            ParamDef::color ("sparkle",         "Sparkle color",   255, 255, 255),
            ParamDef::slider("density",         "Sparkle density", 1, 100, 40),
            ParamDef::slider("base_brightness", "Base brightness", 0, 100, 60),
        }));

    list.push_back(makeEffect<ConfettiEffect>("confetti", "Confetti",
        "Random colored dots popping up and fading out.",
        {
            ParamDef::slider("density", "Density", 1, 100, 40),
            ParamDef::slider("fade",    "Fade speed", 1, 100, 40),
            ParamDef::choice("palette", "Palette", { "Rainbow", "Warm", "Cool", "Pastel" }, 0),
        }));

    list.push_back(makeEffect<DnaEffect>("dna", "DNA Helix",
        "Two intertwined strands twisting across your devices.",
        {
            ParamDef::color ("color_a", "Strand A", 0, 150, 255),
            ParamDef::color ("color_b", "Strand B", 255, 0, 120),
            ParamDef::slider("twist",   "Twist",    1, 100, 50),
            ParamDef::toggle("rungs",   "Show rungs", true),
        }));

    list.push_back(makeEffect<BlockStackEffect>("blocks", "Block Stack",
        "Tetris-style blocks fall and stack; full rows flash and clear.",
        {
            ParamDef::choice("color_mode", "Colors",      { "Rainbow", "Custom" }, 0),
            ParamDef::color ("color",      "Custom color", 0, 200, 255),
            ParamDef::color ("background", "Background",  0, 0, 0),
        }, true));

    list.push_back(makeEffect<SnakeEffect>("snake", "Snake",
        "The snake game playing itself: it chases food and grows.",
        {
            ParamDef::color ("color",      "Body",  0, 255, 0),
            ParamDef::color ("head_color", "Head",  200, 255, 200),
            ParamDef::color ("food_color", "Food",  255, 0, 0),
            ParamDef::toggle("rainbow",    "Rainbow body", false),
        }));

    list.push_back(makeEffect<PongEffect>("pong", "Pong",
        "Two AI paddles playing Pong on keyboards; a bouncing ball on strips.",
        {
            ParamDef::color ("ball_color",   "Ball",    255, 255, 255),
            ParamDef::color ("paddle_color", "Paddles", 0, 160, 255),
            ParamDef::slider("trail",        "Ball trail", 0, 100, 40),
        }));

    list.push_back(makeEffect<EqualizerEffect>("equalizer", "Fake Equalizer",
        "Bouncing equalizer bars with peak dots (simulated, no audio needed).",
        {
            ParamDef::slider("energy",     "Energy",  0, 100, 60),
            ParamDef::choice("color_mode", "Colors",  { "Green-Yellow-Red", "Rainbow", "Custom" }, 0),
            ParamDef::color ("color",      "Custom color", 0, 200, 255),
            ParamDef::toggle("peaks",      "Peak dots", true),
        }, true));

    list.push_back(makeEffect<RadarEffect>("radar", "Radar Sweep",
        "A rotating radar beam with a fading trail and blips that light up as it passes.",
        {
            ParamDef::color ("color",      "Beam", 0, 255, 80),
            ParamDef::color ("blip_color", "Blips", 255, 255, 255),
            ParamDef::slider("trail",      "Trail", 0, 100, 50),
            ParamDef::toggle("blips",      "Show blips", true),
        }));
}

}
