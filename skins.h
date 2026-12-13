// skins.h v5 - Estilos de radio (se dibuja ENCIMA de la radio).
// Se incluye en main.cpp DESPUES de eq.h.
//
// Cambios v5:
//   - Cada carro recuerda si su radio estaba encendida o apagada.
//     Al bajarte y volver a montarte NO se apaga. Solo un carro NUEVO empieza apagado.
//   - Radio apagada: se ve el aparato (sin luces ni colores), ya no una barra negra.
//   - Marco metalico con tornillos en los estilos 1, 3, 4 y 5.
//
// Estilos (TrunkMusicEstilos.cfg):
//   0 = tu radio azul de siempre
//   1 = radio de una pieza
//   2 = estereo PRO con luces
//   6 = TACTIL con imagenes
//   3 = neon
//   4 = retro ambar
//   5 = ondas
//   7 = ESTEREO con luces
//   8 = ESTEREO 2 (perilla plateada)
//   9 = al azar por carro (por defecto)
//
// Imagenes (PNG) junto a TrunkMusicSkin.png o en "TrunkMusic imagenes":
//   tm_tactil.png, tm_fondo1.png a tm_fondo4.png,
//   tm_estereo0.png a tm_estereo4.png, tm_radio2_0.png a tm_radio2_4.png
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

// on = la radio de ESTE carro esta encendida.
struct SkCar { void* veh; int style; int bg; int color; bool on; };
static SkCar g_skCars[16];
static int g_skCarN = 0;
static int g_skNext = 0;
static std::mt19937 g_skRng(std::random_device{}());

