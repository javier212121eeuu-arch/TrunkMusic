// skins.h v2 - Estilos de radio (se dibuja ENCIMA de la radio).
// Se incluye en main.cpp DESPUES de eq.h.
//
// Estilos (TrunkMusicEstilos.cfg):
//   0 = tu radio azul de siempre (solo cambia la luz del marco a colores)
//   1 = radio de una pieza (perilla con aro de colores)
//   2 = pantalla tactil dibujada con codigo
//   3 = neon
//   4 = retro ambar
//   5 = ondas
//   6 = TACTIL con imagenes: marco PNG + 4 fondos que flotan y laten con el bajo
//   7 = ESTEREO con luces: 4 colores que cambian y siguen el bajo, botones que funcionan
//   8 = ESTEREO 2 (perilla plateada): las luces estan EN el aparato, sin marco de neon
//   9 = al azar por carro (por defecto)
//
// Imagenes (PNG) que van en la MISMA carpeta que TrunkMusicSkin.png:
//   tm_tactil.png, tm_fondo1.png a tm_fondo4.png,
//   tm_estereo0.png (apagado) y tm_estereo1.png a tm_estereo4.png
//   tm_radio2_0.png (apagado) y tm_radio2_1.png a tm_radio2_4.png
// Tambien las busca dentro de la subcarpeta "TrunkMusic imagenes".
// Si falta alguna, el estilo 6 usa el 2 y el 7 usa el 1. No se cae nada.
//
// El estilo 7 necesita 2 lineas nuevas en radio.h (gancho TM_LAYOUT_HOOK).
//
// La luz usa el boton de encendido (mantener), como ya lo tienes:
//   RESPIRAR / TITILAR / CARGA / BAJO
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

static const int kSkStyles = 9;
static int g_skStyle = 0;
static int g_skFixed = -1;   // -1 = al azar por carro

struct SkCar { void* veh; int style; int bg; };
static SkCar g_skCars[16];
static int g_skCarN = 0;
static int g_skNext = 0;
static std::mt19937 g_skRng(std::random_device{}());

