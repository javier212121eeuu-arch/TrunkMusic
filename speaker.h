// speaker.h - Parlante que late con el bajo de TrunkMusic.
// Se incluye en main.cpp DESPUES de radio.h (usa FindGameSym, Log, g_eq, g_mtx, Track...).
// La posicion se ajusta en TrunkMusicSpeaker.cfg (carpeta del juego), sin recompilar.
#pragma once

#include <cmath>
#include <cstdint>

// ---------------- AJUSTES FIJOS ----------------
static const int   kSpkModel   = 2006;   // cr_safe_dial (tu parlante)
static const float kSpkBassMin = 0.25f;  // abajo de este nivel de bajo no late
static const int   kSpkBands   = 3;      // bandas de g_eq usadas como "bajo"
static const float kSpkReAdd   = 6.0f;   // metros que se mueve antes de re-registrarlo en el mundo
// -----------------------------------------------

// Valores ajustables (se leen de TrunkMusicSpeaker.cfg)
static float g_cfgSide   = 0.0f;   // lado: + derecha, - izquierda (metros)
static float g_cfgBack   = 1.8f;   // atras: metros detras del centro del carro
static float g_cfgUp     = 0.60f;  // altura: metros hacia arriba
static float g_cfgSize   = 1.0f;   // tamano: 1.0 = normal, 2.0 = el doble
static float g_cfgPulse  = 0.12f;  // latido: cuanto se infla con el bajo
static int   g_cfgTimer  = 0;

typedef void  (*FnSpkReq)(int, int);
typedef void  (*FnSpkLoad)(bool);
typedef void* (*FnSpkCreate)(int, bool);
typedef void  (*FnSpkAdd)(void*);
typedef void  (*FnSpkRW)(void*);

static FnSpkReq    s_spkReq = nullptr;
static FnSpkLoad   s_spkLoad = nullptr;
static FnSpkCreate s_spkCreate = nullptr;
static FnSpkAdd    s_spkAdd = nullptr;
static FnSpkAdd    s_spkRemove = nullptr;    // saca el objeto del mundo (para re-registrarlo)
static FnSpkRW     s_spkRWMat = nullptr;     // copia la matriz al modelo 3D (opcional)
static FnSpkRW     s_spkRWFrame = nullptr;   // avisa al render que cambio
static FnSpkRW     s_spkCreateRw = nullptr;  // crea el modelo 3D del objeto

static void*  g_spk = nullptr;
static bool   g_spkTried = false;
static bool   g_spkNoMat = false;
static float  g_spkBass = 0.0f;
static float  g_spkPeak = 0.0f;
static int    g_spkLogCnt = 0;
static int    g_spkRwWait = 0;
static int    g_spkRwTries = 0;
static bool   g_spkRwOk = false;
static bool   g_spkInWorld = false;
static float  g_spkAddX = 0.0f, g_spkAddY = 0.0f, g_spkAddZ = 0.0f;
static int    g_spkReAddCnt = 0;

// ---------------- ARCHIVO DE AJUSTES ----------------
static void SpkWriteDefaultCfg(const char* path)
{
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "lado=%.2f\n", g_cfgSide);
    fprintf(f, "atras=%.2f\n", g_cfgBack);
    fprintf(f, "altura=%.2f\n", g_cfgUp);
    fprintf(f, "tamano=%.2f\n", g_cfgSize);
    fprintf(f, "latido=%.2f\n", g_cfgPulse);
    fclose(f);
}

static void SpkLoadCfg()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSpeaker.cfg", kBaseDir);

    FILE* f = fopen(path, "r");
    if (!f)
    {
        SpkWriteDefaultCfg(path);   // lo crea la primera vez para que lo edites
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
        else if (!strcmp(key, "latido")) g_cfgPulse = v;
    }
    fclose(f);

    if (g_cfgSize < 0.1f) g_cfgSize = 0.1f;
    if (g_cfgSize > 5.0f) g_cfgSize = 5.0f;
    if (g_cfgPulse < 0.0f) g_cfgPulse = 0.0f;
    if (g_cfgPulse > 1.0f) g_cfgPulse = 1.0f;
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