// Datos de ESTE carro: si es nuevo, se sortean y se recuerdan.
static SkCar* SkCarFor(void* veh)
{
    for (int i = 0; i < g_skCarN; i++)
        if (g_skCars[i].veh == veh) return &g_skCars[i];

    int slot = (g_skCarN < 16) ? g_skCarN++ : (g_skNext++ % 16);
    g_skCars[slot].veh = veh;
    g_skCars[slot].style = (int)(g_skRng() % (unsigned)kSkStyles);
    g_skCars[slot].bg = (int)(g_skRng() % 4u);
    g_skCars[slot].color = (int)(g_skRng() % 4u);
    g_skCars[slot].on = false;   // carro nuevo: radio apagada
    Log("SKINS: carro nuevo -> estilo " + std::to_string(g_skCars[slot].style) +
        " fondo " + std::to_string(g_skCars[slot].bg) +
        " color " + std::to_string(g_skCars[slot].color));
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

// Dibuja YA el texto pendiente del juego, para poder taparlo.
static void SkFlushText()
{
    typedef void (*FnFlush)();
    static FnFlush fn = nullptr;
    static bool tried = false;

    if (!tried)
    {
        tried = true;
        fn = (FnFlush)FindGameSym("_ZN5CFont16RenderFontBufferEv",
                                  "CFont_RenderFontBuffer");
        Log(std::string("SKINS: RenderFontBuffer=") + (fn ? "1" : "0"));
    }

    if (fn) fn();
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

// Mueve los botones de toque a donde estan en el dibujo del estereo 7.
static bool SkStereoButtons()
{
    if (g_skStyle != 7) return false;
    g_btn[BTN_PREV]    = SB(54.0f, 104.0f, 134.0f, 176.0f);
    g_btn[BTN_NEXT]    = SB(263.0f, 104.0f, 343.0f, 176.0f);
    g_btn[BTN_PAUSE]   = SB(152.0f, 92.0f, 248.0f, 188.0f);
    g_btn[BTN_VOLDOWN] = SB(356.0f, 196.0f, 426.0f, 240.0f);
    g_btn[BTN_VOLUP]   = SB(440.0f, 196.0f, 520.0f, 240.0f);
    return true;
}

static bool SkReady7()
{
    bool ok = true;
    for (int i = 5; i < 10; i++)
        if (!SkTexOk(i)) ok = false;
    return ok;
}

// ---------------- MARCO METALICO ----------------
// Cuatro rectangulos que forman un aro (medidas del dibujo 1080 x 280).
static void SkRing(float x0, float y0, float x1, float y1, float w, const CRGBA& c)
{
    FillBox(SB(x0, y0, x1, y0 + w), c);
    FillBox(SB(x0, y1 - w, x1, y1), c);
    FillBox(SB(x0, y0 + w, x0 + w, y1 - w), c);
    FillBox(SB(x1 - w, y0 + w, x1, y1 - w), c);
}

// Marco de metal con bordes de luz y sombra y cuatro tornillos.
static void SkBezel()
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    SkRing(4.0f, 4.0f, 1076.0f, 276.0f, 13.0f, CRGBA(58, 61, 70, 255));
    SkRing(8.0f, 8.0f, 1072.0f, 272.0f, 1.4f, CRGBA(92, 96, 108, 255));

    // Luz arriba y a la izquierda, sombra abajo y a la derecha.
    FillBox(SB(4.0f, 4.0f, 1076.0f, 6.5f), CRGBA(175, 180, 192, 255));
    FillBox(SB(4.0f, 4.0f, 6.5f, 276.0f), CRGBA(150, 155, 168, 255));
    FillBox(SB(4.0f, 273.5f, 1076.0f, 276.0f), CRGBA(12, 13, 17, 255));
    FillBox(SB(1073.5f, 4.0f, 1076.0f, 276.0f), CRGBA(12, 13, 17, 255));

    // Borde hundido alrededor de la pantalla.
    SkRing(17.0f, 17.0f, 1063.0f, 263.0f, 2.0f, CRGBA(8, 9, 12, 255));

    // Tornillos.
    static const float scx[4] = { 11.0f, 1069.0f, 11.0f, 1069.0f };
    static const float scy[4] = { 11.0f, 11.0f, 269.0f, 269.0f };

    for (int i = 0; i < 4; i++)
    {
        float x = g_panel.l + scx[i] * sx;
        float y = g_panel.t + scy[i] * sy;
        FillCircle(x, y, 4.6f * sx, CRGBA(26, 27, 32, 255));
        FillCircle(x, y, 3.7f * sx, CRGBA(160, 164, 176, 255));
        FillCircle(x - 0.5f * sx, y - 0.5f * sx, 2.3f * sx, CRGBA(205, 208, 218, 255));
        FillBox(x - 3.0f * sx, y - 0.5f * sx, x + 3.0f * sx, y + 0.5f * sx,
                CRGBA(38, 40, 46, 255));
    }
}

// metal = true: marco de metal + luz de color por dentro (estilos 1, 3, 4, 5).
// metal = false: solo la luz de color (estilo 0).
static void SkFrame(float t, float bass, float hue, bool metal)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box f;

    float th = 2.0f * sx;
    if (th < 1.5f) th = 1.5f;
    float gt = th * 2.2f;

    if (metal)
    {
        SkBezel();
        f = SB(19.0f, 19.0f, 1061.0f, 261.0f);
    }
    else
    {
        // Tapa el marco azul que dibuja eq.h.
        f = SB(5.0f, 5.0f, 1075.0f, 275.0f);
        CRGBA dark(8, 10, 18, 255);
        float g2 = 3.0f * sx * 2.4f;
        FillBox(f.l, f.t, f.r, f.t + g2, dark);
        FillBox(f.l, f.b - g2, f.r, f.b, dark);
        FillBox(f.l, f.t, f.l + g2, f.b, dark);
        FillBox(f.r - g2, f.t, f.r, f.b, dark);
        th = 3.0f * sx;
        if (th < 2.0f) th = 2.0f;
        gt = th * 2.4f;
    }

    if (g_lightFx != 2)
    {
        float lv = LightLevel(t);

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

    // CARGA: brillo que recorre el marco, del mismo color.
    float P = 2.0f * ((f.r - f.l) + (f.b - f.t));
    const int N = 140;

    for (int k = 0; k < N; k++)
    {
        float x, y;
        SkPerim(f, (float)k * P / (float)N, x, y);
        float u = t * 0.8f - (float)k / (float)N * 3.0f;
        float v = 0.35f + 0.65f * (u - floorf(u));
        FillBox(x - th, y - th, x + th, y + th, SkHsv(hue, 1.0f, v, 255));
    }
}

// ---------------- LETRA DE PUNTOS (pantalla de radio) ----------------
// Matriz de 5 x 7, de ' ' a 'Z'.
static const uint8_t kSkFont[59][5] = {
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62}, {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00}, {0x08,0x2A,0x1C,0x2A,0x08}, {0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
    {0x00,0x08,0x14,0x22,0x41}, {0x14,0x14,0x14,0x14,0x14}, {0x41,0x22,0x14,0x08,0x00}, {0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x01,0x01}, {0x3E,0x41,0x41,0x51,0x32},
    {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00}, {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x04,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F}, {0x1F,0x20,0x40,0x20,0x1F}, {0x7F,0x20,0x18,0x20,0x7F},
    {0x63,0x14,0x08,0x14,0x63}, {0x03,0x04,0x78,0x04,0x03}, {0x61,0x51,0x49,0x45,0x43},
};

// Pasa a mayusculas y quita acentos.
static std::string SkUpper(const std::string& s)
{
    std::string o;
    for (size_t i = 0; i < s.size(); i++)
    {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80)
        {
            if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
            if (c == '_') c = '-';
            if (c >= 32 && c <= 90) o += (char)c;
            else o += ' ';
        }
        else if (c == 0xC3 && i + 1 < s.size())
        {
            unsigned char d = (unsigned char)(((unsigned char)s[++i]) | 0x20);
            char r = ' ';
            if (d == 0xA1) r = 'A';
            else if (d == 0xA9) r = 'E';
            else if (d == 0xAD) r = 'I';
            else if (d == 0xB3) r = 'O';
            else if (d == 0xBA || d == 0xBC) r = 'U';
            else if (d == 0xB1) r = 'N';
            o += r;
        }
    }
    return o;
}

