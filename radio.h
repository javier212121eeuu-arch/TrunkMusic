#pragma once

#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/gta_base/Rect.h>
#include <aml-psdk/gta_base/RGBA.h>

enum
{
    BTN_PREV = 0,
    BTN_PAUSE,
    BTN_NEXT,
    BTN_VOLDOWN,
    BTN_VOLUP,
    BTN_COUNT
};

struct Box
{
    float l, t, r, b;
};

static Box g_panel;
static Box g_btn[BTN_COUNT];
static Box g_volBar;

static int g_flashBtn = -1;
static long long g_flashUntil = 0;
static long long g_lastPress = 0;

// Posición normalizada y escala del panel.
static float g_panelX = -1.0f;
static float g_panelY = -1.0f;
static float g_panelScale = 1.0f;
static bool g_panelInitialized = false;

// Estado del gesto táctil.
static bool g_dragging = false;
static bool g_resizing = false;
static int g_touchId = -1;

static float g_touchStartX = 0.0f;
static float g_touchStartY = 0.0f;
static float g_startPanelX = 0.0f;
static float g_startPanelY = 0.0f;
static float g_startScale = 1.0f;

static long long NowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void LoadPanelSettings()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicPanel.cfg", kBaseDir);

    FILE* f = fopen(path, "r");
    if (!f)
        return;

    float nx = 0.5f;
    float ny = 0.03f;
    float scale = 1.0f;

    if (fscanf(f, "%f %f %f", &nx, &ny, &scale) == 3)
    {
        g_panelX = nx * (float)RsGlobal.maximumWidth;
        g_panelY = ny * (float)RsGlobal.maximumHeight;

        if (scale < 0.60f) scale = 0.60f;
        if (scale > 1.70f) scale = 1.70f;

        g_panelScale = scale;
        g_panelInitialized = true;
    }

    fclose(f);
}

static void SavePanelSettings()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;

    if (W <= 0.0f || H <= 0.0f)
        return;

    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicPanel.cfg", kBaseDir);

    FILE* f = fopen(path, "w");
    if (!f)
    {
        Log("No se pudo guardar la posición del panel.");
        return;
    }

    fprintf(f, "%.6f %.6f %.3f\n",
            g_panelX / W,
            g_panelY / H,
            g_panelScale);

    fclose(f);
    Log("Posición y tamaño del panel guardados.");
}

static void Layout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;

    if (W <= 0.0f || H <= 0.0f)
        return;

    float pw = W * 0.28f * g_panelScale;
    float ph = H * 0.17f * g_panelScale;

    if (!g_panelInitialized)
    {
        g_panelX = W * 0.5f - pw * 0.5f;
        g_panelY = H * 0.03f;
        g_panelInitialized = true;
    }

    // Mantener el panel dentro de la pantalla.
    if (pw > W) pw = W;
    if (ph > H) ph = H;

    if (g_panelX < 0.0f) g_panelX = 0.0f;
    if (g_panelY < 0.0f) g_panelY = 0.0f;

    if (g_panelX + pw > W) g_panelX = W - pw;
    if (g_panelY + ph > H) g_panelY = H - ph;

    float px = g_panelX;
    float py = g_panelY;

    g_panel = { px, py, px + pw, py + ph };

    float m = pw * 0.03f;
    float bw = (pw - m * (BTN_COUNT + 1)) / BTN_COUNT;

    float bt = py + ph * 0.16f;
    float bb = bt + ph * 0.49f;

    for (int i = 0; i < BTN_COUNT; i++)
    {
        float l = px + m + i * (bw + m);
        g_btn[i] = { l, bt, l + bw, bb };
    }

    g_volBar = {
        px + m,
        py + ph * 0.77f,
        px + pw - m,
        py + ph * 0.87f
    };
}

static void FillBox(float l, float t, float r, float b, const CRGBA& c)
{
    CRect rc(l, t, r, b);
    CSprite2d::DrawRect(rc, c);
}

static void FillBox(const Box& bx, const CRGBA& c)
{
    FillBox(bx.l, bx.t, bx.r, bx.b, c);
}

