#pragma once

#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/gta_base/Rect.h>
#include <aml-psdk/gta_base/RGBA.h>

enum { BTN_PREV = 0, BTN_PAUSE, BTN_NEXT, BTN_VOLDOWN, BTN_VOLUP, BTN_COUNT };

struct Box { float l, t, r, b; };
static Box g_panel;
static Box g_btn[BTN_COUNT];
static Box g_volBar;
static int g_flashBtn = -1;
static long long g_flashUntil = 0;
static long long g_lastPress = 0;

static long long NowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void Layout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    float pw = W * 0.28f;
    float ph = H * 0.17f;
    float px = W * 0.5f - pw * 0.5f;
    float py = H * 0.03f;
    g_panel = { px, py, px + pw, py + ph };

    float m = pw * 0.03f;
    float bw = (pw - m * (BTN_COUNT + 1)) / BTN_COUNT;
    float bt = py + ph * 0.10f;
    float bb = bt + ph * 0.55f;
    for (int i = 0; i < BTN_COUNT; i++)
    {
        float l = px + m + i * (bw + m);
        g_btn[i] = { l, bt, l + bw, bb };
    }
    g_volBar = { px + m, py + ph * 0.78f, px + pw - m, py + ph * 0.88f };
}

static void FillBox(float l, float t, float r, float b, const CRGBA& c)
{
    CRect rc(l, t, r, b);
    CSprite2d::DrawRect(rc, c);
}

static void FillBox(const Box& bx, const CRGBA& c) { FillBox(bx.l, bx.t, bx.r, bx.b, c); }

// triangulo hecho con 5 tiras: dir=+1 apunta a la derecha, -1 a la izquierda; s = ancho total
static void Wedge(float cx, float cy, float s, int dir, const CRGBA& c)
{
    for (int j = 0; j < 5; j++)
    {
        float factor = (dir > 0) ? (1.0f - 0.2f * j) : (0.2f + 0.2f * j);
        float hh = s * 0.5f * factor;
        float x0 = cx - s * 0.5f + j * s * 0.2f;
        FillBox(x0, cy - hh, x0 + s * 0.2f, cy + hh, c);
    }
}

static void DrawIcon(int i, const Box& b, const CRGBA& w)
{
    float cx = (b.l + b.r) * 0.5f, cy = (b.t + b.b) * 0.5f;
    float s = (b.b - b.t) * 0.55f;
    if (s > (b.r - b.l) * 0.55f) s = (b.r - b.l) * 0.55f;

    switch (i)
    {
    case BTN_PREV:
        FillBox(cx - s * 0.5f, cy - s * 0.5f, cx - s * 0.36f, cy + s * 0.5f, w);
        Wedge(cx + s * 0.07f, cy, s * 0.8f, -1, w);
        break;
    case BTN_NEXT:
        Wedge(cx - s * 0.07f, cy, s * 0.8f, +1, w);
        FillBox(cx + s * 0.36f, cy - s * 0.5f, cx + s * 0.5f, cy + s * 0.5f, w);
        break;
    case BTN_PAUSE:
        if (g_paused.load())
            Wedge(cx, cy, s * 0.9f, +1, w);
        else
        {
            FillBox(cx - s * 0.30f, cy - s * 0.5f, cx - s * 0.10f, cy + s * 0.5f, w);
            FillBox(cx + s * 0.10f, cy - s * 0.5f, cx + s * 0.30f, cy + s * 0.5f, w);
        }
        break;
    case BTN_VOLDOWN:
        FillBox(cx - s * 0.4f, cy - s * 0.07f, cx + s * 0.4f, cy + s * 0.07f, w);
        break;
    case BTN_VOLUP:
        FillBox(cx - s * 0.4f, cy - s * 0.07f, cx + s * 0.4f, cy + s * 0.07f, w);
        FillBox(cx - s * 0.07f, cy - s * 0.4f, cx + s * 0.07f, cy + s * 0.4f, w);
        break;
    }
}

static void OnDraw()
{
    static bool sizeLogged = false;
    if (!sizeLogged)
    {
        sizeLogged = true;
        char b[120];
        snprintf(b, sizeof(b), "PANTALLA %d x %d", (int)RsGlobal.maximumWidth, (int)RsGlobal.maximumHeight);
        Log(b);
    }

    if (!g_inVeh) return;

    Layout();
    long long now = NowMs();

    CRGBA bg(0, 0, 0, 170);
    CRGBA btnC(45, 45, 45, 225);
    CRGBA flashC(200, 200, 200, 235);
    CRGBA white(255, 255, 255, 255);
    CRGBA barBg(70, 70, 70, 210);
    CRGBA barFill(80, 200, 120, 255);

    FillBox(g_panel, bg);
    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool flash = (g_flashBtn == i && now < g_flashUntil);
        FillBox(g_btn[i], flash ? flashC : btnC);
        DrawIcon(i, g_btn[i], flash ? CRGBA(0, 0, 0, 255) : white);
    }

    FillBox(g_volBar, barBg);
    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    FillBox(g_volBar.l, g_volBar.t, g_volBar.l + (g_volBar.r - g_volBar.l) * frac, g_volBar.b, barFill);
}

static std::atomic<int> g_touchLogs{0};

static void OnTouch(int actionType, int trackNum, int x, int y)
{
    // log corto: solo toques que no son "mover" (accion 3)
    if (actionType != 3 && g_touchLogs.fetch_add(1) < 60)
    {
        char b[160];
        snprintf(b, sizeof(b), "TOQUE accion=%d dedo=%d x=%d y=%d", actionType, trackNum, x, y);
        Log(b);
    }

    if (!g_inVeh) return;
    if (actionType != 2) return;   // 2 = el dedo toca la pantalla

    long long now = NowMs();
    if (now - g_lastPress < 250) return;

    Layout();
    float fx = (float)x, fy = (float)y;
    for (int i = 0; i < BTN_COUNT; i++)
    {
        const Box& bx = g_btn[i];
        if (fx >= bx.l && fx <= bx.r && fy >= bx.t && fy <= bx.b)
        {
            g_lastPress = now;
            g_flashBtn = i;
            g_flashUntil = now + 150;
            if (i == BTN_PREV) g_cmd = 2;
            else if (i == BTN_NEXT) g_cmd = 1;
            else if (i == BTN_PAUSE) g_cmd = 3;
            else if (i == BTN_VOLDOWN)
            {
                float v = g_userVol.load() - kUserVolStep;
                g_userVol = v < 0.0f ? 0.0f : v;
            }
            else if (i == BTN_VOLUP)
            {
                float v = g_userVol.load() + kUserVolStep;
                g_userVol = v > kUserVolMax ? kUserVolMax : v;
            }
            char b[80];
            snprintf(b, sizeof(b), "RADIO boton=%d vol=%.1f", i, g_userVol.load());
            Log(b);
            return;
        }
    }
}
