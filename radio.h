#pragma once

#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/gta_base/Rect.h>
#include <aml-psdk/gta_base/RGBA.h>
#include <aml-psdk/game_sa/engine/Font.h>

#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>

// ===================== PNG MINIMO (sin librerias) =====================
struct InfState
{
    const uint8_t* in;
    size_t inLen, inPos;
    uint32_t bitbuf;
    int bitcnt;
    uint8_t* out;
    size_t outCap, outPos;
    bool err;
};

struct Huff
{
    short count[16];
    short symbol[288];
};

static int InfBits(InfState& s, int need)
{
    long val = (long)s.bitbuf;
    while (s.bitcnt < need)
    {
        if (s.inPos >= s.inLen) { s.err = true; return 0; }
        val |= (long)s.in[s.inPos++] << s.bitcnt;
        s.bitcnt += 8;
    }
    s.bitbuf = (uint32_t)(val >> need);
    s.bitcnt -= need;
    return (int)(val & ((1L << need) - 1));
}

static int InfDecode(InfState& s, const Huff& h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++)
    {
        code |= InfBits(s, 1);
        if (s.err) return -1;
        int count = h.count[len];
        if (code - count < first)
            return h.symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static int InfConstruct(Huff& h, const short* length, int n)
{
    for (int l = 0; l <= 15; l++) h.count[l] = 0;
    for (int i = 0; i < n; i++) h.count[length[i]]++;
    if (h.count[0] == n) return 0;

    int left = 1;
    for (int l = 1; l <= 15; l++)
    {
        left <<= 1;
        left -= h.count[l];
        if (left < 0) return left;
    }

    short offs[16];
    offs[1] = 0;
    for (int l = 1; l < 15; l++) offs[l + 1] = offs[l] + h.count[l];
    for (int i = 0; i < n; i++)
        if (length[i] != 0) h.symbol[offs[length[i]]++] = (short)i;
    return left;
}

static int InfCodes(InfState& s, const Huff& lc, const Huff& dc)
{
    static const short lens[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const short lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const short dists[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const short dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

    for (;;)
    {
        int sym = InfDecode(s, lc);
        if (sym < 0) return -1;

        if (sym < 256)
        {
            if (s.outPos >= s.outCap) return -1;
            s.out[s.outPos++] = (uint8_t)sym;
        }
        else if (sym == 256)
            return 0;
        else
        {
            sym -= 257;
            if (sym >= 29) return -1;

            int len = lens[sym] + InfBits(s, lext[sym]);
            int ds = InfDecode(s, dc);
            if (ds < 0 || ds >= 30) return -1;

            size_t dist = (size_t)(dists[ds] + InfBits(s, dext[ds]));
            if (s.err || dist > s.outPos || s.outPos + (size_t)len > s.outCap)
                return -1;

            while (len--)
            {
                s.out[s.outPos] = s.out[s.outPos - dist];
                s.outPos++;
            }
        }
    }
}

static int InfDynamic(InfState& s)
{
    static const short order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};

    int nlen = InfBits(s, 5) + 257;
    int ndist = InfBits(s, 5) + 1;
    int ncode = InfBits(s, 4) + 4;
    if (s.err || nlen > 286 || ndist > 30) return -1;

    short lengths[320];
    int idx;
    for (idx = 0; idx < ncode; idx++) lengths[order[idx]] = (short)InfBits(s, 3);
    for (; idx < 19; idx++) lengths[order[idx]] = 0;

    Huff lencode;
    if (InfConstruct(lencode, lengths, 19) != 0) return -1;

    idx = 0;
    while (idx < nlen + ndist)
    {
        int sym = InfDecode(s, lencode);
        if (sym < 0) return -1;

        if (sym < 16)
            lengths[idx++] = (short)sym;
        else
        {
            int len = 0, rep;
            if (sym == 16)
            {
                if (idx == 0) return -1;
                len = lengths[idx - 1];
                rep = 3 + InfBits(s, 2);
            }
            else if (sym == 17)
                rep = 3 + InfBits(s, 3);
            else
                rep = 11 + InfBits(s, 7);

            if (idx + rep > nlen + ndist) return -1;
            while (rep--) lengths[idx++] = (short)len;
        }
    }

    if (s.err || lengths[256] == 0) return -1;

    Huff lc, dc;
    int e = InfConstruct(lc, lengths, nlen);
    if (e < 0 || (e > 0 && nlen - lc.count[0] != 1)) return -1;
    e = InfConstruct(dc, lengths + nlen, ndist);
    if (e < 0 || (e > 0 && ndist - dc.count[0] != 1)) return -1;

    return InfCodes(s, lc, dc);
}

static int Inflate(InfState& s)
{
    static Huff fl, fd;
    static bool fixedInit = false;

    if (!fixedInit)
    {
        short l[320];
        int i;
        for (i = 0; i < 144; i++) l[i] = 8;
        for (; i < 256; i++) l[i] = 9;
        for (; i < 280; i++) l[i] = 7;
        for (; i < 288; i++) l[i] = 8;
        InfConstruct(fl, l, 288);
        for (i = 0; i < 30; i++) l[i] = 5;
        InfConstruct(fd, l, 30);
        fixedInit = true;
    }

    s.bitbuf = 0;
    s.bitcnt = 0;
    s.err = false;
    s.outPos = 0;

    int last;
    do
    {
        last = InfBits(s, 1);
        int type = InfBits(s, 2);
        if (s.err) return -1;

        int r;
        if (type == 0)
        {
            s.bitbuf = 0;
            s.bitcnt = 0;
            if (s.inPos + 4 > s.inLen) return -1;
            unsigned len = s.in[s.inPos] | (s.in[s.inPos + 1] << 8);
            unsigned nlen = s.in[s.inPos + 2] | (s.in[s.inPos + 3] << 8);
            s.inPos += 4;
            if (len != (~nlen & 0xFFFF)) return -1;
            if (s.inPos + len > s.inLen || s.outPos + len > s.outCap) return -1;
            memcpy(s.out + s.outPos, s.in + s.inPos, len);
            s.inPos += len;
            s.outPos += len;
            r = 0;
        }
        else if (type == 1)
            r = InfCodes(s, fl, fd);
        else if (type == 2)
            r = InfDynamic(s);
        else
            return -1;

        if (r != 0) return -1;
    } while (!last);

    return 0;
}

static uint32_t Be32(const uint8_t* p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

// Lee un PNG de 8 bits (RGB o RGBA, sin entrelazado) y lo devuelve como RGBA.
static bool LoadPngRGBA(const char* path, std::vector<uint8_t>& out, int& W, int& H)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    std::vector<uint8_t> file;
    fseek(f, 0, SEEK_END);
    long fsz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsz < 33) { fclose(f); return false; }
    file.resize((size_t)fsz);
    size_t rd = fread(file.data(), 1, (size_t)fsz, f);
    fclose(f);
    if (rd != (size_t)fsz) return false;

    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (memcmp(file.data(), sig, 8) != 0) return false;

    size_t p = 8;
    W = H = 0;
    int bd = 0, ct = 0, il = 0;
    std::vector<uint8_t> idat;

    while (p + 12 <= file.size())
    {
        uint32_t len = Be32(&file[p]);
        const uint8_t* type = &file[p + 4];
        if (p + 12 + (size_t)len > file.size()) break;
        const uint8_t* d = &file[p + 8];

        if (!memcmp(type, "IHDR", 4) && len >= 13)
        {
            W = (int)Be32(d);
            H = (int)Be32(d + 4);
            bd = d[8];
            ct = d[9];
            il = d[12];
        }
        else if (!memcmp(type, "IDAT", 4))
            idat.insert(idat.end(), d, d + len);
        else if (!memcmp(type, "IEND", 4))
            break;

        p += 12 + (size_t)len;
    }

    if (W <= 0 || H <= 0 || W > 8192 || H > 8192 ||
        bd != 8 || il != 0 || (ct != 6 && ct != 2) || idat.size() < 3)
        return false;

    int bpp = (ct == 6) ? 4 : 3;
    size_t stride = (size_t)W * bpp;
    size_t rawSize = (stride + 1) * (size_t)H;
    std::vector<uint8_t> raw(rawSize);

    InfState s;
    memset(&s, 0, sizeof(s));
    s.in = idat.data() + 2; // salta la cabecera zlib
    s.inLen = idat.size() - 2;
    s.out = raw.data();
    s.outCap = rawSize;

    if (Inflate(s) != 0 || s.outPos != rawSize) return false;

    out.assign((size_t)W * H * 4, 255);
    std::vector<uint8_t> prev(stride, 0), cur(stride, 0);

    for (int y = 0; y < H; y++)
    {
        int ft = raw[(size_t)y * (stride + 1)];
        const uint8_t* src = &raw[(size_t)y * (stride + 1) + 1];

        for (size_t i = 0; i < stride; i++)
        {
            int a = (i >= (size_t)bpp) ? cur[i - bpp] : 0;
            int b = prev[i];
            int c = (i >= (size_t)bpp) ? prev[i - bpp] : 0;
            int x = src[i];
            int v;

            switch (ft)
            {
                case 0: v = x; break;
                case 1: v = x + a; break;
                case 2: v = x + b; break;
                case 3: v = x + ((a + b) >> 1); break;
                case 4:
                {
                    int pp = a + b - c;
                    int pa = abs(pp - a), pb = abs(pp - b), pc = abs(pp - c);
                    int pr = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
                    v = x + pr;
                    break;
                }
                default: return false;
            }
            cur[i] = (uint8_t)v;
        }

        uint8_t* dst = &out[(size_t)y * W * 4];
        for (int x = 0; x < W; x++)
        {
            dst[x * 4 + 0] = cur[x * bpp + 0];
            dst[x * 4 + 1] = cur[x * bpp + 1];
            dst[x * 4 + 2] = cur[x * bpp + 2];
            dst[x * 4 + 3] = (bpp == 4) ? cur[x * 4 + 3] : 255;
        }

        prev = cur;
    }

    return true;
}

// Reduce/ajusta la imagen a un tamano exacto (potencia de 2) con interpolacion bilineal.
static void ResizeRGBA(const std::vector<uint8_t>& src, int sw, int sh,
                       std::vector<uint8_t>& dst, int dw, int dh)
{
    dst.assign((size_t)dw * dh * 4, 0);

    for (int y = 0; y < dh; y++)
    {
        float fy = ((float)y + 0.5f) * sh / dh - 0.5f;
        int y0 = (int)floorf(fy);
        float ty = fy - y0;
        int y1 = y0 + 1;
        if (y0 < 0) y0 = 0;
        if (y1 < 0) y1 = 0;
        if (y0 > sh - 1) y0 = sh - 1;
        if (y1 > sh - 1) y1 = sh - 1;

        for (int x = 0; x < dw; x++)
        {
            float fx = ((float)x + 0.5f) * sw / dw - 0.5f;
            int x0 = (int)floorf(fx);
            float tx = fx - x0;
            int x1 = x0 + 1;
            if (x0 < 0) x0 = 0;
            if (x1 < 0) x1 = 0;
            if (x0 > sw - 1) x0 = sw - 1;
            if (x1 > sw - 1) x1 = sw - 1;

            for (int c = 0; c < 4; c++)
            {
                float p00 = src[((size_t)y0 * sw + x0) * 4 + c];
                float p10 = src[((size_t)y0 * sw + x1) * 4 + c];
                float p01 = src[((size_t)y1 * sw + x0) * 4 + c];
                float p11 = src[((size_t)y1 * sw + x1) * 4 + c];
                float v = (p00 * (1 - tx) + p10 * tx) * (1 - ty) +
                          (p01 * (1 - tx) + p11 * tx) * ty;
                dst[((size_t)y * dw + x) * 4 + c] = (uint8_t)(v + 0.5f);
            }
        }
    }
}
// =====================================================================

// ===================== SKIN (imagen de la radio) =====================
// Copia tu PNG en la carpeta del juego con este nombre:
//   <kBaseDir>/TrunkMusicSkin.png
// Si no existe o falla, la radio se dibuja con formas simples.
static CSprite2d g_skin;
static bool g_skinTried = false;
static bool g_skinOk = false;

static const float kSkinW = 1080.0f; // tamano original de tu PNG
static const float kSkinH = 280.0f;

static void* FindGameSym(const char* mangled, const char* plain)
{
    static void* h = nullptr;

    if (!h)
    {
        h = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
        if (!h) h = dlopen("libGTASA.so", RTLD_NOW);
    }

    if (!h) return nullptr;

    void* p = dlsym(h, mangled);
    if (!p) p = dlsym(h, plain);
    return p;
}

static void TryLoadSkin()
{
    g_skinTried = true;

    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSkin.png", kBaseDir);

    std::vector<uint8_t> px, rs;
    int w = 0, h = 0;

    if (!LoadPngRGBA(path, px, w, h))
    {
        Log("SKIN: imagen legacy opcional ausente; se usa el diseno integrado o los estilos PNG.");
        return;
    }

    char b[100];
    snprintf(b, sizeof(b), "SKIN: PNG leido %d x %d", w, h);
    Log(b);

    // Textura de 1024 x 256 (potencias de 2: lo mas seguro para el motor).
    ResizeRGBA(px, w, h, rs, 1024, 256);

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
        snprintf(b, sizeof(b), "SKIN: faltan funciones del juego (c=%d l=%d u=%d t=%d)",
                 rc ? 1 : 0, rl ? 1 : 0, ru ? 1 : 0, rt ? 1 : 0);
        Log(b);
        return;
    }

    void* ras = rc(1024, 256, 32, 0x04 | 0x0500); // textura 8888
    if (!ras)
    {
        Log("SKIN: RwRasterCreate fallo.");
        return;
    }

    // Camino 1 (mas seguro): pasar por una RwImage y dejar que el motor
    // convierta los pixeles al formato interno de la textura.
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
        void* img = ic(1024, 256, 32);

        if (img && ia(img))
        {
            uint8_t* ib = (uint8_t*)img;
            int iw = *(int*)(ib + 4);
            int ih = *(int*)(ib + 8);
            int idp = *(int*)(ib + 12);
            int ist = *(int*)(ib + 16);
            uint8_t* ipx = *(uint8_t**)(ib + 24);

            snprintf(b, sizeof(b), "SKIN: RwImage %d x %d prof=%d stride=%d",
                     iw, ih, idp, ist);
            Log(b);

            if (iw == 1024 && ih == 256 && idp == 32 && ist >= 4096 && ipx)
            {
                for (int y = 0; y < 256; y++)
                    memcpy(ipx + (size_t)y * ist, rs.data() + (size_t)y * 4096, 4096);

                if (rsf(ras, img))
                {
                    filled = true;
                    Log("SKIN: pixeles cargados por RwImage.");
                }
            }

            idy(img);
        }
    }

    // Camino 2 (respaldo): escribir directo en el raster.
    if (!filled)
    {
        unsigned char* dst = rl(ras, 0, 0x02); // bloqueo de escritura
        if (!dst)
        {
            Log("SKIN: RwRasterLock fallo.");
            return;
        }

        memcpy(dst, rs.data(), rs.size());
        ru(ras);
        Log("SKIN: pixeles cargados por RwRasterLock.");
    }

    void* tex = rt(ras);
    if (!tex)
    {
        Log("SKIN: RwTextureCreate fallo.");
        return;
    }

    g_skin.m_pTexture = reinterpret_cast<decltype(g_skin.m_pTexture)>(tex);
    g_skinOk = true;
    Log("SKIN: textura creada correctamente.");
}
// =====================================================================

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
static Box g_volBar; // ahora es la barra de progreso de la cancion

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

