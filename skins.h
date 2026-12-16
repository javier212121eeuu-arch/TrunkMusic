// skins.h v8 - Los 4 estilos con imagenes PNG y cambio de color (se dibuja ENCIMA de la radio).
// Se incluye en main.cpp DESPUES de eq.h.
//
// Estilos que quedan:
//   6 = TACTIL: fondos animados que se mezclan solos, brillo de cristal y late con el bajo
//   7 = ESTEREO con luces: los colores cambian solos (verde, azul, rojo, morado)
//   8 = ESTEREO 2 (perilla plateada): los colores cambian solos
//   10 = SONY: pantalla con letras de puntos, colores que cambian solos
//        (la luz roja del aparato pasa a verde, azul, rojo y morado)
//
// Se quitaron: radio de una pieza, PRO, neon, retro, ondas y el marco metalico.
//
// COLORES: cambian solos (suave) y tambien puedes cambiarlos TOCANDO la pantalla
// de la radio (un toque corto en una zona libre). No altera los efectos de luz
// (RESPIRAR, TITILAR, CARGA, BAJO): esos siguen igual, solo cambia el color.
//
// Archivo de ajuste: TrunkMusicEstilos.cfg  ->  "9 1"
//   primer numero : 9 = al azar por carro | 6, 7, 8 o 10 = fijo
//   segundo numero: 1 = los colores/fondos cambian solos (y con toque) | 0 = solo con toque
//
// Imagenes (PNG) junto a TrunkMusicSkin.png o en "TrunkMusic imagenes":
//   tm_tactil.png, tm_fondo1.png a tm_fondo4.png,
//   tm_estereo0.png a tm_estereo4.png, tm_radio2_0.png a tm_radio2_4.png,
//   tm_sony0.png a tm_sony4.png
//
// Si faltan las imagenes de un estilo, se usa otro que si este completo.
// Si no hay ninguno, se ve la radio normal de radio.h.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

static const int kSkList[4] = { 6, 7, 8, 10 };
static int g_skStyle = 0;
static int g_skFixed = -1;    // -1 = al azar por carro
static bool g_skCycle = true; // colores y fondos que cambian solos

// Cambio suave de un color (o fondo) al siguiente. Cada carro lleva el suyo.
struct SkFade
{
    int cur = 0;          // el de ahora
    int nxt = 0;          // el que viene
    float f = 0.0f;       // avance de la mezcla (0 a 1)
    float timer = 0.0f;   // segundos quieto
    float len = 3.0f;     // segundos que dura esta mezcla
    bool go = false;      // true = mezclando
    long long last = 0;
};

// on = la radio de ESTE carro esta encendida.
struct SkCar { void* veh; int style; int bg; int color; bool on; SkFade cf; SkFade bf; };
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
    g_skCars[slot].style = kSkList[g_skRng() % 4u];
    g_skCars[slot].bg = (int)(g_skRng() % 4u);
    g_skCars[slot].color = (int)(g_skRng() % 4u);
    g_skCars[slot].on = false;   // carro nuevo: radio apagada
    g_skCars[slot].cf = SkFade();
    g_skCars[slot].cf.cur = g_skCars[slot].color;
    g_skCars[slot].bf = SkFade();
    g_skCars[slot].bf.cur = g_skCars[slot].bg;
    Log("SKINS: carro nuevo -> estilo " + std::to_string(g_skCars[slot].style) +
        " fondo " + std::to_string(g_skCars[slot].bg) +
        " color " + std::to_string(g_skCars[slot].color));
    return &g_skCars[slot];
}

static uint8_t* s_skHour = nullptr;
static uint8_t* s_skMin = nullptr;

// ---------------- UTILES ----------------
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

static float SkSmooth(float x)
{
    if (x < 0.0f) x = 0.0f;
    if (x > 1.0f) x = 1.0f;
    return x * x * (3.0f - 2.0f * x);
}