// x, y, cell en medidas del dibujo. Si el texto no cabe, va corriendo.
static void SkDots(float x, float y, float cell, const std::string& text,
                   const CRGBA& c, int maxChars)
{
    std::string s = SkUpper(text);
    if ((int)s.size() > maxChars)
    {
        std::string loop = s + "   ";
        size_t off = (size_t)((NowMs() / 300) % (long long)loop.size());
        s = (loop + loop).substr(off, (size_t)maxChars);
    }

    for (size_t n = 0; n < s.size(); n++)
    {
        const uint8_t* g = kSkFont[(unsigned char)s[n] - 32];
        float cx = x + (float)n * cell * 6.0f;

        for (int col = 0; col < 5; col++)
        {
            int row = 0;
            while (row < 7)
            {
                if (!(g[col] & (1 << row))) { row++; continue; }
                int end = row;
                while (end < 7 && (g[col] & (1 << end))) end++;

                // Junta los puntos seguidos para dibujar menos.
                float px = cx + (float)col * cell;
                FillBox(SB(px, y + (float)row * cell,
                           px + cell * 0.86f, y + (float)end * cell - cell * 0.14f), c);
                row = end;
            }
        }
    }
}

static std::string SkTimeText()
{
    int ps = (int)g_posSec.load(), ls = (int)g_lenSec.load();
    char tb[48];
    if (ls > 0)
        snprintf(tb, sizeof(tb), "%02d:%02d / %02d:%02d", ps / 60, ps % 60, ls / 60, ls % 60);
    else
        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);
    return tb;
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
    float dot = 0.0f;              // > 0: letra de puntos de ese tamano
    int dotChars = 0;              // letras que caben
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
// eqc = color fijo de las barras (o nullptr para degradado).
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

    if (L.dot > 0.0f)
    {
        SkDots(L.tx, L.yT, L.dot, title, c1, L.dotChars);
        if (!artist.empty())
            SkDots(L.tx, L.yA, L.dot * 0.72f, artist, c2, (int)(L.dotChars * 1.35f));
        SkDots(L.tx, L.yP, L.dot * 0.75f, SkTimeText(), c1, 16);
    }
    else
    {
    DrawText(tx, g_panel.t + L.yT * sy, kTitleScale * unit * 0.62f,
             kTitleScale * unit, c1, Cut(title, L.maxT).c_str());

    if (!artist.empty())
        DrawText(tx, g_panel.t + L.yA * sy, kSmallScale * unit * 0.62f,
                 kSmallScale * unit, c2, Cut(artist, L.maxA).c_str());

    std::string tb = SkTimeText();

    DrawText(tx, g_panel.t + L.yP * sy, kSmallScale * unit * 0.62f,
             kSmallScale * unit, c1, tb.c_str());
    }

    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    int ps = (int)posS;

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
        CRGBA ec = eqc ? *eqc : SkHsv(hue + (float)i * 0.01f, 0.8f, 1.0f, (uint8_t)L.eqAlpha);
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