// Datos de ESTE carro: si es nuevo, se sortea estilo y fondo y se recuerdan.
static SkCar* SkCarFor(void* veh)
{
    for (int i = 0; i < g_skCarN; i++)
        if (g_skCars[i].veh == veh) return &g_skCars[i];

    int slot = (g_skCarN < 16) ? g_skCarN++ : (g_skNext++ % 16);
    g_skCars[slot].veh = veh;
    g_skCars[slot].style = (int)(g_skRng() % (unsigned)kSkStyles);
    g_skCars[slot].bg = (int)(g_skRng() % 4u);
    Log("SKINS: carro nuevo -> estilo " + std::to_string(g_skCars[slot].style) +
        " fondo " + std::to_string(g_skCars[slot].bg));
    return &g_skCars[slot];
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

// ---------------- IMAGENES PNG ----------------
// 0 tactil | 1-4 fondos | 5 estereo apagado | 6-9 estereo verde, azul, rojo, morado
// 10 radio2 apagado | 11-14 radio2 verde, azul, rojo, morado
static const int kSkTexN = 15;
static const char* kSkFiles[kSkTexN] = {
    "tm_tactil.png",
    "tm_fondo1.png", "tm_fondo2.png", "tm_fondo3.png", "tm_fondo4.png",
    "tm_estereo0.png",
    "tm_estereo1.png", "tm_estereo2.png", "tm_estereo3.png", "tm_estereo4.png",
    "tm_radio2_0.png",
    "tm_radio2_1.png", "tm_radio2_2.png", "tm_radio2_3.png", "tm_radio2_4.png"
};
static CSprite2d g_skSpr[kSkTexN];
static uint8_t g_skState[kSkTexN];   // 0 sin probar, 1 lista, 2 fallo
static int g_skBudget = 0;           // imagenes que se pueden cargar en este cuadro

// Todas las imagenes se cargan a 1024 x 256.
static bool SkLoadTex(int idx)
{
    g_skState[idx] = 2;

    char path[512];
    snprintf(path, sizeof(path), "%s/%s", kBaseDir, kSkFiles[idx]);

    std::vector<uint8_t> px, rs;
    int w = 0, h = 0;

    if (!LoadPngRGBA(path, px, w, h))
    {
        // Segundo intento: dentro de la subcarpeta "TrunkMusic imagenes".
        snprintf(path, sizeof(path), "%s/TrunkMusic imagenes/%s", kBaseDir, kSkFiles[idx]);

        if (!LoadPngRGBA(path, px, w, h))
        {
            Log(std::string("SKINS: no se pudo leer ") + kSkFiles[idx]);
            return false;
        }
    }

    const int TW = 1024, TH = 256;

    if (w == TW && h == TH) rs.swap(px);
    else ResizeRGBA(px, w, h, rs, TW, TH);

    typedef void* (*FnCreate)(int, int, int, int);
    typedef unsigned char* (*FnLock)(void*, unsigned char, int);
    typedef int (*FnUnlock)(void*);
    typedef void* (*FnTex)(void*);

    FnCreate rc = (FnCreate)FindGameSym("_Z14RwRasterCreateiiii", "RwRasterCreate");
    FnLock rl = (FnLock)FindGameSym("_Z12RwRasterLockP8RwRasterhi", "RwRasterLock");
    FnUnlock ru = (FnUnlock)FindGameSym("_Z14RwRasterUnlockP8RwRaster", "RwRasterUnlock");
    FnTex rt = (FnTex)FindGameSym("_Z15RwTextureCreateP8RwRaster", "RwTextureCreate");

    if (!rc || !rl || !ru || !rt)
    {
        Log("SKINS: faltan funciones del juego para cargar imagenes.");
        return false;
    }

    void* ras = rc(TW, TH, 32, 0x04 | 0x0500);
    if (!ras)
    {
        Log(std::string("SKINS: RwRasterCreate fallo en ") + kSkFiles[idx]);
        return false;
    }

    typedef void* (*FnImgCreate)(int, int, int);
    typedef void* (*FnImgAlloc)(void*);
    typedef int (*FnImgDestroy)(void*);
    typedef void* (*FnRasFromImg)(void*, void*);

    FnImgCreate ic = (FnImgCreate)FindGameSym("_Z13RwImageCreateiii", "RwImageCreate");
    FnImgAlloc ia = (FnImgAlloc)FindGameSym("_Z21RwImageAllocatePixelsP7RwImage", "RwImageAllocatePixels");
    FnImgDestroy idy = (FnImgDestroy)FindGameSym("_Z14RwImageDestroyP7RwImage", "RwImageDestroy");
    FnRasFromImg rsf = (FnRasFromImg)FindGameSym("_Z20RwRasterSetFromImageP8RwRasterP7RwImage", "RwRasterSetFromImage");

    bool filled = false;

    if (ic && ia && idy && rsf)
    {
        void* img = ic(TW, TH, 32);

        if (img && ia(img))
        {
            uint8_t* ib = (uint8_t*)img;
            int iw = *(int*)(ib + 4);
            int ih = *(int*)(ib + 8);
            int idp = *(int*)(ib + 12);
            int ist = *(int*)(ib + 16);
            uint8_t* ipx = *(uint8_t**)(ib + 24);

            if (iw == TW && ih == TH && idp == 32 && ist >= TW * 4 && ipx)
            {
                for (int y = 0; y < TH; y++)
                    memcpy(ipx + (size_t)y * ist, rs.data() + (size_t)y * TW * 4, (size_t)TW * 4);

                if (rsf(ras, img))
                    filled = true;
            }

            idy(img);
        }
    }

    if (!filled)
    {
        unsigned char* dst = rl(ras, 0, 0x02);
        if (!dst)
        {
            Log(std::string("SKINS: RwRasterLock fallo en ") + kSkFiles[idx]);
            return false;
        }

        memcpy(dst, rs.data(), rs.size());
        ru(ras);
    }

    void* tex = rt(ras);
    if (!tex)
    {
        Log(std::string("SKINS: RwTextureCreate fallo en ") + kSkFiles[idx]);
        return false;
    }

    g_skSpr[idx].m_pTexture = reinterpret_cast<decltype(g_skSpr[idx].m_pTexture)>(tex);
    g_skState[idx] = 1;
    Log(std::string("SKINS: imagen lista ") + kSkFiles[idx]);
    return true;
}

// Devuelve true si la imagen esta lista. Carga una por cuadro para no trabar el juego.
static bool SkTexOk(int idx)
{
    if (g_skState[idx] == 1) return true;
    if (g_skState[idx] == 2) return false;

    if (g_skBudget > 0)
    {
        g_skBudget--;
        SkLoadTex(idx);
    }

    return g_skState[idx] == 1;
}

static void SkDrawTex(int idx, const Box& b, uint8_t a)
{
    CRect rc(b.l, b.t, b.r, b.b);
    CRGBA c(255, 255, 255, a);
    g_skSpr[idx].Draw(rc, c);
}

static bool SkReady6(int bg)
{
    bool a = SkTexOk(0);
    bool b = SkTexOk(1 + bg);
    return a && b;
}

#ifdef TM_LAYOUT_HOOK
static bool g_skStereoLay = false;

// Mueve los botones de toque a donde estan en el dibujo del estereo.
static void SkLayoutHook()
{
    if (!g_skStereoLay) return;

    g_btn[BTN_PREV]    = SB(54.0f, 104.0f, 134.0f, 176.0f);   // boton izquierdo de la perilla
    g_btn[BTN_NEXT]    = SB(263.0f, 104.0f, 343.0f, 176.0f);  // boton derecho de la perilla
    g_btn[BTN_PAUSE]   = SB(152.0f, 92.0f, 248.0f, 188.0f);   // la perilla
    g_btn[BTN_VOLDOWN] = SB(356.0f, 196.0f, 426.0f, 240.0f);  // primera pastilla
    g_btn[BTN_VOLUP]   = SB(440.0f, 196.0f, 520.0f, 240.0f);  // segunda pastilla
}
#endif

static bool SkReady7()
{
#ifdef TM_LAYOUT_HOOK
    bool ok = true;
    for (int i = 5; i < kSkTexN; i++)
        if (!SkTexOk(i)) ok = false;
    return ok;
#else
    return false;
#endif
}

// ---------------- MARCO DE COLORES (estilos 0 a 5) ----------------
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
// Posiciones (en medidas del dibujo 1080 x 280) de cada cosa del texto.
struct SkLay
{
    float tx, yT, yA, yP;          // texto: x, titulo, artista, tiempo
    float clkX, clkY, clkS;        // hora grande (clkS = 0: no se dibuja)
    float bx0, bx1, by0, by1;      // barra de progreso
    float ex, ey, ew, eh;          // ecualizador: x, base, ancho total, alto maximo
    int maxT, maxA;                // letras maximas de titulo y artista
    int eqAlpha;                   // transparencia de las barras
};

static SkLay SkLayOld(float clkX, float clkY, float clkS)
{
    SkLay L;
    L.tx = 380.0f; L.yT = 48.0f; L.yA = 78.0f; L.yP = 104.0f;
    L.clkX = clkX; L.clkY = clkY; L.clkS = clkS;
    L.bx0 = 380.0f; L.bx1 = 945.0f; L.by0 = 148.0f; L.by1 = 154.0f;
    L.ex = 800.0f; L.ey = 140.0f; L.ew = (float)kEqBands * 12.0f; L.eh = 64.0f;
    L.maxT = kTitleMaxChars; L.maxA = kArtistMaxChars;
    L.eqAlpha = 255;
    return L;
}

// Titulo, artista, tiempo, hora grande, barra de progreso y ecualizador.
// eqc = color fijo de las barras (o nullptr para arcoiris).
static void SkInfo(const SkLay& L, const CRGBA& c1, const CRGBA& c2, float hue,
                   const CRGBA* eqc)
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

    float tx = g_panel.l + L.tx * sx;

    DrawText(tx, g_panel.t + L.yT * sy, kTitleScale * unit * 0.62f,
             kTitleScale * unit, c1, Cut(title, L.maxT).c_str());

    if (!artist.empty())
        DrawText(tx, g_panel.t + L.yA * sy, kSmallScale * unit * 0.62f,
                 kSmallScale * unit, c2, Cut(artist, L.maxA).c_str());

    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    int ps = (int)posS, ls = (int)lenS;

    char tb[48];
    if (ls > 0)
        snprintf(tb, sizeof(tb), "%02d:%02d / %02d:%02d", ps / 60, ps % 60, ls / 60, ls % 60);
    else
        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);

    DrawText(tx, g_panel.t + L.yP * sy, kSmallScale * unit * 0.62f,
             kSmallScale * unit, c1, tb);

    // Hora del juego (si no existe, se muestra el tiempo de la cancion).
    if (L.clkS > 0.0f)
    {
        int hh = 0, mm = 0;
        char cb[16];
        if (SkClock(hh, mm)) snprintf(cb, sizeof(cb), "%02d:%02d", hh, mm);
        else                 snprintf(cb, sizeof(cb), "%02d:%02d", ps / 60, ps % 60);

        DrawText(g_panel.l + L.clkX * sx, g_panel.t + L.clkY * sy,
                 L.clkS * unit * 0.62f, L.clkS * unit, c1, cb);
    }

    // Barra de progreso.
    float prog = (lenS > 0.5f) ? posS / lenS : 0.0f;
    if (prog < 0.0f) prog = 0.0f;
    if (prog > 1.0f) prog = 1.0f;

    Box bar = SB(L.bx0, L.by0, L.bx1, L.by1);
    FillBox(bar, CRGBA(255, 255, 255, 50));
    FillBox(bar.l, bar.t, bar.l + (bar.r - bar.l) * prog, bar.b, c1);

    // Ecualizador real.
    float step = L.ew / (float)kEqBands;
    for (int i = 0; i < kEqBands; i++)
    {
        float h = 6.0f + L.eh * g_eq[i].load();
        float x0 = L.ex + (float)i * step;
        CRGBA ec = eqc ? *eqc : SkHsv(hue + (float)i * 0.05f, 0.8f, 1.0f, (uint8_t)L.eqAlpha);
        FillBox(SB(x0, L.ey - h, x0 + step * 0.66f, L.ey), ec);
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

// ---------------- ESTILO 2: PANTALLA TACTIL (codigo) ----------------
static void SkDrawTouch(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);

    FillBox(scr, CRGBA(8, 10, 22, 255));

    const int N = 28;
    float cw = (scr.r - scr.l) / (float)N;
    for (int i = 0; i < N; i++)
    {
        float wave = 0.5f + 0.5f * sinf(t * 1.2f + (float)i * 0.45f);
        float v = 0.22f + 0.30f * wave + 0.35f * bass;
        FillBox(scr.l + i * cw, scr.t, scr.l + (i + 1) * cw + 1.0f, scr.b,
                SkHsv(t * 0.05f + (float)i * 0.012f, 0.85f, v, 255));
    }

    for (int k = 0; k < 2; k++)
    {
        float cx = scr.l + (0.5f + 0.4f * sinf(t * 0.5f + (float)k * 2.1f)) * (scr.r - scr.l);
        float cy = scr.t + (0.5f + 0.3f * cosf(t * 0.7f + (float)k)) * (scr.b - scr.t);
        FillCircle(cx, cy, (38.0f + 30.0f * bass) * sx,
                   SkHsv(t * 0.1f + (float)k * 0.4f, 0.7f, 1.0f, 55));
    }

    VGrad(scr, CRGBA(0, 0, 0, 40), CRGBA(0, 0, 0, 170));

    SkInfo(SkLayOld(40.0f, 60.0f, 0.9f), CRGBA(255, 255, 255, 255),
           CRGBA(210, 225, 255, 255), t * 0.05f, nullptr);

    SkButtons(true, CRGBA(255, 255, 255, 45), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 1 y 4: RADIO DE UNA PIEZA ----------------
static void SkDrawPiece(float t, float bass, bool on, bool retro)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);

    VGrad(scr, CRGBA(34, 34, 38, 255), CRGBA(10, 10, 12, 255));

    FillBox(SB(337.0f, 42.0f, 1015.0f, 188.0f), CRGBA(2, 4, 8, 255));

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
    SkInfo(SkLayOld(860.0f, 50.0f, 0.45f), lcd, CRGBA(170, 190, 200, 255),
           retro ? 0.02f : lh, nullptr);

    SkButtons(false, CRGBA(46, 46, 52, 255), SkHsv(lh, retro ? 0.9f : 0.5f, 1.0f, 255));
}