// Avanza el cambio de color. n = cuantas opciones hay.
// a = la de ahora, b = la que viene, f = cuanto se ha mezclado (0 a 1).
// Con autoOn = false solo cambia cuando tocas la pantalla.
static void SkFadeStep(SkFade& d, bool autoOn, float dwell, float fade, int n,
                       int& a, int& b, float& f)
{
    long long now = NowMs();
    float dt = d.last ? (float)(now - d.last) / 1000.0f : 0.0f;
    d.last = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;   // si el dibujo se detuvo, no da saltos

    if (!d.go)
    {
        if (autoOn)
        {
            d.timer += dt;
            if (d.timer >= dwell)
            {
                d.go = true;
                d.nxt = (d.cur + 1) % n;
                d.f = 0.0f;
                d.len = fade;
            }
        }
    }
    else
    {
        d.f += dt / d.len;
        if (d.f >= 1.0f)
        {
            d.cur = d.nxt;
            d.f = 0.0f;
            d.go = false;
            d.timer = 0.0f;
        }
    }

    a = d.cur % n;
    b = d.go ? (d.nxt % n) : a;
    f = d.go ? SkSmooth(d.f) : 0.0f;
}

// Cambio a mano: pasa YA al siguiente color (mezcla rapida).
static void SkFadeKick(SkFade& d, int n)
{
    if (d.go) d.cur = d.nxt;
    d.nxt = (d.cur + 1) % n;
    d.go = true;
    d.f = 0.0f;
    d.timer = 0.0f;
    d.len = 0.5f;
}