// ---------------- RADIO APAGADA (estilos 1 a 5) ----------------
// El aparato se ve completo pero sin luces ni colores.
static void SkDrawOff(int st)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    VGrad(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(36, 37, 43, 255), CRGBA(10, 10, 13, 255));

    // Pantalla de cristal apagada, con un reflejo suave arriba.
    Box scr = (st == 2) ? SB(22.0f, 18.0f, 866.0f, 180.0f)
            : (st == 1 || st == 4) ? SB(337.0f, 42.0f, 1015.0f, 188.0f)
            : SB(30.0f, 30.0f, 1050.0f, 190.0f);
    FillBox(scr, CRGBA(3, 4, 6, 255));
    FillBox(scr.l, scr.t, scr.r, scr.t + (scr.b - scr.t) * 0.40f, CRGBA(255, 255, 255, 9));

    // Perilla apagada.
    if (st == 1 || st == 4 || st == 2)
    {
        float kx = g_panel.l + ((st == 2) ? 978.0f : 210.0f) * sx;
        float ky = g_panel.t + ((st == 2) ? 100.0f : 142.0f) * sy;
        float k = (st == 2) ? 0.9f : 1.0f;
        FillCircle(kx, ky, 70.0f * k * sx, CRGBA(20, 21, 25, 255));
        FillCircle(kx, ky, 62.0f * k * sx, CRGBA(88, 91, 100, 255));
        FillCircle(kx, ky, 52.0f * k * sx, CRGBA(60, 62, 70, 255));
        FillCircle(kx - 8.0f * sx, ky - 10.0f * sx, 18.0f * k * sx, CRGBA(78, 81, 90, 255));
    }

    if (st != 2) SkBezel();

    // Teclas apagadas.
    static const float bcx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };
    static const float bhw[BTN_COUNT] = { 54.0f, 44.0f, 44.0f, 44.0f, 44.0f };

    for (int i = 0; i < BTN_COUNT; i++)
    {
        FillBox(SB(bcx[i] - bhw[i], 206.0f, bcx[i] + bhw[i], 256.0f), CRGBA(26, 27, 32, 255));
        FillBox(SB(bcx[i] - bhw[i], 251.0f, bcx[i] + bhw[i], 256.0f), CRGBA(14, 14, 18, 255));
        DrawIcon(i, SB(bcx[i] - 22.0f, 208.0f, bcx[i] + 22.0f, 246.0f), CRGBA(92, 96, 106, 255));
    }

    DrawPowerButton();
}

// ---------------- ESTILO 1 y 4: RADIO DE UNA PIEZA ----------------
static void SkDrawPiece(float t, float bass, bool retro, float hue)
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
        float lit = 0.35f + 0.65f * bass;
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

    CRGBA lcd = SkHsv(hue, retro ? 0.9f : 0.45f, 1.0f, 255);
    SkInfo(SkLayOld(860.0f, 50.0f, 0.45f), lcd, CRGBA(170, 190, 200, 255),
           hue, nullptr);

    SkButtons(false, CRGBA(46, 46, 52, 255), SkHsv(hue, retro ? 0.9f : 0.5f, 1.0f, 255));
}

