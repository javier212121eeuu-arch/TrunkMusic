// skins.h v1 - Estilos de radio con luces de colores (se dibuja ENCIMA de la radio).
// Se incluye en main.cpp DESPUES de eq.h. No cambia radio.h ni eq.h.
//
// Cada CARRO recibe un estilo al azar (y lo conserva mientras exista).
// Para fijar el mismo estilo en todos, pon un numero en TrunkMusicEstilos.cfg:
//   0 = tu radio azul de siempre (solo cambia la luz del marco a colores)
//   1 = radio de una pieza (perilla con aro de colores)
//   2 = pantalla tactil (fondo animado, hora del juego)
//   3 = neon (barras grandes del ecualizador de fondo)
//   4 = retro (radio de una pieza con pantalla ambar)
//   5 = ondas (lineas de colores que bailan con el bajo)
//   9 = al azar por carro (por defecto)
//
// La luz usa el boton de encendido (mantener) como ya lo tienes:
//   RESPIRAR = latido lento, colores que cambian
//   TITILAR  = prende y apaga suave
//   CARGA    = arcoiris que recorre el marco
//   BAJO     = el color y el brillo siguen el bajo de la musica
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <random>

static const int kSkStyles = 6;
static int g_skStyle = 0;
static int g_skFixed = -1;   // -1 = al azar por carro

struct SkCar { void* veh; int style; };
static SkCar g_skCars[16];
static int g_skCarN = 0;
static int g_skNext = 0;
static std::mt19937 g_skRng(std::random_device{}());

// Estilo de ESTE carro: si es nuevo, se sortea uno y se recuerda.
static int SkStyleFor(void* veh)
{
    if (g_skFixed >= 0) return g_skFixed;

    for (int i = 0; i < g_skCarN; i++)
        if (g_skCars[i].veh == veh) return g_skCars[i].style;

    int st = (int)(g_skRng() % (unsigned)kSkStyles);
    int slot = (g_skCarN < 16) ? g_skCarN++ : (g_skNext++ % 16);
    g_skCars[slot].veh = veh;
    g_skCars[slot].style = st;
    Log("SKINS: carro nuevo -> estilo " + std::to_string(st));
    return st;
}

static uint8_t* s_skHour = nullptr;
static uint8_t* s_skMin = nullptr;

// ---------------- UTILES ----------------
// Color a partir de tono (0 a 1), saturacion, brillo y transparencia.
static CRGBA SkHsv(float h, float s, float v, uint8_t a)
{
    h = h - floorf(h);
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;

    float h6 = h * 6.0f;
    int i = (int)h6;
    float f = h6 - (float)i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    float r = v, g = t, b = p;

    switch (i % 6)
    {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }

    return CRGBA((uint8_t)(r * 255.0f), (uint8_t)(g * 255.0f),
                 (uint8_t)(b * 255.0f), a);
}

// Hora del juego. Si el juego no la da, devuelve false.
static bool SkClock(int& h, int& m)
{
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        s_skHour = (uint8_t*)FindGameSym("_ZN6CClock18ms_nGameClockHoursE",
                                         "CClock_ms_nGameClockHours");
        s_skMin = (uint8_t*)FindGameSym("_ZN6CClock20ms_nGameClockMinutesE",
                                        "CClock_ms_nGameClockMinutes");
        Log(std::string("RELOJ: hora=") + (s_skHour ? "1" : "0") +
            " minutos=" + (s_skMin ? "1" : "0"));
    }

    if (!s_skHour || !s_skMin) return false;
    h = *s_skHour;
    m = *s_skMin;
    return h < 24 && m < 60;
}

// Punto del contorno de un rectangulo (s = distancia recorrida).
static void SkPerim(const Box& f, float s, float& x, float& y)
{
    float w = f.r - f.l;
    float h = f.b - f.t;

    if (s < w)               { x = f.l + s;              y = f.t; }
    else if (s < w + h)      { x = f.r;                  y = f.t + (s - w); }
    else if (s < 2 * w + h)  { x = f.r - (s - w - h);    y = f.b; }
    else                     { x = f.l;                  y = f.b - (s - 2 * w - h); }
}