// ---------------- IMAGENES PNG ----------------
// 0 tactil | 1-4 fondos | 5 estereo apagado | 6-9 estereo verde, azul, rojo, morado
// 10 radio2 apagado | 11-14 radio2 verde, azul, rojo, morado
// 15 sony apagado | 16-19 sony verde, azul, rojo, morado
static const int kSkTexN = 20;
static const char* kSkFiles[kSkTexN] = {
    "tm_tactil.png",
    "tm_fondo1.png", "tm_fondo2.png", "tm_fondo3.png", "tm_fondo4.png",
    "tm_estereo0.png",
    "tm_estereo1.png", "tm_estereo2.png", "tm_estereo3.png", "tm_estereo4.png",
    "tm_radio2_0.png",
    "tm_radio2_1.png", "tm_radio2_2.png", "tm_radio2_3.png", "tm_radio2_4.png",
    "tm_sony0.png",
    "tm_sony1.png", "tm_sony2.png", "tm_sony3.png", "tm_sony4.png"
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
            // Tercer intento: nombre real de la carpeta usada en Android (con guion bajo).
            snprintf(path, sizeof(path), "%s/TrunkMusic_imagenes/%s", kBaseDir, kSkFiles[idx]);
            if (!LoadPngRGBA(path, px, w, h))
            {
                Log(std::string("SKINS: no se pudo leer ") + kSkFiles[idx] +
                    " (rutas raiz, TrunkMusic imagenes y TrunkMusic_imagenes)");
                return false;
            }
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

// 1 = todas listas | 0 = todavia cargando | 2 = alguna fallo.
static int SkStatus(int first, int last)
{
    int res = 1;

    for (int i = first; i <= last; i++)
    {
        if (!SkTexOk(i))
        {
            if (g_skState[i] == 2) return 2;
            res = 0;
        }
    }

    return res;
}

static void SkRange(int style, int& a, int& b)
{
    if (style == 6)      { a = 0;  b = 4;  }
    else if (style == 7) { a = 5;  b = 9;  }
    else if (style == 10){ a = 15; b = 19; }
    else                 { a = 10; b = 14; }
}

// Elige el estilo que se puede dibujar. 0 = esperar (se ve la radio normal).
static int SkPickStyle(int wanted)
{
    int cand[4] = { wanted, 0, 0, 0 };
    int n = 1;
    for (int i = 0; i < 4; i++)
        if (kSkList[i] != wanted && n < 4) cand[n++] = kSkList[i];

    for (int i = 0; i < 4; i++)
    {
        int a, b;
        SkRange(cand[i], a, b);
        int s = SkStatus(a, b);
        if (s == 1) return cand[i];
        if (s == 0) return 0;     // todavia cargando: espera
    }

    return 0;                     // ninguna imagen: radio normal
}

static void SkDrawTex(int idx, const Box& b, uint8_t a)
{
    if (a == 0) return;
    CRect rc(b.l, b.t, b.r, b.b);
    CRGBA c(255, 255, 255, a);
    g_skSpr[idx].Draw(rc, c);
}

// Botones de toque del SONY (estilo 10), en medidas del dibujo 1080 x 280:
// anterior, pausa, siguiente, volumen -, volumen +
static const float kSonyBtn[BTN_COUNT][4] = {
    { 915.0f, 192.0f, 985.0f, 236.0f },   // anterior  (|<< de la derecha, abajo)
    { 752.0f, 184.0f, 820.0f, 214.0f },   // pausa     (>II de la pantalla)
    { 915.0f,  38.0f, 995.0f,  80.0f },   // siguiente (>>| de la derecha, arriba)
    { 278.0f, 184.0f, 325.0f, 214.0f },   // volumen - (flecha ALBUM abajo)
    { 340.0f, 184.0f, 388.0f, 214.0f }    // volumen + (flecha ALBUM arriba)
};

// Mueve los botones de toque a donde estan en el dibujo del estereo 7 y del SONY.
static bool SkStereoButtons()
{
    if (g_skStyle == 10)
    {
        for (int i = 0; i < BTN_COUNT; i++)
            g_btn[i] = SB(kSonyBtn[i][0], kSonyBtn[i][1], kSonyBtn[i][2], kSonyBtn[i][3]);

        g_eqToggle = SB(335.0f, 100.0f, 395.0f, 128.0f);   // letrero EQ de la pantalla
        g_pwrBox = SB(852.0f, 208.0f, 908.0f, 258.0f);     // aro rojo de abajo a la derecha
        return true;
    }

    if (g_skStyle != 7) return false;
    g_btn[BTN_PREV]    = SB(54.0f, 104.0f, 134.0f, 176.0f);
    g_btn[BTN_NEXT]    = SB(263.0f, 104.0f, 343.0f, 176.0f);
    g_btn[BTN_PAUSE]   = SB(152.0f, 92.0f, 248.0f, 188.0f);
    g_btn[BTN_VOLDOWN] = SB(356.0f, 196.0f, 426.0f, 240.0f);
    g_btn[BTN_VOLUP]   = SB(440.0f, 196.0f, 520.0f, 240.0f);
    return true;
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
static void SkInfo(const SkLay& L, const CRGBA& c1, const CRGBA& c2, const CRGBA& eqc)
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
        FillBox(SB(x0, L.ey - h, x0 + step * 0.66f, L.ey), eqc);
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

// Marca de redimensionar (esquina de abajo a la derecha).
static void SkResizeMark()
{
    for (int i = 0; i < 3; i++)
    {
        float off = 4.0f + i * 3.5f;
        FillBox(g_panel.r - off - 3.0f, g_panel.b - 3.0f,
                g_panel.r - 3.0f, g_panel.b - off - 3.0f,
                CRGBA(120, 160, 210, 150));
    }
}

// Boton EQ, boton de encendido y marca de tamano.
static void SkExtras(const CRGBA& on)
{
    FillBox(SB(808.0f, 192.0f, 882.0f, 232.0f), g_eqOpen ? on : CRGBA(20, 40, 70, 255));
    EqText(g_panel.l + (g_panel.r - g_panel.l) * 0.76f,
           (g_eqToggle.t + g_eqToggle.b) * 0.5f - 3.0f, "EQ");

    DrawPowerButton();
    SkResizeMark();
}

// ---------------- COLORES ----------------
// verde, azul, rojo, morado (mismo orden que las imagenes 1 a 4)
static const uint8_t kSkCol[4][3] = {
    {90, 255, 130}, {100, 175, 255}, {255, 95, 85}, {195, 115, 255}
};

static CRGBA SkMixCol(int a, int b, float f)
{
    float r = kSkCol[a][0] + ((float)kSkCol[b][0] - (float)kSkCol[a][0]) * f;
    float g = kSkCol[a][1] + ((float)kSkCol[b][1] - (float)kSkCol[a][1]) * f;
    float bl = kSkCol[a][2] + ((float)kSkCol[b][2] - (float)kSkCol[a][2]) * f;
    return CRGBA((uint8_t)r, (uint8_t)g, (uint8_t)bl, 255);
}

// Brillo de la luz segun el efecto elegido (el color no cambia).
static float SkLevel(float t)
{
    float lv = (g_lightFx == 2) ? 1.0f : LightLevel(t);
    if (!std::isfinite(lv) || lv < 0.0f) lv = 0.0f;
    if (lv > 1.0f) lv = 1.0f;
    return lv;
}

// Dibuja la luz de color (con mezcla suave de un color al siguiente).
static void SkLight(int firstTex, int a, int b, float f, float lv)
{
    SkDrawTex(firstTex + a, g_panel, (uint8_t)(lv * 255.0f));
    if (f > 0.003f)
        SkDrawTex(firstTex + b, g_panel, (uint8_t)(f * lv * 255.0f));
}

// ---------------- ESTILO 6: TACTIL CON FONDOS ANIMADOS ----------------
// Una capa de fondo: flota, respira y se acerca un poco con el bajo.
static void SkBgLayer(int idx, float t, float bass, float ph, uint8_t alpha)
{
    if (alpha == 0 || !SkTexOk(idx)) return;

    float dx = sinf(t * 0.21f + ph) * 14.0f;
    float dy = sinf(t * 0.29f + 1.0f + ph) * 8.0f;
    float zoom = 1.0f + 0.025f * (0.5f + 0.5f * sinf(t * 0.13f + ph)) + 0.02f * bass;
    float hw = 486.0f * zoom;
    float hh = 88.0f * zoom;

    SkDrawTex(idx, SB(540.0f + dx - hw, 122.0f + dy - hh,
                      540.0f + dx + hw, 122.0f + dy + hh), alpha);
}

// Marco PNG y atras el fondo, que se mezcla solo con el siguiente.
static void SkDrawTouchPng(float t, float bass, SkCar* car, CRGBA& accent)
{
    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 6, 12, 255));

    int a, b;
    float f;
    SkFadeStep(car->bf, g_skCycle, 14.0f, 4.0f, 4, a, b, f);

    SkBgLayer(1 + a, t, bass, 0.0f, 255);
    if (f > 0.003f)
        SkBgLayer(1 + b, t, bass, 2.3f, (uint8_t)(f * 255.0f));

    // Oscurece un poco para que el texto se lea (se aclara con los golpes de bajo).
    VGrad(SB(68.0f, 44.0f, 1012.0f, 200.0f),
          CRGBA(0, 0, 0, 25), CRGBA(0, 0, 0, (uint8_t)(150.0f - 60.0f * bass)));

    // Reflejo de cristal que cruza la pantalla cada tanto.
    float sw = fmodf(t * 0.10f, 1.5f) - 0.25f;
    if (sw > 0.0f && sw < 1.0f)
    {
        float cx = 68.0f + sw * 944.0f;
        for (int k = -3; k <= 3; k++)
        {
            float x0 = cx + (float)k * 12.0f;
            if (x0 < 68.0f || x0 + 12.0f > 1012.0f) continue;
            int al = 20 - abs(k) * 5;
            FillBox(SB(x0, 46.0f, x0 + 12.0f, 198.0f), CRGBA(255, 255, 255, (uint8_t)al));
        }
    }

    // Marco (tapa lo que se salio de la pantalla).
    SkDrawTex(0, g_panel, 255);

    static const uint8_t acc[4][3] = {
        {120, 200, 255}, {195, 150, 255}, {110, 240, 200}, {255, 175, 90}
    };
    accent = CRGBA((uint8_t)(acc[a][0] + ((float)acc[b][0] - acc[a][0]) * f),
                   (uint8_t)(acc[a][1] + ((float)acc[b][1] - acc[a][1]) * f),
                   (uint8_t)(acc[a][2] + ((float)acc[b][2] - acc[a][2]) * f), 255);

    SkLay L = SkLayOld(95.0f, 62.0f, 0.9f);
    L.yT = 56.0f; L.yA = 86.0f; L.yP = 112.0f;
    L.by0 = 150.0f; L.by1 = 156.0f;
    SkInfo(L, CRGBA(255, 255, 255, 255), accent, accent);

    SkButtons(true, CRGBA(0, 0, 0, 120), CRGBA(255, 255, 255, 255));
}