static void Wedge(float cx, float cy, float s, int dir, const CRGBA& c)
{
    for (int j = 0; j < 5; j++)
    {
        float factor = (dir > 0)
            ? (1.0f - 0.2f * j)
            : (0.2f + 0.2f * j);

        float hh = s * 0.5f * factor;
        float x0 = cx - s * 0.5f + j * s * 0.2f;

        FillBox(x0, cy - hh, x0 + s * 0.2f, cy + hh, c);
    }
}

static void DrawIcon(int i, const Box& b, const CRGBA& w)
{
    float cx = (b.l + b.r) * 0.5f;
    float cy = (b.t + b.b) * 0.5f;

    float s = (b.b - b.t) * 0.55f;
    if (s > (b.r - b.l) * 0.55f)
        s = (b.r - b.l) * 0.55f;

    switch (i)
    {
        case BTN_PREV:
            FillBox(cx - s * 0.5f, cy - s * 0.5f,
                    cx - s * 0.36f, cy + s * 0.5f, w);
            Wedge(cx + s * 0.07f, cy, s * 0.8f, -1, w);
            break;

        case BTN_NEXT:
            Wedge(cx - s * 0.07f, cy, s * 0.8f, +1, w);
            FillBox(cx + s * 0.36f, cy - s * 0.5f,
                    cx + s * 0.5f, cy + s * 0.5f, w);
            break;

        case BTN_PAUSE:
            if (g_paused.load())
                Wedge(cx, cy, s * 0.9f, +1, w);
            else
            {
                FillBox(cx - s * 0.30f, cy - s * 0.5f,
                        cx - s * 0.10f, cy + s * 0.5f, w);
                FillBox(cx + s * 0.10f, cy - s * 0.5f,
                        cx + s * 0.30f, cy + s * 0.5f, w);
            }
            break;

        case BTN_VOLDOWN:
            FillBox(cx - s * 0.4f, cy - s * 0.07f,
                    cx + s * 0.4f, cy + s * 0.07f, w);
            break;

        case BTN_VOLUP:
            FillBox(cx - s * 0.4f, cy - s * 0.07f,
                    cx + s * 0.4f, cy + s * 0.07f, w);
            FillBox(cx - s * 0.07f, cy - s * 0.4f,
                    cx + s * 0.07f, cy + s * 0.4f, w);
            break;
    }
}

// La radio solo existe mientras estás dentro de un carro vivo.
static bool RadioVisible()
{
    return g_inVeh.load() && g_showRadio.load();
}

static void OnDraw()
{
    static bool sizeLogged = false;

    if (!sizeLogged)
    {
        sizeLogged = true;

        char b[120];
        snprintf(b, sizeof(b), "PANTALLA %d x %d",
                 (int)RsGlobal.maximumWidth,
                 (int)RsGlobal.maximumHeight);
        Log(b);
    }

    if (!RadioVisible())
        return;

    Layout();

    long long now = NowMs();

    CRGBA bg(0, 0, 0, 170);
    CRGBA btnC(45, 45, 45, 225);
    CRGBA flashC(200, 200, 200, 235);
    CRGBA white(255, 255, 255, 255);
    CRGBA barBg(70, 70, 70, 210);
    CRGBA barFill(80, 200, 120, 255);
    CRGBA grip(190, 190, 190, 230);

    FillBox(g_panel, bg);

    // Asa para mover el panel: más grande y más visible.
    // Se puede arrastrar desde cualquier zona libre, no solo desde aquí.
    float cx = (g_panel.l + g_panel.r) * 0.5f;
    float gw = (g_panel.r - g_panel.l) * 0.10f;
    FillBox(cx - gw, g_panel.t + 6.0f,
            cx + gw, g_panel.t + 11.0f, grip);

    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool flash = (g_flashBtn == i && now < g_flashUntil);
        FillBox(g_btn[i], flash ? flashC : btnC);
        DrawIcon(i, g_btn[i],
                 flash ? CRGBA(0, 0, 0, 255) : white);
    }

    FillBox(g_volBar, barBg);

    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    FillBox(g_volBar.l, g_volBar.t,
            g_volBar.l + (g_volBar.r - g_volBar.l) * frac,
            g_volBar.b, barFill);

    // Marca de redimensionamiento en la esquina inferior derecha.
    float rx = g_panel.r;
    float by = g_panel.b;

    for (int i = 0; i < 3; i++)
    {
        float off = 5.0f + i * 4.0f;
        FillBox(rx - off - 3.0f, by - 3.0f,
                rx - 3.0f, by - off - 3.0f, white);
    }
}

