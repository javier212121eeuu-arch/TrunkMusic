// speaker.h - Parlante: marco fijo + cono que vibra con el bajo de TrunkMusic.
// Se incluye en main.cpp DESPUES de radio.h (usa FindGameSym, Log, g_eq, g_mtx, Track...).
// Ajustes en TrunkMusicSpeaker.cfg (carpeta del juego), sin recompilar.
#pragma once

#include <cmath>
#include <cstdint>

// ---------------- AJUSTES FIJOS ----------------
static const int   kSpkModel     = 2006;  // marco (cr_safe_dial)
static const int   kSpkConeModel = 2007;  // CONO: cambia por el ID de tu modelo del cono
static const float kSpkBassMin   = 0.25f; // abajo de este nivel de bajo no vibra
static const int   kSpkBands     = 3;     // bandas de g_eq usadas como "bajo"
static const float kSpkReAdd     = 6.0f;  // metros que se mueve antes de re-registrarlo
// -----------------------------------------------

// Valores ajustables (se leen de TrunkMusicSpeaker.cfg)
static float g_cfgSide  = 0.0f;   // lado: + derecha, - izquierda (metros)
static float g_cfgBack  = 1.8f;   // atras: metros detras del centro del carro
static float g_cfgUp    = 0.60f;  // altura: metros hacia arriba
static float g_cfgSize  = 1.0f;   // tamano: 1.0 = normal
static float g_cfgPush  = 0.03f;  // empuje: metros que se mueve el cono con el bajo
static float g_cfgAxis  = 1.0f;   // eje del empuje: 0 = lado, 1 = adelante, 2 = arriba
static int   g_cfgTimer = 0;

typedef void  (*FnSpkReq)(int, int);
typedef void  (*FnSpkLoad)(bool);
typedef void* (*FnSpkCreate)(int, bool);
typedef void  (*FnSpkAdd)(void*);
typedef void  (*FnSpkRW)(void*);

static FnSpkReq    s_spkReq = nullptr;
static FnSpkLoad   s_spkLoad = nullptr;
static FnSpkCreate s_spkCreate = nullptr;
static FnSpkAdd    s_spkAdd = nullptr;
static FnSpkAdd    s_spkRemove = nullptr;
static FnSpkRW     s_spkRWMat = nullptr;
static FnSpkRW     s_spkRWFrame = nullptr;
static FnSpkRW     s_spkCreateRw = nullptr;

// Una pieza del parlante (marco o cono).
struct SpkPart
{
    void* obj = nullptr;
    const char* name = "";
    bool inWorld = false;
    bool rwOk = false;
    int rwWait = 0;
    int rwTries = 0;
    float ax = 0.0f, ay = 0.0f, az = 0.0f;
    int reAddCnt = 0;
};

static SpkPart g_spkFrame;   // marco (quieto)
static SpkPart g_spkCone;    // cono (vibra)

static bool   g_spkTried = false;
static bool   g_spkNoMat = false;
static float  g_spkBass = 0.0f;
static float  g_spkPeak = 0.0f;
static int    g_spkLogCnt = 0;

// ---------------- ARCHIVO DE AJUSTES ----------------
static void SpkWriteDefaultCfg(const char* path)
{
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "lado=%.2f\n", g_cfgSide);
    fprintf(f, "atras=%.2f\n", g_cfgBack);
    fprintf(f, "altura=%.2f\n", g_cfgUp);
    fprintf(f, "tamano=%.2f\n", g_cfgSize);
    fprintf(f, "empuje=%.3f\n", g_cfgPush);
    fprintf(f, "eje=%.0f\n", g_cfgAxis);
    fclose(f);
}

static void SpkLoadCfg()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSpeaker.cfg", kBaseDir);

    FILE* f = fopen(path, "r");
    if (!f)
    {
        SpkWriteDefaultCfg(path);
        return;
    }

    char key[48];
    float v;
    while (fscanf(f, " %47[^=\n]=%f", key, &v) == 2)
    {
        if (!std::isfinite(v)) continue;
        if      (!strcmp(key, "lado"))   g_cfgSide = v;
        else if (!strcmp(key, "atras"))  g_cfgBack = v;
        else if (!strcmp(key, "altura")) g_cfgUp = v;
        else if (!strcmp(key, "tamano")) g_cfgSize = v;
        else if (!strcmp(key, "empuje")) g_cfgPush = v;
        else if (!strcmp(key, "eje"))    g_cfgAxis = v;
    }
    fclose(f);

    if (g_cfgSize < 0.1f) g_cfgSize = 0.1f;
    if (g_cfgSize > 5.0f) g_cfgSize = 5.0f;
    if (g_cfgPush < -1.0f) g_cfgPush = -1.0f;
    if (g_cfgPush > 1.0f) g_cfgPush = 1.0f;
    if (g_cfgAxis < 0.5f) g_cfgAxis = 0.0f;
    else if (g_cfgAxis < 1.5f) g_cfgAxis = 1.0f;
    else g_cfgAxis = 2.0f;
}