// ---------------- MARCO DE COLORES ----------------
static void SkFrame(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box f = SB(5.0f, 5.0f, 1075.0f, 275.0f);

    float th = 3.0f * sx;
    if (th < 2.0f) th = 2.0f;
    float gt = th * 2.4f;

    // Tapa el marco azul que dibuja eq.h.
    CRGBA dark(8, 10, 18, 255);
    FillBox(f.l, f.t, f.r, f.t + gt, dark);
    FillBox(f.l, f.b - gt, f.r, f.b, dark);
    FillBox(f.l, f.t, f.l + gt, f.b, dark);
    FillBox(f.r - gt, f.t, f.r, f.b, dark);

    if (g_lightFx != 2)
    {
        float lv = LightLevel(t);
        float hue = (g_lightFx == 0) ? t * 0.06f
                  : (g_lightFx == 1) ? t * 0.15f
                  : 0.62f - 0.62f * bass;      // BAJO: azul (flojo) a rojo (fuerte)

        CRGBA glow = SkHsv(hue, 0.9f, 1.0f, (uint8_t)(lv * 90.0f));
        CRGBA core = SkHsv(hue, 0.7f, 1.0f, (uint8_t)(lv * 235.0f));

        FillBox(f.l, f.t, f.r, f.t + gt, glow);
        FillBox(f.l, f.b - gt, f.r, f.b, glow);
        FillBox(f.l, f.t, f.l + gt, f.b, glow);
        FillBox(f.r - gt, f.t, f.r, f.b, glow);

        FillBox(f.l, f.t, f.r, f.t + th, core);
        FillBox(f.l, f.b - th, f.r, f.b, core);
        FillBox(f.l, f.t, f.l + th, f.b, core);
        FillBox(f.r - th, f.t, f.r, f.b, core);
        return;
    }

    // CARGA: arcoiris que recorre el marco.
    float P = 2.0f * ((f.r - f.l) + (f.b - f.t));
    const int N = 140;
    float v = 0.65f + 0.35f * bass;

    for (int k = 0; k < N; k++)
    {
        float x, y;
        SkPerim(f, (float)k * P / (float)N, x, y);
        float hue = t * 0.25f - (float)k / (float)N;
        FillBox(x - th, y - th, x + th, y + th, SkHsv(hue, 1.0f, v, 255));
    }
}

// ---------------- TEXTO Y BARRAS ----------------
// Titulo, artista, tiempo, hora grande, barra de progreso y ecualizador.
static void SkInfo(const CRGBA& c1, const CRGBA& c2, float clkX, float clkY,
                   float clkScale, float hue)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;
    float unit = ((float)RsGlobal.maximumHeight / 448.0f) * g_panelScale;

    std::string title, artist;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
        artist = g_infoArtist;
    }
    if (title.empty()) title = "TrunkMusic";

    float tx = g_panel.l + 380.0f * sx;

    DrawText(tx, g_panel.t + 48.0f * sy, kTitleScale * unit * 0.62f,
             kTitleScale * unit, c1, Cut(title, kTitleMaxChars).c_str());

    if (!artist.empty())
        DrawText(tx, g_panel.t + 78.0f * sy, kSmallScale * unit * 0.62f,
                 kSmallScale * unit, c2, Cut(artist, kArtistMaxChars).c_str());

    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    int ps = (int)posS, ls = (int)lenS;

    char tb[48];
    if (ls > 0)
        snprintf(tb, sizeof(tb), "%02d:%02d / %02d:%02d", ps / 60, ps % 60, ls / 60, ls % 60);
    else
        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);

    DrawText(tx, g_panel.t + 104.0f * sy, kSmallScale * unit * 0.62f,
             kSmallScale * unit, c1, tb);

    // Hora del juego (si no existe, se muestra el tiempo de la cancion).
    int hh = 0, mm = 0;
    char cb[16];
    if (SkClock(hh, mm)) snprintf(cb, sizeof(cb), "%02d:%02d", hh, mm);
    else                 snprintf(cb, sizeof(cb), "%02d:%02d", ps / 60, ps % 60);

    DrawText(g_panel.l + clkX * sx, g_panel.t + clkY * sy,
             clkScale * unit * 0.62f, clkScale * unit, c1, cb);

    // Barra de progreso.
    float prog = (lenS > 0.5f) ? posS / lenS : 0.0f;
    if (prog < 0.0f) prog = 0.0f;
    if (prog > 1.0f) prog = 1.0f;

    FillBox(g_volBar, CRGBA(255, 255, 255, 50));
    FillBox(g_volBar.l, g_volBar.t,
            g_volBar.l + (g_volBar.r - g_volBar.l) * prog, g_volBar.b, c1);

    // Ecualizador real, cada barra de un color.
    for (int i = 0; i < kEqBands; i++)
    {
        float h = 6.0f + 64.0f * g_eq[i].load();
        float x0 = 800.0f + i * 12.0f;
        FillBox(SB(x0, 140.0f - h, x0 + 8.0f, 140.0f),
                SkHsv(hue + (float)i * 0.05f, 0.8f, 1.0f, 255));
    }
}