// ---------------- ESTILO 7: ESTEREO CON LUCES ----------------
static void SkDrawStereoPng(float t, SkCar* car, CRGBA& col)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    int a, b;
    float f;
    SkFadeStep(car->cf, g_skCycle, 9.0f, 3.0f, 4, a, b, f);
    col = SkMixCol(a, b, f);

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    // Fondo de la pantalla del estereo (toma un poco del color).
    FillBox(SB(437.0f, 74.0f, 891.0f, 174.0f),
            CRGBA((uint8_t)(3 + col.r / 16), (uint8_t)(6 + col.g / 16), (uint8_t)(10 + col.b / 16), 255));

    // Estereo apagado y encima la luz de color.
    SkDrawTex(5, g_panel, 255);
    SkLight(6, a, b, f, SkLevel(t));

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
    SkInfo(L, col, CRGBA(215, 225, 235, 255), eqc);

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
static void SkDrawRadio2(float t, SkCar* car, CRGBA& col)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    int a, b;
    float f;
    SkFadeStep(car->cf, g_skCycle, 9.0f, 3.0f, 4, a, b, f);
    col = SkMixCol(a, b, f);

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    // Aparato apagado y encima la luz de color.
    SkDrawTex(10, g_panel, 255);
    SkLight(11, a, b, f, SkLevel(t));

    // La pantalla de cristal toma un poco del color de la luz.
    FillBox(SB(345.0f, 50.0f, 1007.0f, 180.0f), CRGBA(col.r, col.g, col.b, 24));

    CRGBA eqc(col.r, col.g, col.b, 120);
    SkLay L = SkLayOld(0.0f, 0.0f, 0.0f);
    L.yT = 56.0f; L.yA = 93.0f; L.yP = 121.0f;
    L.dot = 4.0f; L.dotChars = 17;
    SkInfo(L, col, CRGBA(215, 225, 235, 255), eqc);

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