// ---------------- ESTILO 3: NEON ----------------
static void SkDrawNeon(float hue)
{
    Box scr = SB(12.0f, 12.0f, 1068.0f, 268.0f);
    FillBox(scr, CRGBA(4, 4, 8, 255));

    float bw = (scr.r - scr.l) / (float)kEqBands;
    for (int i = 0; i < kEqBands; i++)
    {
        float h = (0.12f + 0.88f * g_eq[i].load()) * (scr.b - scr.t) * 0.92f;
        FillBox(scr.l + i * bw + 2.0f, scr.b - h, scr.l + (i + 1) * bw - 2.0f, scr.b,
                SkHsv(hue + (float)i * 0.01f, 1.0f, 1.0f, 170));
    }

    FillBox(SB(30.0f, 36.0f, 790.0f, 128.0f), CRGBA(0, 0, 0, 150));

    SkInfo(SkLayOld(40.0f, 60.0f, 0.9f), CRGBA(255, 255, 255, 255),
           CRGBA(220, 230, 255, 255), hue, nullptr);
    SkButtons(true, CRGBA(0, 0, 0, 160), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 5: ONDAS ----------------
static void SkDrawOnda(float t, float bass, float hue)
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
                    SkHsv(hue + (float)k * 0.02f, 0.9f, 1.0f, 210));
        }
    }

    FillBox(SB(30.0f, 36.0f, 790.0f, 128.0f), CRGBA(0, 0, 0, 120));

    SkInfo(SkLayOld(40.0f, 60.0f, 0.9f), CRGBA(255, 255, 255, 255),
           CRGBA(210, 225, 255, 255), hue, nullptr);
    SkButtons(true, CRGBA(255, 255, 255, 40), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 6: TACTIL CON IMAGENES ----------------
// Marco PNG y atras el fondo de este carro, que flota y late con el bajo.
static void SkDrawTouchPng(float t, float bass, int bg)
{
    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 6, 12, 255));

    float dx = sinf(t * 0.21f) * 14.0f;
    float dy = sinf(t * 0.29f + 1.0f) * 8.0f;
    float zoom = 1.0f + 0.03f * bass;
    float hw = (472.0f + 14.0f) * zoom;
    float hh = (78.0f + 10.0f) * zoom;
    Box r = SB(540.0f + dx - hw, 122.0f + dy - hh, 540.0f + dx + hw, 122.0f + dy + hh);

    if (SkTexOk(1 + bg))
        SkDrawTex(1 + bg, r, 255);

    // Oscurece un poco para que el texto se lea.
    VGrad(SB(68.0f, 44.0f, 1012.0f, 200.0f), CRGBA(0, 0, 0, 25), CRGBA(0, 0, 0, 150));

    // Marco (tapa lo que se salio de la pantalla).
    SkDrawTex(0, g_panel, 255);

    static const uint8_t acc[4][3] = {
        {120, 200, 255}, {195, 150, 255}, {110, 240, 200}, {255, 175, 90}
    };
    CRGBA accent(acc[bg][0], acc[bg][1], acc[bg][2], 255);

    SkLay L = SkLayOld(95.0f, 62.0f, 0.9f);
    L.yT = 56.0f; L.yA = 86.0f; L.yP = 112.0f;
    L.by0 = 150.0f; L.by1 = 156.0f;
    SkInfo(L, CRGBA(255, 255, 255, 255), accent, 0.0f, &accent);

    SkButtons(true, CRGBA(0, 0, 0, 120), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 7: ESTEREO CON LUCES ----------------
// verde, azul, rojo, morado
static const uint8_t kSkCol[4][3] = {
    {90, 255, 130}, {100, 175, 255}, {255, 95, 85}, {195, 115, 255}
};

// Brillo de la luz segun el efecto elegido (el color no cambia).
static float SkLevel(float t)
{
    float lv = (g_lightFx == 2) ? 1.0f : LightLevel(t);
    if (!std::isfinite(lv) || lv < 0.0f) lv = 0.0f;
    if (lv > 1.0f) lv = 1.0f;
    return lv;
}

static void SkDrawStereoPng(float t, int color)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    CRGBA col(kSkCol[color][0], kSkCol[color][1], kSkCol[color][2], 255);

    // Fondo de la pantalla del estereo.
    FillBox(SB(437.0f, 74.0f, 891.0f, 174.0f),
            CRGBA((uint8_t)(3 + col.r / 16), (uint8_t)(6 + col.g / 16), (uint8_t)(10 + col.b / 16), 255));

    // Estereo apagado y encima la luz del color del carro.
    SkDrawTex(5, g_panel, 255);
    SkDrawTex(6 + color, g_panel, (uint8_t)(SkLevel(t) * 255.0f));

    // Texto en la pantalla.
    SkLay L;
    L.tx = 452.0f; L.yT = 80.0f; L.yA = 106.0f; L.yP = 130.0f;
    L.clkX = 0.0f; L.clkY = 0.0f; L.clkS = 0.0f;
    L.bx0 = 452.0f; L.bx1 = 880.0f; L.by0 = 156.0f; L.by1 = 161.0f;
    L.ex = 452.0f; L.ey = 172.0f; L.ew = 428.0f; L.eh = 70.0f;
    L.maxT = 15; L.maxA = 20;
    L.eqAlpha = 90;
    L.yT = 80.0f; L.yA = 109.0f; L.yP = 131.0f;
    L.dot = 3.6f; L.dotChars = 19;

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
               3.5f * sx, col);
}