// Botones de abajo (los mismos lugares de toque de siempre).
static void SkButtons(bool round, const CRGBA& glass, const CRGBA& icon)
{
    static const float bcx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };
    long long now = NowMs();
    CRGBA white(255, 255, 255, 255);

    for (int i = 0; i < BTN_COUNT; i++)
    {
        const Box& b = g_btn[i];
        bool fl = (g_flashBtn == i && now < g_flashUntil);
        CRGBA bg = fl ? CRGBA(255, 255, 255, 120) : glass;

        if (round)
            FillCircle((b.l + b.r) * 0.5f, (b.t + b.b) * 0.5f, (b.b - b.t) * 0.5f, bg);
        else
        {
            float in = (b.b - b.t) * 0.06f;
            FillBox(b.l + in, b.t + in, b.r - in, b.b - in, bg);
        }

        DrawIcon(i, SB(bcx[i] - 22.0f, 203.0f, bcx[i] + 22.0f, 243.0f), fl ? white : icon);
    }
}

// Boton EQ, boton de encendido y marca de tamano.
static void SkExtras(float hue)
{
    CRGBA on = SkHsv(hue, 0.8f, 1.0f, 255);
    FillBox(SB(808.0f, 192.0f, 882.0f, 232.0f), g_eqOpen ? on : CRGBA(20, 40, 70, 255));
    EqText(g_panel.l + (g_panel.r - g_panel.l) * 0.76f,
           (g_eqToggle.t + g_eqToggle.b) * 0.5f - 3.0f, "EQ");

    DrawPowerButton();

    for (int i = 0; i < 3; i++)
    {
        float off = 4.0f + i * 3.5f;
        FillBox(g_panel.r - off - 3.0f, g_panel.b - 3.0f,
                g_panel.r - 3.0f, g_panel.b - off - 3.0f,
                CRGBA(120, 160, 210, 150));
    }
}