// Convierte coordenadas de tu PNG (1080 x 280) a pantalla.
static Box SB(float x0, float y0, float x1, float y1)
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    return { g_panel.l + x0 * sx, g_panel.t + y0 * sy,
             g_panel.l + x1 * sx, g_panel.t + y1 * sy };
}

static void Layout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;

    if (W <= 0.0f || H <= 0.0f)
        return;

    float pw = W * 0.28f * g_panelScale;
    float ph = pw * (kSkinH / kSkinW); // misma proporcion que tu PNG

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

    g_panel = { g_panelX, g_panelY, g_panelX + pw, g_panelY + ph };

    // Los 5 botones fisicos de abajo de tu radio.
    static const float cx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };
    static const float hw[BTN_COUNT] = { 58.0f, 46.0f, 46.0f, 46.0f, 46.0f };

    for (int i = 0; i < BTN_COUNT; i++)
        g_btn[i] = SB(cx[i] - hw[i], 205.0f, cx[i] + hw[i], 258.0f);

    // Barra de progreso dentro de la pantalla.
    g_volBar = SB(380.0f, 148.0f, 945.0f, 154.0f);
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
static const float kTitleScale = 0.40f;
static const float kSmallScale = 0.30f;
static const int kTitleMaxChars = 20;
static const int kArtistMaxChars = 26;

