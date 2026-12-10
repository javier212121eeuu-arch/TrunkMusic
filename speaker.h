// speaker.h - Parlante que late con el bajo de TrunkMusic.
// Se incluye en main.cpp DESPUES de radio.h (usa FindGameSym, Log, g_eq, g_mtx, Track...).
// Solo el tamano cambia con el bajo. Todo lo que dice "VERIFICAR" no esta probado en 2.10.
#pragma once

#include <cmath>

// ---------------- AJUSTES ----------------
static const int   kSpkModel   = 2006;   // cr_safe_dial (tu parlante)
static const float kSpkPulse   = 0.12f;  // cuanto se infla (0.12 = hasta 12% mas grande)
static const float kSpkBassMin = 0.25f;  // abajo de este nivel de bajo no late
static const int   kSpkBands   = 3;      // bandas de g_eq usadas como "bajo": 60, 100 y 160 Hz
static const float kSpkBack    = 2.0f;   // metros detras del centro del carro
static const float kSpkUp      = 0.15f;  // metros hacia arriba
// -----------------------------------------

typedef void  (*FnSpkReq)(int, int);
typedef void  (*FnSpkLoad)(bool);
typedef void* (*FnSpkCreate)(int, bool);
typedef void  (*FnSpkAdd)(void*);
typedef void  (*FnSpkRW)(void*);

static FnSpkReq    s_spkReq = nullptr;
static FnSpkLoad   s_spkLoad = nullptr;
static FnSpkCreate s_spkCreate = nullptr;
static FnSpkAdd    s_spkAdd = nullptr;
static FnSpkRW     s_spkRWMat = nullptr;    // copia la matriz al modelo 3D
static FnSpkRW     s_spkRWFrame = nullptr;  // avisa al render que cambio

static void*  g_spk = nullptr;
static bool   g_spkTried = false;
static bool   g_spkNoMat = false;
static float  g_spkBass = 0.0f;

// CPlaceable: vtable (puntero) + CSimpleTransform (16 bytes) + CMatrix* .
// 0x14 en 32 bits, 0x18 en 64 bits. VERIFICAR en 2.10.
static float* SpkMat(void* e)
{
    return *(float**)((char*)e + sizeof(void*) + 16);
}

static void SpkUpdate(void* e)
{
    s_spkRWMat(e);
    s_spkRWFrame(e);
}

// CMatrix: right en [0..2], adelante en [4..6], arriba en [8..10], posicion en [12..14]
static void SpeakerTick()
{
    // ---- 1) Nivel de bajo (de las barras reales del ecualizador) ----
    void* veh = nullptr;
    float target = 0.0f;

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
                target = s / (float)kSpkBands;
            }
        }
    }

    target = (target - kSpkBassMin) / (1.0f - kSpkBassMin);
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;

    // Sube rapido, baja lento: se siente el golpe del bajo.
    g_spkBass += (target > g_spkBass ? 0.6f : 0.15f) * (target - g_spkBass);

    // ---- 2) Crear el parlante una sola vez ----
    if (!g_spk && veh && !g_spkTried)
    {
        g_spkTried = true;

        // VERIFICAR estos simbolos en tu libGTASA.so 2.10.
        s_spkReq     = (FnSpkReq)FindGameSym("_ZN10CStreaming12RequestModelEii", "CStreaming_RequestModel");
        s_spkLoad    = (FnSpkLoad)FindGameSym("_ZN10CStreaming22LoadAllRequestedModelsEb", "CStreaming_LoadAllRequestedModels");
        s_spkCreate  = (FnSpkCreate)FindGameSym("_ZN7CObject6CreateEib", "CObject_Create");
        s_spkAdd     = (FnSpkAdd)FindGameSym("_ZN6CWorld3AddEP7CEntity", "CWorld_Add");
        s_spkRWMat   = (FnSpkRW)FindGameSym("_ZN7CEntity14UpdateRwMatrixEv", "CEntity_UpdateRwMatrix");
        s_spkRWFrame = (FnSpkRW)FindGameSym("_ZN7CEntity13UpdateRwFrameEv", "CEntity_UpdateRwFrame");

        char b[180];
        snprintf(b, sizeof(b), "SPK: simbolos req=%d load=%d create=%d add=%d rwmat=%d rwframe=%d",
                 s_spkReq ? 1 : 0, s_spkLoad ? 1 : 0, s_spkCreate ? 1 : 0,
                 s_spkAdd ? 1 : 0, s_spkRWMat ? 1 : 0, s_spkRWFrame ? 1 : 0);
        Log(b);

        if (!s_spkReq || !s_spkLoad || !s_spkCreate || !s_spkAdd || !s_spkRWMat || !s_spkRWFrame)
        {
            Log("SPK: faltan funciones del juego, no se crea el parlante.");
            return;
        }

        // Cargar el modelo y mantenerlo en memoria (flags: VERIFICAR).
        s_spkReq(kSpkModel, 0x2 | 0x8);
        s_spkLoad(false);

        g_spk = s_spkCreate(kSpkModel, false);

        if (!g_spk)
        {
            Log("SPK: CObject::Create devolvio null.");
            return;
        }

        s_spkAdd(g_spk);

        // m_pRwObject va justo despues del puntero a la matriz. VERIFICAR.
        void* rw = *(void**)((char*)g_spk + 2 * sizeof(void*) + 16);
        snprintf(b, sizeof(b), "SPK: parlante creado. modelo3d=%d matriz=%d",
                 rw ? 1 : 0, SpkMat(g_spk) ? 1 : 0);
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
    float s = 1.0f + g_spkBass * kSpkPulse;

    for (int i = 0; i < 3; i++)
    {
        sm[i]     = cm[i] * s;       // derecha
        sm[4 + i] = cm[4 + i] * s;   // adelante
        sm[8 + i] = cm[8 + i] * s;   // arriba
    }

    sm[12] = cm[12] - cm[4] * kSpkBack + cm[8] * kSpkUp;
    sm[13] = cm[13] - cm[5] * kSpkBack + cm[9] * kSpkUp;
    sm[14] = cm[14] - cm[6] * kSpkBack + cm[10] * kSpkUp;

    SpkUpdate(g_spk);
}