// ---------------- ESTILO 8: ESTEREO 2 (luces sobre el aparato) ----------------
static bool SkReady8()
{
    bool ok = true;
    for (int i = 10; i < 15; i++)
        if (!SkTexOk(i)) ok = false;
    return ok;
}

static void SkDrawRadio2(float t, int color)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    CRGBA col(kSkCol[color][0], kSkCol[color][1], kSkCol[color][2], 255);

    // Aparato apagado y encima la luz del color del carro.
    SkDrawTex(10, g_panel, 255);
    SkDrawTex(11 + color, g_panel, (uint8_t)(SkLevel(t) * 255.0f));

    // La pantalla de cristal toma un poco del color de la luz.
    FillBox(SB(345.0f, 50.0f, 1007.0f, 180.0f), CRGBA(col.r, col.g, col.b, 24));

    CRGBA eqc(col.r, col.g, col.b, 120);
    SkLay L = SkLayOld(0.0f, 0.0f, 0.0f);
    L.yT = 56.0f; L.yA = 93.0f; L.yP = 121.0f;
    L.dot = 4.0f; L.dotChars = 17;
    SkInfo(L, col, CRGBA(215, 225, 235, 255), 0.0f, &eqc);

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
}

// ---------------- ESTILO 2: ESTEREO PRO ----------------
static void SkDrawPro(float t, float bass, int color)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;
    CRGBA col(kSkCol[color][0], kSkCol[color][1], kSkCol[color][2], 255);
    CRGBA dim(col.r, col.g, col.b, 45);
    CRGBA soft(225, 232, 240, 255);
    float lv = SkLevel(t);

    VGrad(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(46, 48, 56, 255), CRGBA(9, 9, 12, 255));
    FillBox(SB(22.0f, 18.0f, 866.0f, 180.0f), CRGBA(2, 3, 6, 255));

    std::string title, artist;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
        artist = g_infoArtist;
    }
    if (title.empty()) title = "TrunkMusic";

    // Linea de arriba: siempre el titulo.
    SkDots(40.0f, 30.0f, 5.0f, title, col, 26);

    // Parte de abajo: cambia cada 6 segundos.
    int mode = (int)(t / 6.0f) % 3;
    if (mode == 0)
    {
        if (!artist.empty()) SkDots(40.0f, 82.0f, 3.6f, artist, soft, 37);
        SkDots(40.0f, 124.0f, 4.4f, SkTimeText(), col, 16);
    }
    else if (mode == 1)
    {
        // Analizador por bloques.
        float w = 804.0f / (float)kEqBands;
        for (int i = 0; i < kEqBands; i++)
        {
            int lit = 1 + (int)(g_eq[i].load() * 8.0f);
            for (int k = 0; k < 9; k++)
            {
                float x = 42.0f + i * w;
                float y = 168.0f - k * 10.0f;
                FillBox(SB(x, y - 7.0f, x + w - 6.0f, y), k < lit ? col : dim);
            }
        }
    }
    else
    {
        int h = 0, m = 0;
        char cb[16];
        if (SkClock(h, m)) snprintf(cb, sizeof(cb), "%02d:%02d", h, m);
        else               snprintf(cb, sizeof(cb), "--:--");
        SkDots(296.0f, 86.0f, 12.0f, cb, col, 5);
    }

    // Columnas de nivel junto a la pantalla.
    int vu = (int)(bass * 14.0f);
    for (int k = 0; k < 14; k++)
    {
        float y = 178.0f - k * 11.4f;
        FillBox(SB(874.0f, y - 8.0f, 888.0f, y), k <= vu ? col : dim);
    }

    // Perilla con aro: se llena con el bajo y un punto de luz da vueltas.
    float kx = g_panel.l + 978.0f * sx;
    float ky = g_panel.t + 100.0f * sy;
    const int N = 28;
    int lit = (int)(bass * N);
    int head = (int)(t * 16.0f) % N;
    for (int k = 0; k < N; k++)
    {
        float a = 4.712f - (float)k * 6.2831853f / (float)N;
        bool on = k < lit || (head - k + N) % N < 4;
        CRGBA c = on ? CRGBA(col.r, col.g, col.b, (uint8_t)(lv * 255.0f)) : dim;
        FillCircle(kx + cosf(a) * 74.0f * sx, ky - sinf(a) * 74.0f * sx, 5.0f * sx, c);
    }
    FillCircle(kx, ky, 62.0f * sx, CRGBA(30, 31, 36, 255));
    FillCircle(kx, ky, 52.0f * sx, CRGBA(140, 144, 154, 255));
    FillCircle(kx, ky, 42.0f * sx, CRGBA(70, 73, 82, 255));

    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float ang = 3.927f - frac * 4.712f;
    FillCircle(kx + cosf(ang) * 32.0f * sx, ky - sinf(ang) * 32.0f * sx, 5.0f * sx, col);

    // Tira de luces: corre desde el centro hacia los lados.
    for (int k = 0; k < 40; k++)
    {
        float d = fabsf((float)k - 19.5f);
        float u = t * 1.6f - d / 9.0f;
        float a = (0.15f + 0.85f * (u - floorf(u))) * lv;
        if (d < bass * 20.0f) a = lv;
        float x = 24.0f + k * 21.1f;
        FillBox(SB(x, 184.0f, x + 17.0f, 191.0f),
                CRGBA(col.r, col.g, col.b, (uint8_t)(a * 255.0f)));
    }

    // Aviso de bajo fuerte.
    bool boom = bass > 0.55f;
    FillBox(SB(40.0f, 209.0f, 196.0f, 252.0f), boom ? col : CRGBA(24, 25, 30, 255));
    SkDots(51.0f, 220.0f, 3.4f, "BASS MAX", boom ? CRGBA(8, 8, 10, 255) : col, 8);

    // Teclas con luz que va pasando.
    static const float bcx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };
    static const float bhw[BTN_COUNT] = { 54.0f, 44.0f, 44.0f, 44.0f, 44.0f };
    long long now = NowMs();
    int wave = (int)(t * 5.0f) % 8;

    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool fl = (g_flashBtn == i && now < g_flashUntil);
        FillBox(SB(bcx[i] - bhw[i], 206.0f, bcx[i] + bhw[i], 256.0f),
                fl ? col : CRGBA(30, 32, 38, 255));
        FillBox(SB(bcx[i] - bhw[i], 251.0f, bcx[i] + bhw[i], 256.0f),
                (wave == i) ? col : dim);
        DrawIcon(i, SB(bcx[i] - 22.0f, 208.0f, bcx[i] + 22.0f, 246.0f),
                 fl ? CRGBA(8, 8, 10, 255) : soft);
    }
}