// ---------------- ESTILO 2: PANTALLA TACTIL ----------------
static void SkDrawTouch(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);

    FillBox(scr, CRGBA(8, 10, 22, 255));

    // Fondo animado: franjas de color que se mueven y laten con el bajo.
    const int N = 28;
    float cw = (scr.r - scr.l) / (float)N;
    for (int i = 0; i < N; i++)
    {
        float wave = 0.5f + 0.5f * sinf(t * 1.2f + (float)i * 0.45f);
        float v = 0.22f + 0.30f * wave + 0.35f * bass;
        FillBox(scr.l + i * cw, scr.t, scr.l + (i + 1) * cw + 1.0f, scr.b,
                SkHsv(t * 0.05f + (float)i * 0.012f, 0.85f, v, 255));
    }

    // Dos burbujas de luz.
    for (int k = 0; k < 2; k++)
    {
        float cx = scr.l + (0.5f + 0.4f * sinf(t * 0.5f + (float)k * 2.1f)) * (scr.r - scr.l);
        float cy = scr.t + (0.5f + 0.3f * cosf(t * 0.7f + (float)k)) * (scr.b - scr.t);
        FillCircle(cx, cy, (38.0f + 30.0f * bass) * sx,
                   SkHsv(t * 0.1f + (float)k * 0.4f, 0.7f, 1.0f, 55));
    }

    // Oscurece para que el texto se lea.
    VGrad(scr, CRGBA(0, 0, 0, 40), CRGBA(0, 0, 0, 170));

    SkInfo(CRGBA(255, 255, 255, 255), CRGBA(210, 225, 255, 255),
           40.0f, 60.0f, 0.9f, t * 0.05f);

    SkButtons(true, CRGBA(255, 255, 255, 45), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 1: RADIO DE UNA PIEZA ----------------
static void SkDrawPiece(float t, float bass, bool on, bool retro)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);

    VGrad(scr, CRGBA(34, 34, 38, 255), CRGBA(10, 10, 12, 255));

    // Pantalla de la radio.
    FillBox(SB(337.0f, 42.0f, 1015.0f, 188.0f), CRGBA(2, 4, 8, 255));

    // Perilla con aro de luz de colores.
    float kx = g_panel.l + 210.0f * sx;
    float ky = g_panel.t + 142.0f * sy;

    const int N = 24;
    for (int k = 0; k < N; k++)
    {
        float ang = (float)k * 6.2831853f / (float)N;
        float lit = on ? (0.35f + 0.65f * bass) : 0.10f;
        float hue = retro ? 0.04f : t * 0.15f + (float)k / (float)N;
        FillCircle(kx + cosf(ang) * 80.0f * sx, ky - sinf(ang) * 80.0f * sx,
                   4.5f * sx, SkHsv(hue, 1.0f, 1.0f, (uint8_t)(lit * 255.0f)));
    }

    FillCircle(kx, ky, 68.0f * sx, CRGBA(55, 57, 62, 255));
    FillCircle(kx, ky, 61.0f * sx, CRGBA(125, 129, 138, 255));
    FillCircle(kx, ky, 50.0f * sx, CRGBA(92, 96, 104, 255));

    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float ang = 3.927f - frac * 4.712f;
    FillCircle(kx + cosf(ang) * 40.0f * sx, ky - sinf(ang) * 40.0f * sx,
               4.0f * sx, CRGBA(255, 255, 255, 255));

    float lh = retro ? 0.10f : t * 0.05f;
    CRGBA lcd = SkHsv(lh, retro ? 0.9f : 0.45f, 1.0f, 255);
    SkInfo(lcd, CRGBA(170, 190, 200, 255), 860.0f, 50.0f, 0.45f, retro ? 0.02f : lh);

    SkButtons(false, CRGBA(46, 46, 52, 255), SkHsv(lh, retro ? 0.9f : 0.5f, 1.0f, 255));
}