// Copia la matriz del objeto directo al "frame" del modelo 3D (el juego no trae UpdateRW).
// RwObject: parent (el frame) en offset 8. RwFrame: matriz "modelling" en offset 32.
static bool g_spkFrameLogged = false;

static void SpkWriteFrame(void* e)
{
    float* m = SpkMat(e);
    char* obj = (char*)SpkRwObj(e);
    if (!m || !obj) return;

    char* frame = *(char**)(obj + 8);
    if (!frame || (uintptr_t)frame < 0x10000) return;

    // Nunca escribir numeros invalidos (NaN) en el modelo: se vuelve invisible.
    static const int idx[12] = {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14};
    for (int i = 0; i < 12; i++)
        if (!std::isfinite(m[idx[i]])) return;

    float* rm = (float*)(frame + 32);
    for (int i = 0; i < 12; i++) rm[idx[i]] = m[idx[i]];

    uint32_t* fl = (uint32_t*)(rm + 3);
    *fl = (*fl & ~0x20003u) | 0x2u;   // matriz cambiada, no es identidad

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
    if (!SpkRwObj(e)) return;   // sin modelo 3D no hay nada que actualizar
    if (s_spkRWMat) s_spkRWMat(e);
    else SpkWriteFrame(e);
    if (s_spkRWFrame) s_spkRWFrame(e);
}

// El juego solo dibuja los objetos que estan registrados en el "sector" del mapa donde
// estan. Hay que registrarlo YA en su posicion final y volver a hacerlo si se aleja.
static void SpkSyncWorld(float x, float y, float z)
{
    if (!g_spk || !s_spkAdd) return;

    if (!g_spkInWorld)
    {
        s_spkAdd(g_spk);
        g_spkInWorld = true;
        g_spkAddX = x; g_spkAddY = y; g_spkAddZ = z;

        char b[120];
        snprintf(b, sizeof(b), "SPK: registrado en el mundo en %.1f,%.1f,%.1f", x, y, z);
        Log(b);
        return;
    }

    float dx = x - g_spkAddX, dy = y - g_spkAddY, dz = z - g_spkAddZ;
    if (dx * dx + dy * dy + dz * dz < kSpkReAdd * kSpkReAdd) return;

    if (s_spkRemove) s_spkRemove(g_spk);
    s_spkAdd(g_spk);
    g_spkAddX = x; g_spkAddY = y; g_spkAddZ = z;

    // Si el modelo 3D se perdio al sacarlo, que se vuelva a pedir.
    if (!SpkRwObj(g_spk))
    {
        g_spkRwOk = false;
        g_spkRwTries = 0;
        g_spkRwWait = 30;
    }

    if (++g_spkReAddCnt <= 3)
        Log("SPK: re-registrado en el mundo (el carro se movio).");
}

// Si el objeto no tiene modelo 3D, pide al juego que lo cree (se reintenta unas veces).
static void SpkEnsureRw()
{
    if (!g_spk || g_spkRwOk) return;

    if (SpkRwObj(g_spk))
    {
        g_spkRwOk = true;
        Log("SPK: modelo3d listo, ya deberia verse.");
        return;
    }

    if (g_spkRwTries >= 6) return;
    if (++g_spkRwWait < 30) return;   // espera ~30 ticks entre intentos
    g_spkRwWait = 0;
    g_spkRwTries++;

    char b[120];
    if (s_spkCreateRw)
    {
        s_spkCreateRw(g_spk);
        snprintf(b, sizeof(b), "SPK: intento %d de CreateRwObject -> modelo3d=%d",
                 g_spkRwTries, SpkRwObj(g_spk) ? 1 : 0);
    }
    else
    {
        snprintf(b, sizeof(b), "SPK: intento %d, no existe CreateRwObject.", g_spkRwTries);
    }
    Log(b);

    if (g_spkRwTries >= 6 && !SpkRwObj(g_spk))
        Log("SPK: sin modelo 3D tras 6 intentos. Revisa que el modelo 2006 (cr_safe_dial.dff) este en el juego.");
}