// ---------------- INDICADOR DE VOLUMEN ----------------
// Sale 2 segundos cuando cambias el volumen.
static void SkVolume(const CRGBA& col)
{
    static float last = -1.0f;
    static long long until = 0;

    float v = g_userVol.load();
    long long now = NowMs();
    if (last >= 0.0f && fabsf(v - last) > 0.001f) until = now + 2000;
    last = v;
    if (now >= until) return;

    float frac = v / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    int pct = (int)(frac * 100.0f + 0.5f);

    char tb[24];
    if (pct <= 0)        snprintf(tb, sizeof(tb), "SILENCIO");
    else if (pct >= 100) snprintf(tb, sizeof(tb), "VOLUMEN MAX");
    else                 snprintf(tb, sizeof(tb), "VOLUMEN %d%%", pct);

    // Saca el texto pendiente para que el cuadro lo tape.
    SkFlushText();

    FillBox(SB(236.0f, 46.0f, 844.0f, 190.0f), col);
    FillBox(SB(240.0f, 50.0f, 840.0f, 186.0f), CRGBA(4, 5, 9, 255));

    // Letrero centrado.
    float w = (float)strlen(tb) * 6.0f * 6.0f - 6.0f;
    SkDots(540.0f - w * 0.5f, 68.0f, 6.0f, tb, col, 14);

    // 20 barritas que van creciendo.
    int lit = (int)(frac * 20.0f + 0.5f);
    for (int i = 0; i < 20; i++)
    {
        float x = 262.0f + i * 28.0f;
        float h = 20.0f + i * 2.2f;
        FillBox(SB(x, 176.0f - h, x + 20.0f, 176.0f),
                i < lit ? col : CRGBA(col.r, col.g, col.b, 45));
    }
}