static std::atomic<int> g_touchLogs{0};

static void OnTouch(int actionType, int trackNum, int x, int y)
{
    // En este proyecto: 2 = inicio del toque, 3 = movimiento.
    // Cualquier otro valor se trata como fin/cancelación del toque.
    if (actionType != 3 && g_touchLogs.fetch_add(1) < 60)
    {
        char b[160];
        snprintf(b, sizeof(b),
                 "TOQUE accion=%d dedo=%d x=%d y=%d",
                 actionType, trackNum, x, y);
        Log(b);
    }

    // Si la radio se oculta (bajaste o explotó el carro), cancelar cualquier gesto.
    if (!RadioVisible())
    {
        g_dragging = false;
        g_resizing = false;
        g_touchId = -1;
        return;
    }

    float fx = (float)x;
    float fy = (float)y;

    if (actionType == 3)
    {
        if (g_touchId != trackNum)
            return;

        if (g_dragging)
        {
            g_panelX = g_startPanelX + (fx - g_touchStartX);
            g_panelY = g_startPanelY + (fy - g_touchStartY);
            Layout();
            return;
        }

        if (g_resizing)
        {
            float W = (float)RsGlobal.maximumWidth;
            float H = (float)RsGlobal.maximumHeight;

            if (W <= 0.0f || H <= 0.0f)
                return;

            float dx = (fx - g_touchStartX) / W;
            float dy = (fy - g_touchStartY) / H;

            g_panelScale = g_startScale + (dx + dy) * 1.5f;

            if (g_panelScale < 0.60f) g_panelScale = 0.60f;
            if (g_panelScale > 1.70f) g_panelScale = 1.70f;

            Layout();
            return;
        }

        return;
    }

    // Fin o cancelación del gesto: guardar la nueva posición/escala.
    if (actionType != 2)
    {
        bool changed = g_dragging || g_resizing;

        g_dragging = false;
        g_resizing = false;
        g_touchId = -1;

        if (changed)
        {
            Layout();
            SavePanelSettings();
        }
        return;
    }

    Layout();

    if (fx < g_panel.l || fx > g_panel.r ||
        fy < g_panel.t || fy > g_panel.b)
        return;

    float pw = g_panel.r - g_panel.l;
    float ph = g_panel.b - g_panel.t;

    // Esquina inferior derecha: cambiar tamaño.
    if (fx >= g_panel.r - pw * 0.13f &&
        fy >= g_panel.b - ph * 0.16f)
    {
        g_resizing = true;
        g_dragging = false;
        g_touchId = trackNum;

        g_touchStartX = fx;
        g_touchStartY = fy;
        g_startScale = g_panelScale;
        return;
    }

    // Botones: tocar uno ejecuta su acción.
    long long now = NowMs();

    for (int i = 0; i < BTN_COUNT; i++)
    {
        const Box& bx = g_btn[i];

        if (fx >= bx.l && fx <= bx.r &&
            fy >= bx.t && fy <= bx.b)
        {
            if (now - g_lastPress < 250)
                return;

            g_lastPress = now;
            g_flashBtn = i;
            g_flashUntil = now + 150;

            if (i == BTN_PREV)
                g_cmd = 2;
            else if (i == BTN_NEXT)
                g_cmd = 1;
            else if (i == BTN_PAUSE)
                g_cmd = 3;
            else if (i == BTN_VOLDOWN)
            {
                float v = g_userVol.load() - kUserVolStep;
                g_userVol = (v < 0.0f) ? 0.0f : v;
            }
            else if (i == BTN_VOLUP)
            {
                float v = g_userVol.load() + kUserVolStep;
                g_userVol = (v > kUserVolMax) ? kUserVolMax : v;
            }

            char b[80];
            snprintf(b, sizeof(b), "RADIO boton=%d vol=%.1f",
                     i, g_userVol.load());
            Log(b);
            return;
        }
    }

    // Cualquier otra zona del panel (franja superior, espacios entre botones,
    // barra de volumen, parte de abajo): mover el panel.
    g_dragging = true;
    g_resizing = false;
    g_touchId = trackNum;

    g_touchStartX = fx;
    g_touchStartY = fy;
    g_startPanelX = g_panelX;
    g_startPanelY = g_panelY;
}