// CFont::SetColor del PSDK se cuelga en este juego (el color se pasa distinto).
// Se llama directo a la funcion del juego, pasando el color por puntero.
typedef void (*FnSetColor)(const CRGBA*);
static FnSetColor g_setColor = nullptr;
static bool g_setColorTried = false;

static void DrawText(float x, float y, float sx, float sy,
                     const CRGBA& c, const char* s)
{
    if (!g_setColorTried)
    {
        g_setColorTried = true;
        g_setColor = (FnSetColor)FindGameSym("_ZN5CFont8SetColorE5CRGBA",
                                             "CFont_SetColor");
        Log(g_setColor ? "TEXTO: SetColor encontrado."
                       : "TEXTO: no se encontro SetColor (texto sin color propio).");
    }

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetWrapx(100000.0f);
    CFont::SetOrientation(1); // alineado a la izquierda
    CFont::SetFontStyle(1);
    CFont::SetScale(sx, sy);

    if (g_setColor)
    {
        CRGBA tmp = c;
        g_setColor(&tmp);
    }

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

    // La textura se crea una sola vez, en el hilo de dibujo.
    if (!g_skinTried)
        TryLoadSkin();

    Layout();

    long long now = NowMs();

    float sx = (g_panel.r - g_panel.l) / kSkinW;
    float sy = (g_panel.b - g_panel.t) / kSkinH;

    CRGBA accent(40, 150, 255, 255);
    CRGBA white(255, 255, 255, 255);

    // ---------- Carcasa ----------
    if (g_skinOk)
    {
        CRect rc(g_panel.l, g_panel.t, g_panel.r, g_panel.b);
        g_skin.Draw(rc, white);
    }
    else
    {
        // Respaldo si no hay skin: formas simples en las mismas posiciones.
        FillBox(g_panel, CRGBA(25, 70, 130, 255));
        Box inner = { g_panel.l + 2.0f, g_panel.t + 2.0f,
                      g_panel.r - 2.0f, g_panel.b - 2.0f };
        VGrad(inner, CRGBA(28, 34, 48, 245), CRGBA(8, 10, 18, 245));
        FillCircle(g_panel.l + 210.0f * sx, g_panel.t + 142.0f * sy,
                   72.0f * sx, CRGBA(20, 80, 160, 255));
        FillCircle(g_panel.l + 210.0f * sx, g_panel.t + 142.0f * sy,
                   60.0f * sx, CRGBA(150, 155, 165, 255));
        FillBox(SB(337.0f, 42.0f, 1015.0f, 188.0f), CRGBA(4, 10, 22, 255));
    }

    // ---------- Perilla: marca el volumen ----------
    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    float kx = g_panel.l + 210.0f * sx;
    float ky = g_panel.t + 142.0f * sy;
    float ang = 3.927f - frac * 4.712f; // de 225 a -45 grados
    FillCircle(kx + cosf(ang) * 66.0f * sx,
               ky - sinf(ang) * 66.0f * sy,
               4.5f * sx, CRGBA(170, 220, 255, 255));

    // ---------- Botones: destello e iconos ----------
    static const float bcx[BTN_COUNT] = { 331.0f, 432.0f, 531.0f, 628.0f, 726.0f };

    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool fl = (g_flashBtn == i && now < g_flashUntil);

        if (fl)
            FillBox(g_btn[i], CRGBA(40, 150, 255, 110));

        Box ib = SB(bcx[i] - 22.0f, 203.0f, bcx[i] + 22.0f, 243.0f);
        DrawIcon(i, ib, fl ? white : CRGBA(120, 190, 255, 255));
    }

    // ---------- Barra de progreso ----------
    float posS = g_posSec.load();
    float lenS = g_lenSec.load();
    float prog = (lenS > 0.5f) ? posS / lenS : 0.0f;
    if (prog < 0.0f) prog = 0.0f;
    if (prog > 1.0f) prog = 1.0f;

    FillBox(g_volBar, CRGBA(25, 45, 80, 255));
    FillBox(g_volBar.l, g_volBar.t,
            g_volBar.l + (g_volBar.r - g_volBar.l) * prog,
            g_volBar.b, accent);

    // ---------- Texto: titulo, artista y tiempo ----------
    std::string title, artist;
    {
        std::lock_guard<std::mutex> il(g_infoMtx);
        title = g_infoTitle;
        artist = g_infoArtist;
    }

    if (title.empty())
        title = "TrunkMusic";

    float unit = ((float)RsGlobal.maximumHeight / 448.0f) * g_panelScale;
    float tx = g_panel.l + 380.0f * sx;

    DrawText(tx, g_panel.t + 60.0f * sy, kTitleScale * unit * 0.62f,
             kTitleScale * unit, white, Cut(title, kTitleMaxChars).c_str());

    if (!artist.empty())
        DrawText(tx, g_panel.t + 90.0f * sy, kSmallScale * unit * 0.62f,
                 kSmallScale * unit, CRGBA(150, 190, 255, 255),
                 Cut(artist, kArtistMaxChars).c_str());

    char tb[48];
    int ps = (int)posS, ls = (int)lenS;
    if (ls > 0)
        snprintf(tb, sizeof(tb), "%02d:%02d / %02d:%02d",
                 ps / 60, ps % 60, ls / 60, ls % 60);
    else
        snprintf(tb, sizeof(tb), "%02d:%02d", ps / 60, ps % 60);

    DrawText(tx, g_panel.t + 114.0f * sy, kSmallScale * unit * 0.62f,
             kSmallScale * unit, accent, tb);

    // ---------- Ecualizador real (derecha de la pantalla) ----------
    for (int i = 0; i < kEqBands; i++)
    {
        float h = 6.0f + 64.0f * g_eq[i].load();
        float x0 = 800.0f + i * 12.0f;
        FillBox(SB(x0, 140.0f - h, x0 + 8.0f, 140.0f), accent);
    }

    // ---------- Marca de redimensionar ----------
    for (int i = 0; i < 3; i++)
    {
        float off = 4.0f + i * 3.5f;
        FillBox(g_panel.r - off - 3.0f, g_panel.b - 3.0f,
                g_panel.r - 3.0f, g_panel.b - off - 3.0f,
                CRGBA(120, 160, 210, 150));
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