// ---------------- ESTILO 10: SONY ----------------
// Boton de encendido: el aro rojo de abajo a la derecha (centro en medidas del dibujo).
static void SkSonyPower(const CRGBA& on)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    float cx = g_panel.l + 880.0f * sx;
    float cy = g_panel.t + 232.5f * sy;
    float r = 12.0f * sx;

    CRGBA col = g_radioOn ? on : CRGBA(200, 50, 50, 255);

    // Fondo oscuro del hueco del aro.
    FillCircle(cx, cy, r * 1.2f, CRGBA(6, 6, 8, 255));

    // Aro con hueco arriba.
    for (int k = 0; k < 10; k++)
    {
        float ang = (130.0f + k * 31.0f) * 0.0174533f;
        float px = cx + cosf(ang) * r * 0.80f;
        float py = cy - sinf(ang) * r * 0.80f;
        float dr = r * 0.15f;
        if (dr < 1.4f) dr = 1.4f;
        FillCircle(px, py, dr, col);
    }

    // Barrita vertical del simbolo de encendido.
    float bw = r * 0.11f;
    if (bw < 1.1f) bw = 1.1f;
    FillBox(cx - bw, cy - r * 0.95f, cx + bw, cy - r * 0.10f, col);
}

static void SkDrawSony(float t, SkCar* car, CRGBA& col)
{
    int a, b;
    float f;
    SkFadeStep(car->cf, g_skCycle, 9.0f, 3.0f, 4, a, b, f);
    col = SkMixCol(a, b, f);

    // Tapa lo que dibuja la radio normal.
    FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 4, 6, 255));

    // Aparato apagado y encima la luz de color.
    SkDrawTex(15, g_panel, 255);
    SkLight(16, a, b, f, SkLevel(t));

    // La pantalla toma un poco del color de la luz.
    FillBox(SB(298.0f, 123.0f, 793.0f, 184.0f), CRGBA(col.r, col.g, col.b, 22));

    std::string title, artist;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
        artist = g_infoArtist;
    }
    if (title.empty()) title = "TrunkMusic";

    // Titulo grande, abajo artista y tiempo.
    SkDots(304.0f, 124.0f, 4.4f, title, col, 18);
    if (!artist.empty())
        SkDots(304.0f, 157.0f, 3.0f, artist, CRGBA(215, 225, 235, 255), 13);

    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    int ps = (int)posS, ls = (int)lenS;
    char tb[24];
    if (ls > 0) snprintf(tb, sizeof(tb), "%02d:%02d/%02d:%02d", ps / 60, ps % 60, ls / 60, ls % 60);
    else        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);
    SkDots(560.0f, 157.0f, 3.0f, tb, col, 11);

    // Barra de progreso.
    float prog = (lenS > 0.5f) ? posS / lenS : 0.0f;
    if (prog < 0.0f) prog = 0.0f;
    if (prog > 1.0f) prog = 1.0f;
    Box bar = SB(304.0f, 180.0f, 788.0f, 183.0f);
    FillBox(bar, CRGBA(255, 255, 255, 50));
    FillBox(bar.l, bar.t, bar.l + (bar.r - bar.l) * prog, bar.b, col);

    // Ecualizador real, arriba de la pantalla (entre EQ y el icono de bluetooth).
    for (int i = 0; i < kEqBands; i++)
    {
        float h = 4.0f + 24.0f * g_eq[i].load();
        float x0 = 480.0f + (float)i * 20.0f;
        FillBox(SB(x0, 121.0f - h, x0 + 13.0f, 121.0f), CRGBA(col.r, col.g, col.b, 200));
    }

    // Letrero EQ encendido cuando el ecualizador esta abierto.
    if (g_eqOpen)
        FillBox(SB(341.0f, 104.0f, 383.0f, 123.0f), CRGBA(col.r, col.g, col.b, 110));

    // Destello al tocar un boton.
    long long now = NowMs();
    for (int i = 0; i < BTN_COUNT; i++)
        if (g_flashBtn == i && now < g_flashUntil)
            FillBox(SB(kSonyBtn[i][0], kSonyBtn[i][1], kSonyBtn[i][2], kSonyBtn[i][3]),
                    CRGBA(col.r, col.g, col.b, 90));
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