// CPlaceable: vtable (puntero) + CSimpleTransform (16 bytes) + CMatrix* .
static float* SpkMat(void* e)
{
    return *(float**)((char*)e + sizeof(void*) + 16);
}

// m_pRwObject va justo despues del puntero a la matriz.
static void* SpkRwObj(void* e)
{
    return *(void**)((char*)e + 2 * sizeof(void*) + 16);
}

static bool g_spkFrameLogged = false;

// Copia la matriz del objeto directo al "frame" del modelo 3D.
static void SpkWriteFrame(void* e)
{
    float* m = SpkMat(e);
    char* obj = (char*)SpkRwObj(e);
    if (!m || !obj) return;

    char* frame = *(char**)(obj + 8);
    if (!frame || (uintptr_t)frame < 0x10000) return;

    static const int idx[12] = {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14};
    for (int i = 0; i < 12; i++)
        if (!std::isfinite(m[idx[i]])) return;

    float* rm = (float*)(frame + 32);
    for (int i = 0; i < 12; i++) rm[idx[i]] = m[idx[i]];

    uint32_t* fl = (uint32_t*)(rm + 3);
    *fl = (*fl & ~0x20003u) | 0x2u;

    if (!g_spkFrameLogged)
    {
        g_spkFrameLogged = true;
        char b[120];
        snprintf(b, sizeof(b), "SPK: escribiendo en frame %p (obj %p)", (void*)frame, (void*)obj);
        Log(b);
    }
}

static void SpkUpdate(void* e)
{
    if (!SpkRwObj(e)) return;
    if (s_spkRWMat) s_spkRWMat(e);
    else SpkWriteFrame(e);
    if (s_spkRWFrame) s_spkRWFrame(e);
}

// Registra la pieza en el mundo YA en su posicion final y la re-registra si se aleja.
static void SpkSyncWorld(SpkPart& p, float x, float y, float z)
{
    if (!p.obj || !s_spkAdd) return;

    if (!p.inWorld)
    {
        s_spkAdd(p.obj);
        p.inWorld = true;
        p.ax = x; p.ay = y; p.az = z;

        char b[120];
        snprintf(b, sizeof(b), "SPK: %s registrado en el mundo en %.1f,%.1f,%.1f", p.name, x, y, z);
        Log(b);
        return;
    }

    float dx = x - p.ax, dy = y - p.ay, dz = z - p.az;
    if (dx * dx + dy * dy + dz * dz < kSpkReAdd * kSpkReAdd) return;

    if (s_spkRemove) s_spkRemove(p.obj);
    s_spkAdd(p.obj);
    p.ax = x; p.ay = y; p.az = z;

    if (!SpkRwObj(p.obj))
    {
        p.rwOk = false;
        p.rwTries = 0;
        p.rwWait = 30;
    }

    if (++p.reAddCnt <= 3)
    {
        char b[100];
        snprintf(b, sizeof(b), "SPK: %s re-registrado (el carro se movio).", p.name);
        Log(b);
    }
}

// Si la pieza no tiene modelo 3D, pide al juego que lo cree.
static void SpkEnsureRw(SpkPart& p)
{
    if (!p.obj || p.rwOk) return;

    char b[160];

    if (SpkRwObj(p.obj))
    {
        p.rwOk = true;
        snprintf(b, sizeof(b), "SPK: %s modelo3d listo.", p.name);
        Log(b);
        return;
    }

    if (p.rwTries >= 6) return;
    if (++p.rwWait < 30) return;
    p.rwWait = 0;
    p.rwTries++;

    if (s_spkCreateRw)
    {
        s_spkCreateRw(p.obj);
        snprintf(b, sizeof(b), "SPK: %s intento %d de CreateRwObject -> modelo3d=%d",
                 p.name, p.rwTries, SpkRwObj(p.obj) ? 1 : 0);
    }
    else
    {
        snprintf(b, sizeof(b), "SPK: %s intento %d, no existe CreateRwObject.", p.name, p.rwTries);
    }
    Log(b);

    if (p.rwTries >= 6 && !SpkRwObj(p.obj))
    {
        snprintf(b, sizeof(b), "SPK: %s sin modelo 3D tras 6 intentos. Revisa que el modelo este en el juego.", p.name);
        Log(b);
    }
}

