#pragma once

#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/gta_base/Rect.h>
#include <aml-psdk/gta_base/RGBA.h>
#include <aml-psdk/game_sa/engine/Font.h>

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

// Posición y escala del panel.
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
    float ph = pw * 0.26f; // proporción de radio de coche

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

    // Botones: franja inferior de la pantalla central.
    float dl = px + pw * 0.27f;
    float dr = px + pw * 0.80f;
    float bw = (dr - dl) / BTN_COUNT;

    for (int i = 0; i < BTN_COUNT; i++)
    {
        g_btn[i] = { dl + i * bw, py + ph * 0.66f,
                     dl + (i + 1) * bw, py + ph * 0.92f };
    }

    // Volumen: línea fina bajo el texto.
    g_volBar = { dl + 6.0f, py + ph * 0.58f, dr - 6.0f, py + ph * 0.62f };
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

static void FillCircle(float cx, float cy, float r, const CRGBA& c)
{
    int n = (int)(r * 2.0f);
    if (n < 1) return;

    float st = (r * 2.0f) / n;

    for (int i = 0; i < n; i++)
    {
        float y = -r + (i + 0.5f) * st;
        float hw = sqrtf(r * r - y * y);
        FillBox(cx - hw, cy + y, cx + hw, cy + y + st + 0.5f, c);
    }
}

static void VGrad(const Box& b, CRGBA a, CRGBA z, int steps = 12)
{
    float h = (b.b - b.t) / steps;

    for (int i = 0; i < steps; i++)
    {
        float t = (float)i / (steps - 1);

        CRGBA c((uint8_t)(a.r + (z.r - a.r) * t),
                (uint8_t)(a.g + (z.g - a.g) * t),
                (uint8_t)(a.b + (z.b - a.b) * t),
                (uint8_t)(a.a + (z.a - a.a) * t));

        FillBox(b.l, b.t + i * h, b.r, b.t + (i + 1) * h + 0.5f, c);
    }
}

// Ajusta estos numeros si el texto se ve muy grande o muy chico.
static const float kTitleScale = 0.45f;
static const float kSmallScale = 0.34f;
static const int kTitleMaxChars = 24;
static const int kArtistMaxChars = 30;

static void DrawText(float x, float y, float sx, float sy,
                     const CRGBA& c, const char* s)
{
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetWrapx(100000.0f);
    CFont::SetOrientation(1); // alineado a la izquierda
    CFont::SetFontStyle(1);
    CFont::SetScale(sx, sy);
    CFont::SetColor(c);
    CFont::PrintString(x, y, s);
}