// ---------------- TOQUE PARA CAMBIAR COLOR ----------------
static SkCar* g_skCur = nullptr;   // carro de la radio que se ve

static bool SkIn(const Box& b, float x, float y)
{
    return x >= b.l && x <= b.r && y >= b.t && y <= b.b;
}

// Un toque corto (sin arrastrar) en una zona libre de la radio = siguiente color.
static void SkOnTouch(int action, int finger, int x, int y)
{
    static int fid = -1;
    static long long t0 = 0;
    static float x0 = 0.0f, y0 = 0.0f;

    if (!g_skCur || g_skStyle == 0 || !g_radioOn || !g_inVeh.load() || !RadioVisible())
    {
        fid = -1;
        return;
    }

    float fx = (float)x, fy = (float)y;

    if (action == 2)
    {
        if (!SkIn(g_panel, fx, fy)) return;

        // Fuera de botones, EQ, encendido y la esquina de tamano.
        for (int i = 0; i < BTN_COUNT; i++)
            if (SkIn(g_btn[i], fx, fy)) return;
        if (SkIn(g_eqToggle, fx, fy) || SkIn(g_pwrBox, fx, fy)) return;

        float pw = g_panel.r - g_panel.l;
        float ph = g_panel.b - g_panel.t;
        if (fx >= g_panel.r - pw * 0.13f && fy >= g_panel.b - ph * 0.16f) return;

        fid = finger;
        t0 = NowMs();
        x0 = fx;
        y0 = fy;
        return;
    }

    if (fid != finger) return;

    if (action == 3)
    {
        float dx = fx - x0, dy = fy - y0;
        if (dx * dx + dy * dy > 14.0f * 14.0f) fid = -1;   // arrastre: no es toque
        return;
    }

    // Fin del toque.
    if (NowMs() - t0 < 350)
    {
        SkFadeKick(g_skCur->cf, 4);
        SkFadeKick(g_skCur->bf, 4);
        Log("SKINS: color cambiado con un toque.");
    }
    fid = -1;
}