// CMatrix: right en [0..2], adelante en [4..6], arriba en [8..10], posicion en [12..14]
static void SpeakerTick()
{
    // Relee el archivo de ajustes cada ~2 segundos: puedes editarlo con el juego abierto.
    if (g_cfgTimer-- <= 0)
    {
        g_cfgTimer = 120;
        SpkLoadCfg();
    }

    // ---- 1) Nivel de bajo (de las barras reales del ecualizador) ----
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

    // Si el analizador manda NaN, lo tratamos como silencio (si no, el parlante desaparece).
    if (!std::isfinite(raw)) { raw = 0.0f; target = 0.0f; }
    if (!std::isfinite(g_spkBass)) g_spkBass = 0.0f;

    if (raw > g_spkPeak) g_spkPeak = raw;

    target = (target - kSpkBassMin) / (1.0f - kSpkBassMin);
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;

    // Sube rapido, baja lento: se siente el golpe del bajo.
    g_spkBass += (target > g_spkBass ? 0.6f : 0.15f) * (target - g_spkBass);

    // ---- 2) Crear el parlante una sola vez (aun sin registrarlo en el mundo) ----
    if (!g_spk && veh && !g_spkTried)
    {
        g_spkTried = true;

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
        s_spkLoad(false);

        g_spk = s_spkCreate(kSpkModel, false);

        if (!g_spk)
        {
            Log("SPK: CObject::Create devolvio null.");
            return;
        }

        snprintf(b, sizeof(b), "SPK: parlante creado. modelo3d=%d matriz=%d",
                 SpkRwObj(g_spk) ? 1 : 0, SpkMat(g_spk) ? 1 : 0);
        Log(b);
    }

    if (!g_spk || g_spkNoMat)
        return;

    float* sm = SpkMat(g_spk);
    if (!sm)
    {
        g_spkNoMat = true;
        Log("SPK: el objeto no tiene matriz (offset a verificar).");
        return;
    }

    // ---- 3) Sin carro: esconder el parlante bajo el mapa ----
    float* cm = veh ? SpkMat(veh) : nullptr;

    if (!cm)
    {
        sm[14] = -100.0f;
        SpkUpdate(g_spk);
        return;
    }

    // ---- 4) Seguir la cajuela del carro y latir con el bajo ----
    float s = g_cfgSize * (1.0f + g_spkBass * g_cfgPulse);
    if (!std::isfinite(s) || s < 0.05f) s = 1.0f;

    for (int i = 0; i < 3; i++)
    {
        sm[i]     = cm[i] * s;       // derecha
        sm[4 + i] = cm[4 + i] * s;   // adelante
        sm[8 + i] = cm[8 + i] * s;   // arriba
    }

    sm[12] = cm[12] + cm[0] * g_cfgSide - cm[4] * g_cfgBack + cm[8] * g_cfgUp;
    sm[13] = cm[13] + cm[1] * g_cfgSide - cm[5] * g_cfgBack + cm[9] * g_cfgUp;
    sm[14] = cm[14] + cm[2] * g_cfgSide - cm[6] * g_cfgBack + cm[10] * g_cfgUp;

    // Registrarlo en el mundo YA en su sitio (y re-registrarlo si el carro se aleja).
    SpkSyncWorld(sm[12], sm[13], sm[14]);

    // ---- 4b) Asegurar que tenga modelo 3D ----
    SpkEnsureRw();

    SpkUpdate(g_spk);

    // ---- 5) Diagnostico: una linea por segundo aprox ----
    if (++g_spkLogCnt >= 60)
    {
        g_spkLogCnt = 0;
        char b[160];
        snprintf(b, sizeof(b), "SPK: bajo=%.2f pico=%.2f latido=%.2f modelo3d=%d pos=%.1f,%.1f,%.1f carro=%.1f,%.1f,%.1f",
                 raw, g_spkPeak, g_spkBass, SpkRwObj(g_spk) ? 1 : 0,
                 sm[12], sm[13], sm[14], cm[12], cm[13], cm[14]);
        Log(b);
        g_spkPeak = 0.0f;
    }
}