static std::string Cut(const std::string& s, int maxc)
{
    if ((int)s.size() <= maxc) return s;
    return s.substr(0, maxc - 3) + "...";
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

// La radio solo existe mientras haya un carro vivo.
static bool RadioVisible()
{
    return g_showRadio.load();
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

    float px = g_panel.l, py = g_panel.t;
    float pw = g_panel.r - g_panel.l;
    float ph = g_panel.b - g_panel.t;

    CRGBA accent(40, 150, 255, 255);
    CRGBA white(255, 255, 255, 255);

    // Carcasa + borde azul.
    FillBox(g_panel, CRGBA(25, 70, 130, 255));
    Box inner = { px + 2.0f, py + 2.0f, g_panel.r - 2.0f, g_panel.b - 2.0f };
    VGrad(inner, CRGBA(28, 34, 48, 245), CRGBA(8, 10, 18, 245));

    // Perilla de volumen (izquierda).
    float kx = px + pw * 0.14f;
    float ky = py + ph * 0.5f;
    float kr = ph * 0.38f;

    FillCircle(kx, ky, kr, CRGBA(20, 80, 160, 255));

    for (int i = 0; i < 8; i++)
    {
        uint8_t v = (uint8_t)(90 + i * 20);
        FillCircle(kx, ky - i * 0.4f, kr * (0.92f - i * 0.09f),
                   CRGBA(v, v, (uint8_t)(v + 10), 255));
    }

    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    float ang = 2.356f - frac * 4.712f; // de 135 a -135 grados
    FillCircle(kx + cosf(ang) * kr * 0.62f,
               ky - sinf(ang) * kr * 0.62f,
               kr * 0.08f, accent);

    // Pantalla central.
    Box scr = { px + pw * 0.27f, py + ph * 0.12f,
                px + pw * 0.80f, py + ph * 0.88f };
    FillBox(scr, CRGBA(4, 10, 22, 255));
    FillBox(scr.l, scr.t, scr.r, scr.t + 1.5f, CRGBA(30, 90, 170, 255));

    // Botones (sin fondo; destello al tocar).
    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool fl = (g_flashBtn == i && now < g_flashUntil);

        if (fl)
            FillBox(g_btn[i], CRGBA(40, 150, 255, 120));

        DrawIcon(i, g_btn[i], fl ? white : accent);
    }

    // Barra de progreso de la cancion.
    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    float prog = (lenS > 0.5f) ? posS / lenS : 0.0f;
    if (prog < 0.0f) prog = 0.0f;
    if (prog > 1.0f) prog = 1.0f;

    FillBox(g_volBar, CRGBA(25, 45, 80, 255));
    FillBox(g_volBar.l, g_volBar.t,
            g_volBar.l + (g_volBar.r - g_volBar.l) * prog,
            g_volBar.b, accent);

    // Texto: titulo, artista y tiempo.
    std::string title, artist;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
        artist = g_infoArtist;
    }

    if (title.empty())
        title = "TrunkMusic";

    float unit = ((float)RsGlobal.maximumHeight / 448.0f) * g_panelScale;
    float tx = scr.l + pw * 0.012f;

    DrawText(tx, py + ph * 0.14f, kTitleScale * unit * 0.62f,
             kTitleScale * unit, white, Cut(title, kTitleMaxChars).c_str());

    if (!artist.empty())
        DrawText(tx, py + ph * 0.31f, kSmallScale * unit * 0.62f,
                 kSmallScale * unit, CRGBA(150, 190, 255, 255),
                 Cut(artist, kArtistMaxChars).c_str());

    char tb[48];
    int ps = (int)posS, ls = (int)lenS;
    if (ls > 0)
        snprintf(tb, sizeof(tb), "%02d:%02d / %02d:%02d",
                 ps / 60, ps % 60, ls / 60, ls % 60);
    else
        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);

    DrawText(tx, py + ph * 0.43f, kSmallScale * unit * 0.62f,
             kSmallScale * unit, accent, tb);

    // Ecualizador real (derecha).
    float ex = px + pw * 0.83f;
    float eb = py + ph * 0.80f;
    float ew = pw * 0.0095f;
    float gap = pw * 0.0035f;

    for (int i = 0; i < kEqBands; i++)
    {
        float h = ph * 0.55f * (0.06f + 0.94f * g_eq[i].load());
        FillBox(ex + i * (ew + gap), eb - h,
                ex + i * (ew + gap) + ew, eb, accent);
    }

    // Marca de redimensionar (esquina inferior derecha).
    for (int i = 0; i < 3; i++)
    {
        float off = 4.0f + i * 3.5f;
        FillBox(g_panel.r - off - 3.0f, g_panel.b - 3.0f,
                g_panel.r - 3.0f, g_panel.b - off - 3.0f,
                CRGBA(120, 160, 210, 255));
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

    // Si la radio se oculta (explotó el carro), cancelar cualquier gesto.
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

    // Cualquier otra zona del panel: mover el panel.
    g_dragging = true;
    g_resizing = false;
    g_touchId = trackNum;

    g_touchStartX = fx;
    g_touchStartY = fy;
    g_startPanelX = g_panelX;
    g_startPanelY = g_panelY;
}