// ---------------- DIBUJO ----------------
static void SkinsOnDraw()
{
    static bool s_wasIn = false;
    static void* s_lastVeh = nullptr;

    bool in = g_inVeh.load();

    // Igual que eq.h: a pie no se ve nada.
    if (!in || !RadioVisible())
    {
        s_wasIn = false;
        g_skStyle = 0;
        g_skCur = nullptr;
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
    g_skCur = car;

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

    int st = SkPickStyle((g_skFixed >= 0) ? g_skFixed : car->style);
    g_skStyle = st;

    SkStereoButtons();

    // Imagenes cargando o ausentes: se ve la radio normal de radio.h.
    if (st == 0) return;

    // Saca el texto de la radio normal ANTES de taparla (evita texto doble).
    SkFlushText();

    float t = (float)(NowMs() % 3600000LL) / 1000.0f;

    // La animacion responde al audio analizado por el reproductor, sin parlantes externos.
    float bass = g_visualBass.load(std::memory_order_relaxed);
    if (!std::isfinite(bass) || bass < 0.0f) bass = 0.0f;
    if (bass > 1.0f) bass = 1.0f;

    // Radio apagada: el aparato se ve sin luz y solo el boton de encendido.
    if (!g_radioOn)
    {
        FillBox(SB(3.0f, 3.0f, 1077.0f, 277.0f), CRGBA(4, 5, 8, 255));
        SkDrawTex(st == 6 ? 0 : (st == 7 ? 5 : (st == 10 ? 15 : 10)), g_panel, 255);
        if (st == 10) SkSonyPower(CRGBA(255, 255, 255, 255));
        else DrawPowerButton();
        return;
    }

    CRGBA ac(120, 200, 255, 255);

    if (st == 6)      SkDrawTouchPng(t, bass, car, ac);
    else if (st == 7) SkDrawStereoPng(t, car, ac);
    else if (st == 10) SkDrawSony(t, car, ac);
    else              SkDrawRadio2(t, car, ac);

    if (st == 10)
    {
        SkSonyPower(ac);
        SkResizeMark();
    }
    else
        SkExtras(ac);
    SkVolume(ac);
}

static void SkinsInstall()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicEstilos.cfg", kBaseDir);

    int v = 9, cy = 1;
    FILE* f = fopen(path, "r");
    if (f)
    {
        int n = fscanf(f, "%d %d", &v, &cy);
        if (n < 1) v = 9;
        if (n < 2) cy = 1;
        fclose(f);
    }
    else
    {
        f = fopen(path, "w");
        if (f)
        {
            fprintf(f, "9 1\n# Primer numero: 9 = al azar por carro. Fijo: 6 tactil, 7 estereo con luces, 8 estereo 2, 10 Sony\n"
                       "# Segundo numero: 1 = colores y fondos cambian solos (y con toque), 0 = solo con toque\n");
            fclose(f);
        }
    }

    g_skFixed = (v == 6 || v == 7 || v == 8 || v == 10) ? v : -1;
    g_skCycle = (cy != 0);
    Log("SKINS: modo = " + std::string(g_skFixed >= 0 ? "fijo " + std::to_string(g_skFixed) : "al azar por carro") +
        std::string(g_skCycle ? ", colores animados" : ", colores fijos"));

    g_btnHook = SkStereoButtons;
    Events::drawHudEvent += SkinsOnDraw;
    Events::touchScreenEvent += SkOnTouch;   // va DESPUES de EqInstall
}