// Esconde una pieza bajo el mapa.
static void SpkHide(SpkPart& p)
{
    if (!p.obj) return;
    float* m = SpkMat(p.obj);
    if (!m) return;
    m[14] = -100.0f;
    SpkUpdate(p.obj);
}

// CMatrix: right en [0..2], adelante en [4..6], arriba en [8..10], posicion en [12..14]
static void SpeakerTick()
{
    if (g_cfgTimer-- <= 0)
    {
        g_cfgTimer = 120;
        SpkLoadCfg();
    }

    // ---- 1) Nivel de bajo ----
    void* veh = nullptr;
    float target = 0.0f;
    float raw = 0.0f;

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        Track* a = g_active ? g_active : g_lastActive;

        if (a && !a->dead && a->veh)
        {
            veh = a->veh;

            if (!a->paused && !g_gamePaused.load())
            {
                float s = 0.0f;
                for (int i = 0; i < kSpkBands; i++)
                    s += g_eq[i].load();
                raw = s / (float)kSpkBands;
                target = raw;
            }
        }
    }

    if (!std::isfinite(raw)) { raw = 0.0f; target = 0.0f; }
    if (!std::isfinite(g_spkBass)) g_spkBass = 0.0f;

    if (raw > g_spkPeak) g_spkPeak = raw;

    target = (target - kSpkBassMin) / (1.0f - kSpkBassMin);
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;

    // Sube rapido, baja lento: se siente el golpe del bajo.
    g_spkBass += (target > g_spkBass ? 0.6f : 0.15f) * (target - g_spkBass);

    // ---- 2) Crear marco y cono una sola vez ----
    if (!g_spkFrame.obj && veh && !g_spkTried)
    {
        g_spkTried = true;
        g_spkFrame.name = "marco";
        g_spkCone.name = "cono";

        s_spkReq     = (FnSpkReq)FindGameSym("_ZN10CStreaming12RequestModelEii", "CStreaming_RequestModel");
        s_spkLoad    = (FnSpkLoad)FindGameSym("_ZN10CStreaming22LoadAllRequestedModelsEb", "CStreaming_LoadAllRequestedModels");
        s_spkCreate  = (FnSpkCreate)FindGameSym("_ZN7CObject6CreateEib", "CObject_Create");
        s_spkAdd     = (FnSpkAdd)FindGameSym("_ZN6CWorld3AddEP7CEntity", "CWorld_Add");
        s_spkRemove  = (FnSpkAdd)FindGameSym("_ZN6CWorld6RemoveEP7CEntity", "CWorld_Remove");

        s_spkRWMat = (FnSpkRW)FindGameSym("_ZN7CEntity8UpdateRWEv", "CEntity_UpdateRW");
        if (!s_spkRWMat)
            s_spkRWMat = (FnSpkRW)FindGameSym("_ZN7CEntity14UpdateRwMatrixEv", "CEntity_UpdateRwMatrix");

        s_spkRWFrame  = (FnSpkRW)FindGameSym("_ZN7CEntity13UpdateRwFrameEv", "CEntity_UpdateRwFrame");
        s_spkCreateRw = (FnSpkRW)FindGameSym("_ZN7CEntity14CreateRwObjectEv", "CEntity_CreateRwObject");

        char b[220];
        snprintf(b, sizeof(b), "SPK: simbolos req=%d load=%d create=%d add=%d remove=%d rwmat=%d rwframe=%d createrw=%d",
                 s_spkReq ? 1 : 0, s_spkLoad ? 1 : 0, s_spkCreate ? 1 : 0,
                 s_spkAdd ? 1 : 0, s_spkRemove ? 1 : 0, s_spkRWMat ? 1 : 0,
                 s_spkRWFrame ? 1 : 0, s_spkCreateRw ? 1 : 0);
        Log(b);

        if (!s_spkReq || !s_spkLoad || !s_spkCreate || !s_spkAdd)
        {
            Log("SPK: faltan funciones del juego, no se crea el parlante.");
            return;
        }

        s_spkReq(kSpkModel, 0x2 | 0x8);
        s_spkReq(kSpkConeModel, 0x2 | 0x8);
        s_spkLoad(false);

        g_spkFrame.obj = s_spkCreate(kSpkModel, false);
        g_spkCone.obj  = s_spkCreate(kSpkConeModel, false);

        if (!g_spkFrame.obj)
        {
            Log("SPK: CObject::Create del marco devolvio null.");
            return;
        }

        if (!g_spkCone.obj)
            Log("SPK: CObject::Create del cono devolvio null (revisa kSpkConeModel). Solo se ve el marco.");

        snprintf(b, sizeof(b), "SPK: creado. marco modelo3d=%d | cono=%d modelo3d=%d",
                 SpkRwObj(g_spkFrame.obj) ? 1 : 0,
                 g_spkCone.obj ? 1 : 0,
                 (g_spkCone.obj && SpkRwObj(g_spkCone.obj)) ? 1 : 0);
        Log(b);
    }

    if (!g_spkFrame.obj || g_spkNoMat)
        return;

    float* fm = SpkMat(g_spkFrame.obj);
    float* km = g_spkCone.obj ? SpkMat(g_spkCone.obj) : nullptr;

    if (!fm)
    {
        g_spkNoMat = true;
        Log("SPK: el marco no tiene matriz (offset a verificar).");
        return;
    }

    // ---- 3) Sin carro: esconder todo bajo el mapa ----
    float* cm = veh ? SpkMat(veh) : nullptr;

    if (!cm)
    {
        SpkHide(g_spkFrame);
        SpkHide(g_spkCone);
        return;
    }

    // ---- 4) Seguir la cajuela: marco quieto, cono con empuje ----
    float s = g_cfgSize;
    if (!std::isfinite(s) || s < 0.05f) s = 1.0f;

    float bx = cm[12] + cm[0] * g_cfgSide - cm[4] * g_cfgBack + cm[8] * g_cfgUp;
    float by = cm[13] + cm[1] * g_cfgSide - cm[5] * g_cfgBack + cm[9] * g_cfgUp;
    float bz = cm[14] + cm[2] * g_cfgSide - cm[6] * g_cfgBack + cm[10] * g_cfgUp;

    // Marco
    for (int i = 0; i < 3; i++)
    {
        fm[i]     = cm[i] * s;
        fm[4 + i] = cm[4 + i] * s;
        fm[8 + i] = cm[8 + i] * s;
    }
    fm[12] = bx; fm[13] = by; fm[14] = bz;

    SpkSyncWorld(g_spkFrame, bx, by, bz);
    SpkEnsureRw(g_spkFrame);
    SpkUpdate(g_spkFrame.obj);

    // Cono: misma orientacion y tamano, pero se desplaza con el bajo.
    if (km)
    {
        int ax = (int)g_cfgAxis;            // 0 = lado, 1 = adelante, 2 = arriba
        int o = ax * 4;
        float d = g_spkBass * g_cfgPush * s;

        for (int i = 0; i < 3; i++)
        {
            km[i]     = cm[i] * s;
            km[4 + i] = cm[4 + i] * s;
            km[8 + i] = cm[8 + i] * s;
        }

        km[12] = bx + cm[o + 0] * d;
        km[13] = by + cm[o + 1] * d;
        km[14] = bz + cm[o + 2] * d;

        SpkSyncWorld(g_spkCone, km[12], km[13], km[14]);
        SpkEnsureRw(g_spkCone);
        SpkUpdate(g_spkCone.obj);
    }

    // ---- 5) Diagnostico: una linea por segundo aprox ----
    if (++g_spkLogCnt >= 60)
    {
        g_spkLogCnt = 0;
        char b[200];
        snprintf(b, sizeof(b), "SPK: bajo=%.2f pico=%.2f vibra=%.2f marco3d=%d cono3d=%d pos=%.1f,%.1f,%.1f",
                 raw, g_spkPeak, g_spkBass,
                 SpkRwObj(g_spkFrame.obj) ? 1 : 0,
                 (g_spkCone.obj && SpkRwObj(g_spkCone.obj)) ? 1 : 0,
                 fm[12], fm[13], fm[14]);
        Log(b);
        g_spkPeak = 0.0f;
    }
}