// ---------------- ESTILO 3: NEON ----------------
static void SkDrawNeon(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);
    FillBox(scr, CRGBA(4, 4, 8, 255));

    // Barras grandes de fondo, una por banda del ecualizador real.
    float bw = (scr.r - scr.l) / (float)kEqBands;
    for (int i = 0; i < kEqBands; i++)
    {
        float h = (0.12f + 0.88f * g_eq[i].load()) * (scr.b - scr.t) * 0.92f;
        FillBox(scr.l + i * bw + 2.0f, scr.b - h, scr.l + (i + 1) * bw - 2.0f, scr.b,
                SkHsv(t * 0.08f + (float)i * 0.08f, 1.0f, 1.0f, 170));
    }

    // Franja oscura detras del texto.
    FillBox(SB(30.0f, 36.0f, 790.0f, 128.0f), CRGBA(0, 0, 0, 150));

    SkInfo(CRGBA(255, 255, 255, 255), CRGBA(220, 230, 255, 255),
           40.0f, 60.0f, 0.9f, t * 0.08f);
    SkButtons(true, CRGBA(0, 0, 0, 160), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 5: ONDAS ----------------
static void SkDrawOnda(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);
    FillBox(scr, CRGBA(6, 10, 24, 255));

    float w = scr.r - scr.l;
    float h = scr.b - scr.t;
    float th = 1.8f * sx;
    if (th < 1.5f) th = 1.5f;

    for (int k = 0; k < 4; k++)
    {
        for (int i = 0; i < 60; i++)
        {
            float u = (float)i / 59.0f;
            float x = scr.l + u * w;
            float y = scr.t + h * (0.30f + 0.14f * (float)k)
                    + sinf(t * (1.5f + 0.4f * (float)k) + u * (8.0f + 2.0f * (float)k))
                      * h * (0.04f + 0.13f * bass);
            FillBox(x - 2.0f * th, y - th, x + 2.0f * th, y + th,
                    SkHsv(t * 0.07f + (float)k * 0.2f + u * 0.3f, 0.9f, 1.0f, 210));
        }
    }

    FillBox(SB(30.0f, 36.0f, 790.0f, 128.0f), CRGBA(0, 0, 0, 120));

    SkInfo(CRGBA(255, 255, 255, 255), CRGBA(210, 225, 255, 255),
           40.0f, 60.0f, 0.9f, t * 0.07f);
    SkButtons(true, CRGBA(255, 255, 255, 40), CRGBA(255, 255, 255, 255));
}

// ---------------- DIBUJO ----------------
static void SkinsOnDraw()
{
    // Igual que eq.h: a pie no se ve nada.
    if (!g_inVeh.load() || !RadioVisible()) return;

    // Carro de la radio que se ve ahora.
    void* veh = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        Track* a = g_active ? g_active : g_lastActive;
        if (a && !a->dead) veh = a->veh;
    }
    if (!veh) return;

    g_skStyle = SkStyleFor(veh);

    float t = (float)(NowMs() % 3600000LL) / 1000.0f;

    float bass = g_spkBass;
    if (!std::isfinite(bass) || bass < 0.0f) bass = 0.0f;
    if (bass > 1.0f) bass = 1.0f;

    // Radio apagada: pantalla negra y solo el boton de encendido.
    if (!g_radioOn)
    {
        if (g_skStyle != 0)
        {
            FillBox(SB(12.0f, 12.0f, 1068.0f, 268.0f), CRGBA(6, 6, 10, 255));
            DrawPowerButton();
        }
        return;
    }

    float eh = t * 0.05f;

    switch (g_skStyle)
    {
        case 1: SkDrawPiece(t, bass, true, false); break;
        case 2: SkDrawTouch(t, bass); break;
        case 3: SkDrawNeon(t, bass); eh = t * 0.08f; break;
        case 4: SkDrawPiece(t, bass, true, true); eh = 0.10f; break;
        case 5: SkDrawOnda(t, bass); eh = t * 0.07f; break;
        default: break;
    }

    if (g_skStyle != 0)
        SkExtras(eh);

    SkFrame(t, bass);
}

static void SkinsInstall()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicEstilos.cfg", kBaseDir);

    int v = 9;
    FILE* f = fopen(path, "r");
    if (f)
    {
        if (fscanf(f, "%d", &v) != 1) v = 9;
        fclose(f);
    }
    else
    {
        f = fopen(path, "w");
        if (f)
        {
            fprintf(f, "9\n# 9=al azar por carro. O fija uno: 0 original, 1 una pieza, 2 tactil, 3 neon, 4 retro, 5 ondas\n");
            fclose(f);
        }
    }

    g_skFixed = (v >= 0 && v < kSkStyles) ? v : -1;
    Log("SKINS: modo = " + std::string(g_skFixed >= 0 ? "fijo " + std::to_string(g_skFixed) : "al azar por carro"));

    Events::drawHudEvent += SkinsOnDraw;
}