// ---------------- ESTILO 3: NEON ----------------
static void SkDrawNeon(float t, float bass)
{
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);
    FillBox(scr, CRGBA(4, 4, 8, 255));

    float bw = (scr.r - scr.l) / (float)kEqBands;
    for (int i = 0; i < kEqBands; i++)
    {
        float h = (0.12f + 0.88f * g_eq[i].load()) * (scr.b - scr.t) * 0.92f;
        FillBox(scr.l + i * bw + 2.0f, scr.b - h, scr.l + (i + 1) * bw - 2.0f, scr.b,
                SkHsv(t * 0.08f + (float)i * 0.08f, 1.0f, 1.0f, 170));
    }

    FillBox(SB(30.0f, 36.0f, 790.0f, 128.0f), CRGBA(0, 0, 0, 150));

    SkInfo(SkLayOld(40.0f, 60.0f, 0.9f), CRGBA(255, 255, 255, 255),
           CRGBA(220, 230, 255, 255), t * 0.08f, nullptr);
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

    SkInfo(SkLayOld(40.0f, 60.0f, 0.9f), CRGBA(255, 255, 255, 255),
           CRGBA(210, 225, 255, 255), t * 0.07f, nullptr);
    SkButtons(true, CRGBA(255, 255, 255, 40), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 6: TACTIL CON IMAGENES ----------------
// Marco PNG (pantalla transparente) y atras, uno de 4 fondos que flota
// y late con el bajo. Al cambiar de cancion, el fondo cambia suave.
static void SkDrawTouchPng(float t, float bass, SkCar* car, void* veh)
{
    static void* s_veh = nullptr;
    static int s_cur = 0;
    static int s_prev = -1;
    static float s_t0 = 0.0f;
    static std::string s_title;

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 6, 12, 255));

    std::string title;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
    }

    if (s_veh != veh)
    {
        s_veh = veh;
        s_cur = car->bg;
        s_prev = -1;
        s_title = title;
    }
    else if (title != s_title)
    {
        if (!title.empty())
        {
            s_prev = s_cur;
            s_cur = (s_cur + 1) & 3;
            s_t0 = t;
        }
        s_title = title;
    }

    float fade = (t - s_t0) / 1.4f;
    if (fade < 0.0f || fade > 1.0f) fade = 1.0f;
    if (fade >= 1.0f) s_prev = -1;

    // Fondo: flota de lado a lado y se agranda un poco con el bajo.
    float dx = sinf(t * 0.21f) * 14.0f;
    float dy = sinf(t * 0.29f + 1.0f) * 8.0f;
    float zoom = 1.0f + 0.03f * bass;
    float hw = (472.0f + 14.0f) * zoom;
    float hh = (78.0f + 10.0f) * zoom;
    Box r = SB(540.0f + dx - hw, 122.0f + dy - hh, 540.0f + dx + hw, 122.0f + dy + hh);

    if (s_prev >= 0 && fade < 1.0f && SkTexOk(1 + s_prev))
        SkDrawTex(1 + s_prev, r, 255);

    if (SkTexOk(1 + s_cur))
        SkDrawTex(1 + s_cur, r, (s_prev >= 0 && fade < 1.0f) ? (uint8_t)(fade * 255.0f) : (uint8_t)255);

    // Oscurece un poco para que el texto se lea.
    VGrad(SB(68.0f, 44.0f, 1012.0f, 200.0f), CRGBA(0, 0, 0, 25), CRGBA(0, 0, 0, 150));

    // Marco (tapa lo que se salio de la pantalla).
    SkDrawTex(0, g_panel, 255);

    static const uint8_t acc[4][3] = {
        {120, 200, 255}, {195, 150, 255}, {110, 240, 200}, {255, 175, 90}
    };
    int ai = (s_prev >= 0 && fade < 0.5f) ? s_prev : s_cur;
    CRGBA accent(acc[ai][0], acc[ai][1], acc[ai][2], 255);

    SkLay L = SkLayOld(95.0f, 62.0f, 0.9f);
    L.yT = 56.0f; L.yA = 86.0f; L.yP = 112.0f;
    L.by0 = 150.0f; L.by1 = 156.0f;
    SkInfo(L, CRGBA(255, 255, 255, 255), accent, 0.0f, &accent);

    SkButtons(true, CRGBA(0, 0, 0, 120), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 7: ESTEREO CON LUCES ----------------
static const uint8_t kSkCol[4][3] = {
    {90, 255, 130}, {100, 175, 255}, {255, 95, 85}, {195, 115, 255}
};

// Color en la rueda verde -> azul -> rojo -> morado (p da vueltas cada 4).
static CRGBA SkMixCol(float p, uint8_t a)
{
    p = fmodf(p, 4.0f);
    if (p < 0.0f) p += 4.0f;
    int i = (int)p;
    if (i > 3) i = 3;
    int j = (i + 1) & 3;
    float f = p - (float)i;
    f = f * f * (3.0f - 2.0f * f);

    return CRGBA((uint8_t)((float)kSkCol[i][0] + ((float)kSkCol[j][0] - (float)kSkCol[i][0]) * f),
                 (uint8_t)((float)kSkCol[i][1] + ((float)kSkCol[j][1] - (float)kSkCol[i][1]) * f),
                 (uint8_t)((float)kSkCol[i][2] + ((float)kSkCol[j][2] - (float)kSkCol[i][2]) * f),
                 a);
}

static void SkDrawStereoPng(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    // Efecto de luz elegido con el boton de encendido.
    float lv = 1.0f;
    float p = 0.0f;
    switch (g_lightFx)
    {
        case 0:  p = t * 0.15f; lv = LightLevel(t); break;   // RESPIRAR
        case 1:  p = t * 0.35f; lv = LightLevel(t); break;   // TITILAR
        case 2:  p = t * 1.20f; lv = 1.0f; break;            // CARGA
        default: p = bass * 3.0f; lv = LightLevel(t); break; // BAJO
    }
    if (!std::isfinite(lv) || lv < 0.0f) lv = 0.0f;
    if (lv > 1.0f) lv = 1.0f;

    CRGBA col = SkMixCol(p, 255);

    // Fondo de la pantalla del estereo (se ve por la ventana transparente).
    FillBox(SB(437.0f, 74.0f, 891.0f, 174.0f),
            CRGBA((uint8_t)(3 + col.r / 16), (uint8_t)(6 + col.g / 16), (uint8_t)(10 + col.b / 16), 255));

    // Estereo apagado y encima la luz de color (se mezclan dos colores vecinos).
    SkDrawTex(5, g_panel, 255);

    float pa = fmodf(p, 4.0f);
    if (pa < 0.0f) pa += 4.0f;
    int ia = (int)pa;
    if (ia > 3) ia = 3;
    int ib = (ia + 1) & 3;
    float fr = pa - (float)ia;
    fr = fr * fr * (3.0f - 2.0f * fr);

    SkDrawTex(6 + ia, g_panel, (uint8_t)(lv * 255.0f));
    if (fr > 0.01f)
        SkDrawTex(6 + ib, g_panel, (uint8_t)(lv * fr * 255.0f));

    // Texto en la pantalla.
    SkLay L;
    L.tx = 452.0f; L.yT = 80.0f; L.yA = 106.0f; L.yP = 130.0f;
    L.clkX = 0.0f; L.clkY = 0.0f; L.clkS = 0.0f;
    L.bx0 = 452.0f; L.bx1 = 880.0f; L.by0 = 156.0f; L.by1 = 161.0f;
    L.ex = 452.0f; L.ey = 172.0f; L.ew = 428.0f; L.eh = 70.0f;
    L.maxT = 15; L.maxA = 20;
    L.eqAlpha = 90;

    CRGBA eqc(col.r, col.g, col.b, 90);
    SkInfo(L, col, CRGBA(215, 225, 235, 255), 0.0f, &eqc);

    // Iconos y destello de los botones.
    long long now = NowMs();
    CRGBA white(255, 255, 255, 255);
    CRGBA darkIco(15, 35, 25, 255);

    bool fPrev = (g_flashBtn == BTN_PREV && now < g_flashUntil);
    bool fNext = (g_flashBtn == BTN_NEXT && now < g_flashUntil);
    bool fPaus = (g_flashBtn == BTN_PAUSE && now < g_flashUntil);
    bool fDown = (g_flashBtn == BTN_VOLDOWN && now < g_flashUntil);
    bool fUp   = (g_flashBtn == BTN_VOLUP && now < g_flashUntil);

    if (fPrev) FillBox(SB(60.0f, 118.0f, 128.0f, 162.0f), CRGBA(255, 255, 255, 120));
    if (fNext) FillBox(SB(269.0f, 118.0f, 337.0f, 162.0f), CRGBA(255, 255, 255, 120));
    if (fPaus)
        FillCircle(g_panel.l + 200.0f * sx, g_panel.t + 140.0f * sy, 50.0f * sx, CRGBA(255, 255, 255, 70));
    if (fDown) FillBox(SB(361.0f, 202.0f, 421.0f, 234.0f), CRGBA(255, 255, 255, 90));
    if (fUp)   FillBox(SB(445.0f, 202.0f, 515.0f, 234.0f), CRGBA(255, 255, 255, 90));

    DrawIcon(BTN_PREV, SB(64.0f, 118.0f, 124.0f, 162.0f), darkIco);
    DrawIcon(BTN_NEXT, SB(273.0f, 118.0f, 333.0f, 162.0f), darkIco);
    DrawIcon(BTN_PAUSE, SB(176.0f, 116.0f, 224.0f, 164.0f), CRGBA(230, 235, 245, 230));
    DrawIcon(BTN_VOLDOWN, SB(373.0f, 204.0f, 409.0f, 232.0f), fDown ? white : CRGBA(190, 200, 215, 255));
    DrawIcon(BTN_VOLUP, SB(462.0f, 204.0f, 498.0f, 232.0f), fUp ? white : CRGBA(190, 200, 215, 255));

    // Punto de volumen alrededor de la perilla.
    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float ang = 3.927f - frac * 4.712f;
    float kx = g_panel.l + 200.0f * sx;
    float ky = g_panel.t + 140.0f * sy;
    FillCircle(kx + cosf(ang) * 42.0f * sx, ky - sinf(ang) * 42.0f * sx,
               3.5f * sx, CRGBA(col.r, col.g, col.b, 255));
}

// ---------------- ESTILO 8: ESTEREO 2 (luces sobre el aparato) ----------------
static bool SkReady8()
{
    bool ok = true;
    for (int i = 10; i < 15; i++)
        if (!SkTexOk(i)) ok = false;
    return ok;
}

// Devuelve el tono (para el boton EQ).
// Los botones de toque son los de siempre (5 pastillas de abajo).
static float SkDrawRadio2(float t, float bass)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    float lv = 1.0f;
    float p = 0.0f;
    switch (g_lightFx)
    {
        case 0:  p = t * 0.15f; lv = LightLevel(t); break;   // RESPIRAR
        case 1:  p = t * 0.35f; lv = LightLevel(t); break;   // TITILAR
        case 2:  p = t * 1.20f; lv = 1.0f; break;            // CARGA
        default: p = bass * 3.0f; lv = LightLevel(t); break; // BAJO
    }
    if (!std::isfinite(lv) || lv < 0.0f) lv = 0.0f;
    if (lv > 1.0f) lv = 1.0f;

    CRGBA col = SkMixCol(p, 255);

    // Aparato apagado y encima la luz de color.
    SkDrawTex(10, g_panel, 255);

    float pa = fmodf(p, 4.0f);
    if (pa < 0.0f) pa += 4.0f;
    int ia = (int)pa;
    if (ia > 3) ia = 3;
    int ib = (ia + 1) & 3;
    float fr = pa - (float)ia;
    fr = fr * fr * (3.0f - 2.0f * fr);

    SkDrawTex(11 + ia, g_panel, (uint8_t)(lv * 255.0f));
    if (fr > 0.01f)
        SkDrawTex(11 + ib, g_panel, (uint8_t)(lv * fr * 255.0f));

    // La pantalla de cristal toma un poco del color de la luz.
    FillBox(SB(345.0f, 50.0f, 1007.0f, 180.0f), CRGBA(col.r, col.g, col.b, 24));

    CRGBA eqc(col.r, col.g, col.b, 120);
    SkInfo(SkLayOld(0.0f, 0.0f, 0.0f), col, CRGBA(215, 225, 235, 255), 0.0f, &eqc);

    // Iconos sobre las pastillas y destello al tocar.
    static const float bcx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };
    static const float bhw[BTN_COUNT] = { 58.0f, 46.0f, 46.0f, 46.0f, 46.0f };
    long long now = NowMs();

    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool fl = (g_flashBtn == i && now < g_flashUntil);

        if (fl)
            FillBox(SB(bcx[i] - bhw[i] + 6.0f, 215.0f, bcx[i] + bhw[i] - 6.0f, 245.0f),
                    CRGBA(col.r, col.g, col.b, 110));

        DrawIcon(i, SB(bcx[i] - 22.0f, 213.0f, bcx[i] + 22.0f, 247.0f),
                 fl ? CRGBA(255, 255, 255, 255) : col);
    }

    // Punto de volumen sobre la perilla.
    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float ang = 3.927f - frac * 4.712f;
    float kx = g_panel.l + 210.0f * sx;
    float ky = g_panel.t + 142.0f * sy;
    FillCircle(kx + cosf(ang) * 46.0f * sx, ky - sinf(ang) * 46.0f * sx,
               4.5f * sx, CRGBA(25, 35, 50, 255));

    static const float hues[4] = { 0.36f, 0.60f, 0.0f, 0.78f };
    return hues[ia];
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

    g_skBudget = 1;

    SkCar* car = SkCarFor(veh);
    int st = (g_skFixed >= 0) ? g_skFixed : car->style;

    // Si faltan las imagenes, se usa el estilo parecido hecho con codigo.
    if (st == 6 && !SkReady6(car->bg)) st = 2;
    if (st == 7 && !SkReady7()) st = 1;
    if (st == 8 && !SkReady8()) st = 1;

    g_skStyle = st;