// ---------------- DIBUJO ----------------
static void SkinsOnDraw()
{
#ifdef TM_HIDE_BASE
    g_skHideBase = false;   // si algo falla, la radio normal se dibuja sola
#endif

    static bool s_wasIn = false;
    static void* s_lastVeh = nullptr;

    bool in = g_inVeh.load();

    // Igual que eq.h: a pie no se ve nada.
    if (!in || !RadioVisible())
    {
        s_wasIn = false;
        return;
    }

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

    // Radio de ESTE carro: al montarte recupera como la dejaste.
    // Un carro nuevo empieza apagado (su musica ya nace en pausa).
    bool entered = (!s_wasIn || veh != s_lastVeh);
    s_wasIn = true;
    s_lastVeh = veh;

    if (entered)
    {
        g_radioOn = car->on;
        if (!g_radioOn) g_eqOpen = false;
        Log(std::string("SKINS: entras al carro, radio ") + (car->on ? "encendida." : "apagada."));
    }
    else
        car->on = g_radioOn;

    int st = (g_skFixed >= 0) ? g_skFixed : car->style;

    // Sin TrunkMusicSkin.png la radio normal se ve fea: se usa el estilo 8.
    if (st == 0 && g_skinTried && !g_skinOk) st = 8;

    // Si faltan las imagenes, se usa la radio de una pieza.
    if (st == 6 && !SkReady6(car->bg)) st = 1;
    if (st == 7 && !SkReady7()) st = 1;
    if (st == 8 && !SkReady8()) st = 1;

    g_skStyle = st;

#ifdef TM_HIDE_BASE
    g_skHideBase = (st != 0);
#endif

    SkStereoButtons();

    // Saca el texto de la radio normal ANTES de taparla (evita texto doble).
    if (st != 0) SkFlushText();

    float t = (float)(NowMs() % 3600000LL) / 1000.0f;

    float bass = g_spkBass;
    if (!std::isfinite(bass) || bass < 0.0f) bass = 0.0f;
    if (bass > 1.0f) bass = 1.0f;

    // Radio apagada: el aparato se ve sin luz y solo el boton de encendido.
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
            SkDrawOff(st);
        }
        return;
    }

    // Color fijo de este carro (verde, azul, rojo, morado).
    static const float hues[4] = { 0.36f, 0.60f, 0.0f, 0.78f };
    float hue = hues[car->color];
    float eh = hue;

    switch (st)
    {
        case 1: SkDrawPiece(t, bass, false, hue); break;
        case 2: SkDrawPro(t, bass, car->color); break;
        case 3: SkDrawNeon(hue); break;
        case 4: SkDrawPiece(t, bass, true, 0.10f); eh = 0.10f; break;
        case 5: SkDrawOnda(t, bass, hue); break;
        case 6: SkDrawTouchPng(t, bass, car->bg); break;
        case 7: SkDrawStereoPng(t, car->color); break;
        case 8: SkDrawRadio2(t, car->color); break;
        default: break;
    }

    // Los estilos con imagen (y el PRO) ya traen su propio marco.
    if (st != 2 && st != 6 && st != 7 && st != 8)
        SkFrame(t, bass, (st == 4) ? 0.10f : hue, st != 0);

    if (st != 0)
        SkExtras(eh);

    SkVolume(CRGBA(kSkCol[car->color][0], kSkCol[car->color][1],
                   kSkCol[car->color][2], 255));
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
            fprintf(f, "9\n# 9=al azar por carro. O fija uno: 0 original, 1 una pieza, 2 estereo PRO, 6 tactil, 3 neon, 4 retro, 5 ondas, 7 estereo con luces, 8 estereo 2\n");
            fclose(f);
        }
    }

    g_skFixed = (v >= 0 && v < kSkStyles) ? v : -1;
    Log("SKINS: modo = " + std::string(g_skFixed >= 0 ? "fijo " + std::to_string(g_skFixed) : "al azar por carro"));

    g_btnHook = SkStereoButtons;
    Events::drawHudEvent += SkinsOnDraw;
}