#ifdef TM_LAYOUT_HOOK
    {
        bool want = (st == 7);
        if (want != g_skStereoLay)
        {
            g_skStereoLay = want;
            Layout();
        }
    }
#endif

    float t = (float)(NowMs() % 3600000LL) / 1000.0f;

    float bass = g_spkBass;
    if (!std::isfinite(bass) || bass < 0.0f) bass = 0.0f;
    if (bass > 1.0f) bass = 1.0f;

    // Radio apagada: pantalla negra y solo el boton de encendido.
    if (!g_radioOn)
    {
        if (st == 6)
        {
            FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 6, 12, 255));
            SkDrawTex(0, g_panel, 255);
            DrawPowerButton();
        }
        else if (st == 7)
        {
            FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));
            SkDrawTex(5, g_panel, 255);
            DrawPowerButton();
        }
        else if (st == 8)
        {
            FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));
            SkDrawTex(10, g_panel, 255);
            DrawPowerButton();
        }
        else if (st != 0)
        {
            FillBox(SB(12.0f, 12.0f, 1068.0f, 268.0f), CRGBA(6, 6, 10, 255));
            DrawPowerButton();
        }
        return;
    }

    float eh = t * 0.05f;

    switch (st)
    {
        case 1: SkDrawPiece(t, bass, true, false); break;
        case 2: SkDrawTouch(t, bass); break;
        case 3: SkDrawNeon(t, bass); eh = t * 0.08f; break;
        case 4: SkDrawPiece(t, bass, true, true); eh = 0.10f; break;
        case 5: SkDrawOnda(t, bass); eh = t * 0.07f; break;
        case 6: SkDrawTouchPng(t, bass, car, veh); eh = t * 0.05f; break;
        case 7: SkDrawStereoPng(t, bass); break;
        case 8: eh = SkDrawRadio2(t, bass); break;
        default: break;
    }

    if (st != 0)
        SkExtras(eh);

    // Los estilos con imagen ya traen su propio marco.
    if (st != 6 && st != 7 && st != 8)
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
            fprintf(f, "9\n# 9=al azar por carro. O fija uno: 0 original, 1 una pieza, 2 tactil, 3 neon, 4 retro, 5 ondas, 6 tactil con imagenes, 7 estereo con luces, 8 estereo 2\n");
            fclose(f);
        }
    }

    g_skFixed = (v >= 0 && v < kSkStyles) ? v : -1;
    Log("SKINS: modo = " + std::string(g_skFixed >= 0 ? "fijo " + std::to_string(g_skFixed) : "al azar por carro"));

#ifdef TM_LAYOUT_HOOK
    g_layoutHook = SkLayoutHook;
    Log("SKINS: gancho de botones listo (estilo 7 activo).");
#else
    Log("SKINS: falta el gancho en radio.h (estilo 7 desactivado, usa el 1).");
#endif

    Events::drawHudEvent += SkinsOnDraw;
}
