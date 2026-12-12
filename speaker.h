// speaker.h - Parlante en DOS modelos: marco fijo (modelo 2006) + cono aparte que vibra con el bajo.
// Se incluye en main.cpp DESPUES de radio.h (usa FindGameSym, Log, g_eq, g_mtx, Track...).
// Ajustes en TrunkMusicSpeaker.cfg (carpeta del juego), sin recompilar.
//   modelo_cono = numero (ID) del objeto de GTA que reemplazaste con el cono. 0 = sin cono.
// v4: arregla el cierre al cambiar de carro (Remove con la posicion vieja). v3: sin cono aparte, todo el parlante late. v2: ya NO lee el carro cuando estas a pie (evita el cierre del juego) y el cono late con los golpes del bajo.
#pragma once

#include <cmath>
#include <cstdint>

// ---------------- AJUSTES FIJOS ----------------
static const int   kSpkModel    = 2006;   // modelo del marco (cr_safe_dial)
static const float kSpkBeatGain = 4.0f;   // sensibilidad del golpe (sube = vibra mas)
static const int   kSpkBands    = 3;      // bandas de g_eq usadas como "bajo"
static const bool  kSpkEnabled  = true;   // false = apaga TODO el parlante (para descartar fallos)
static const float kSpkReAdd    = 6.0f;   // metros antes de re-registrarlo en el mundo
// -----------------------------------------------

// Valores ajustables (se leen de TrunkMusicSpeaker.cfg)
static float g_cfgSide  = 0.0f;   // lado: + derecha, - izquierda (metros)
static float g_cfgBack  = 1.8f;   // atras: metros detras del centro del carro
static float g_cfgUp    = 0.60f;  // altura: metros hacia arriba
static float g_cfgSize  = 1.0f;   // tamano: 1.0 = normal
static float g_cfgPush  = 0.03f;  // empuje: metros que se mueve el cono con el bajo (puede ser negativo)
static float g_cfgAxis  = 1.0f;   // eje del empuje: 0 = lado, 1 = adelante/atras, 2 = arriba/abajo
static int   g_cfgTimer = 0;

static int   g_cfgConeModel = 0;     // ID del objeto del cono (0 = sin cono)
static float g_cfgConeSide  = 0.0f;  // ajuste fino del cono respecto al marco (metros)
static float g_cfgConeBack  = 0.0f;
static float g_cfgConeUp    = 0.0f;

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

// Un objeto del parlante (el marco o el cono).
struct SpkObj
{
    int   model = 0;
    void* e = nullptr;
    bool  tried = false;
    bool  noMat = false;
    bool  inWorld = false;
    bool  rwOk = false;
    int   rwWait = 0;
    int   rwTries = 0;
    float addX = 0.0f, addY = 0.0f, addZ = 0.0f;
    int   reAddCnt = 0;
};

static SpkObj g_spkFrame;   // marco
static SpkObj g_spkCone;    // cono

static bool  g_spkSymTried = false;
static bool  g_spkSymOk = false;
static float g_spkBass = 0.0f;
static float g_spkAvg = 0.0f;
static float g_spkPeak = 0.0f;
static int   g_spkLogCnt = 0;
static bool  g_spkFrameLogged = false;

// Copia de la ultima matriz del carro (para no leer el carro cuando estas a pie).
static float g_cmCopy[16];
static bool  g_cmValid = false;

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
    fprintf(f, "modelo_cono=%d\n", g_cfgConeModel);
    fprintf(f, "cono_lado=%.2f\n", g_cfgConeSide);
    fprintf(f, "cono_atras=%.2f\n", g_cfgConeBack);
    fprintf(f, "cono_altura=%.2f\n", g_cfgConeUp);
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
    bool gotCone = false;

    while (fscanf(f, " %47[^=\n]=%f", key, &v) == 2)
    {
        if (!std::isfinite(v)) continue;
        if      (!strcmp(key, "lado"))        g_cfgSide = v;
        else if (!strcmp(key, "atras"))       g_cfgBack = v;
        else if (!strcmp(key, "altura"))      g_cfgUp = v;
        else if (!strcmp(key, "tamano"))      g_cfgSize = v;
        else if (!strcmp(key, "empuje"))      g_cfgPush = v;
        else if (!strcmp(key, "eje"))         g_cfgAxis = v;
        else if (!strcmp(key, "modelo_cono")) { g_cfgConeModel = (int)v; gotCone = true; }
        else if (!strcmp(key, "cono_lado"))   g_cfgConeSide = v;
        else if (!strcmp(key, "cono_atras"))  g_cfgConeBack = v;
        else if (!strcmp(key, "cono_altura")) g_cfgConeUp = v;
    }
    fclose(f);

    // Archivo viejo sin las lineas del cono: se las agrego para que solo cambies el numero.
    if (!gotCone)
    {
        FILE* a = fopen(path, "a");
        if (a)
        {
            fprintf(a, "\nmodelo_cono=%d\n", g_cfgConeModel);
            fprintf(a, "cono_lado=%.2f\n", g_cfgConeSide);
            fprintf(a, "cono_atras=%.2f\n", g_cfgConeBack);
            fprintf(a, "cono_altura=%.2f\n", g_cfgConeUp);
            fclose(a);
        }
    }

    if (g_cfgSize < 0.1f) g_cfgSize = 0.1f;
    if (g_cfgSize > 5.0f) g_cfgSize = 5.0f;
    if (g_cfgPush < -1.0f) g_cfgPush = -1.0f;
    if (g_cfgPush > 1.0f) g_cfgPush = 1.0f;
    if (g_cfgAxis < 0.5f) g_cfgAxis = 0.0f;
    else if (g_cfgAxis < 1.5f) g_cfgAxis = 1.0f;
    else g_cfgAxis = 2.0f;
    if (g_cfgConeModel < 0 || g_cfgConeModel > 20000) g_cfgConeModel = 0;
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

// Copia la matriz del objeto al "frame" raiz del modelo 3D.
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

// Registra el objeto en el mundo YA en su sitio y lo re-registra si el carro se aleja.
static void SpkSyncWorld(SpkObj& o, const char* tag, float* m)
{
    float x = m[12], y = m[13], z = m[14];
    if (!o.e || !s_spkAdd) return;

    if (!o.inWorld)
    {
        s_spkAdd(o.e);
        o.inWorld = true;
        o.addX = x; o.addY = y; o.addZ = z;

        char b[140];
        snprintf(b, sizeof(b), "SPK: %s registrado en el mundo en %.1f,%.1f,%.1f", tag, x, y, z);
        Log(b);
        return;
    }

    float dx = x - o.addX, dy = y - o.addY, dz = z - o.addZ;
    if (dx * dx + dy * dy + dz * dz < kSpkReAdd * kSpkReAdd) return;

    // IMPORTANTE: quitarlo del mundo con su posicion VIEJA (si no, queda enganchado
    // en el sector viejo y el juego se cierra despues).
    m[12] = o.addX; m[13] = o.addY; m[14] = o.addZ;
    if (s_spkRemove) s_spkRemove(o.e);
    m[12] = x; m[13] = y; m[14] = z;

    s_spkAdd(o.e);
    o.addX = x; o.addY = y; o.addZ = z;

    if (!SpkRwObj(o.e))
    {
        o.rwOk = false;
        o.rwTries = 0;
        o.rwWait = 30;
    }

    if (++o.reAddCnt <= 3)
    {
        char b[100];
        snprintf(b, sizeof(b), "SPK: %s re-registrado en el mundo (el carro se movio).", tag);
        Log(b);
    }
}

// Si el objeto no tiene modelo 3D, pide al juego que lo cree.
static void SpkEnsureRw(SpkObj& o, const char* tag)
{
    if (!o.e || o.rwOk) return;

    char b[140];

    if (SpkRwObj(o.e))
    {
        o.rwOk = true;
        snprintf(b, sizeof(b), "SPK: %s modelo3d listo.", tag);
        Log(b);
        return;
    }

    if (o.rwTries >= 6) return;
    if (++o.rwWait < 30) return;
    o.rwWait = 0;
    o.rwTries++;

    if (s_spkCreateRw)
    {
        s_spkCreateRw(o.e);
        snprintf(b, sizeof(b), "SPK: %s intento %d de CreateRwObject -> modelo3d=%d",
                 tag, o.rwTries, SpkRwObj(o.e) ? 1 : 0);
    }
    else
    {
        snprintf(b, sizeof(b), "SPK: %s intento %d, no existe CreateRwObject.", tag, o.rwTries);
    }
    Log(b);

    if (o.rwTries >= 6 && !SpkRwObj(o.e))
    {
        snprintf(b, sizeof(b), "SPK: %s sin modelo 3D tras 6 intentos. Revisa el modelo %d en el juego.",
                 tag, o.model);
        Log(b);
    }
}

// Busca las funciones del juego (una sola vez).
static bool SpkResolve()
{
    if (g_spkSymTried) return g_spkSymOk;
    g_spkSymTried = true;

    s_spkReq    = (FnSpkReq)FindGameSym("_ZN10CStreaming12RequestModelEii", "CStreaming_RequestModel");
    s_spkLoad   = (FnSpkLoad)FindGameSym("_ZN10CStreaming22LoadAllRequestedModelsEb", "CStreaming_LoadAllRequestedModels");
    s_spkCreate = (FnSpkCreate)FindGameSym("_ZN7CObject6CreateEib", "CObject_Create");
    s_spkAdd    = (FnSpkAdd)FindGameSym("_ZN6CWorld3AddEP7CEntity", "CWorld_Add");
    s_spkRemove = (FnSpkAdd)FindGameSym("_ZN6CWorld6RemoveEP7CEntity", "CWorld_Remove");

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

    g_spkSymOk = (s_spkReq && s_spkLoad && s_spkCreate && s_spkAdd);
    if (!g_spkSymOk)
        Log("SPK: faltan funciones del juego, no se crea el parlante.");
    return g_spkSymOk;
}

// Crea un objeto (marco o cono) una sola vez.
static void SpkCreateObj(SpkObj& o, const char* tag)
{
    o.tried = true;

    s_spkReq(o.model, 0x2 | 0x8);
    s_spkLoad(false);
    o.e = s_spkCreate(o.model, false);

    char b[140];
    if (!o.e)
    {
        snprintf(b, sizeof(b), "SPK: %s (modelo %d): CObject::Create devolvio null.", tag, o.model);
        Log(b);
        return;
    }

    snprintf(b, sizeof(b), "SPK: %s creado (modelo %d). modelo3d=%d matriz=%d",
             tag, o.model, SpkRwObj(o.e) ? 1 : 0, SpkMat(o.e) ? 1 : 0);
    Log(b);
}

// CMatrix: right en [0..2], adelante en [4..6], arriba en [8..10], posicion en [12..14]
static void SpeakerTick()
{
    static bool verLogged = false;
    if (!verLogged)
    {
        verLogged = true;
        Log(kSpkEnabled ? "SPK: version v4 activa." : "SPK: version v4 APAGADA (kSpkEnabled=false).");
    }
    if (!kSpkEnabled) return;

    if (g_cfgTimer-- <= 0)
    {
        g_cfgTimer = 120;
        SpkLoadCfg();
    }

    // ---- 1) Nivel de bajo ----
    // El carro SOLO se lee mientras vas dentro (a pie el puntero puede estar muerto).
    void* veh = nullptr;
    float raw = 0.0f;

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        Track* a = g_active ? g_active : g_lastActive;

        if (a && !a->dead && a->veh)
        {
            if (g_active) veh = a->veh;

            if (!a->paused && !g_gamePaused.load())
            {
                float s = 0.0f;
                for (int i = 0; i < kSpkBands; i++)
                    s += g_eq[i].load();
                raw = s / (float)kSpkBands;
            }
        }
    }

    if (!std::isfinite(raw)) raw = 0.0f;
    if (!std::isfinite(g_spkBass)) g_spkBass = 0.0f;
    if (raw > g_spkPeak) g_spkPeak = raw;

    // Solo vibra con los GOLPES: lo que sube por encima del promedio lento.
    g_spkAvg += 0.02f * (raw - g_spkAvg);
    float target = (raw - g_spkAvg) * kSpkBeatGain;
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;

    // Sube rapido, baja lento: se siente el golpe del bajo.
    g_spkBass += (target > g_spkBass ? 0.7f : 0.25f) * (target - g_spkBass);

    // ---- 2) Crear el marco una sola vez ----
    if (!g_spkFrame.e && veh && !g_spkFrame.tried)
    {
        if (!SpkResolve())
        {
            g_spkFrame.tried = true;
            return;
        }

        g_spkFrame.model = kSpkModel;
        SpkCreateObj(g_spkFrame, "marco");
    }

    // ---- 2b) Crear el cono (si pusiste modelo_cono en el cfg) ----
    if (g_spkFrame.e && !g_spkCone.tried && g_cfgConeModel > 0 && s_spkReq)
    {
        if (g_cfgConeModel == kSpkModel)
        {
            g_spkCone.tried = true;
            Log("SPK: modelo_cono no puede ser igual al del marco.");
        }
        else
        {
            g_spkCone.model = g_cfgConeModel;
            SpkCreateObj(g_spkCone, "cono");
        }
    }

    if (!g_spkFrame.e || g_spkFrame.noMat)
        return;

    float* sm = SpkMat(g_spkFrame.e);
    if (!sm)
    {
        g_spkFrame.noMat = true;
        Log("SPK: el marco no tiene matriz (offset a verificar).");
        return;
    }

    float* cmx = nullptr;   // matriz del cono
    if (g_spkCone.e && !g_spkCone.noMat)
    {
        cmx = SpkMat(g_spkCone.e);
        if (!cmx)
        {
            g_spkCone.noMat = true;
            Log("SPK: el cono no tiene matriz (offset a verificar).");
        }
    }

    // ---- 3) Matriz del carro: se guarda una copia mientras vas dentro ----
    if (veh)
    {
        float* p = SpkMat(veh);
        if (p)
        {
            bool ok = true;
            for (int i = 0; i < 15; i++)
                if (!std::isfinite(p[i])) { ok = false; break; }

            if (ok)
            {
                for (int i = 0; i < 16; i++) g_cmCopy[i] = p[i];
                g_cmValid = true;
            }
        }
    }

    // Sin copia todavia: esconder bajo el mapa.
    if (!g_cmValid)
    {
        sm[14] = -100.0f;
        SpkUpdate(g_spkFrame.e);
        if (cmx)
        {
            cmx[14] = -100.0f;
            SpkUpdate(g_spkCone.e);
        }
        return;
    }

    const float* cm = g_cmCopy;   // a pie se usa la ultima posicion conocida

    // ---- 4) Seguir la cajuela: el marco quieto, el cono se mueve con el bajo ----
    float s = g_cfgSize;
    if (!std::isfinite(s) || s < 0.05f) s = 1.0f;

    for (int i = 0; i < 3; i++)
    {
        sm[i]     = cm[i] * s;
        sm[4 + i] = cm[4 + i] * s;
        sm[8 + i] = cm[8 + i] * s;
    }

    sm[12] = cm[12] + cm[0] * g_cfgSide - cm[4] * g_cfgBack + cm[8] * g_cfgUp;
    sm[13] = cm[13] + cm[1] * g_cfgSide - cm[5] * g_cfgBack + cm[9] * g_cfgUp;
    sm[14] = cm[14] + cm[2] * g_cfgSide - cm[6] * g_cfgBack + cm[10] * g_cfgUp;

    // Sin cono aparte: TODO el parlante late con el bajo (sale y entra con los golpes).
    if (!cmx)
    {
        int ax0 = (int)g_cfgAxis;
        float d0 = g_spkBass * g_cfgPush;
        sm[12] += cm[ax0 * 4 + 0] * d0;
        sm[13] += cm[ax0 * 4 + 1] * d0;
        sm[14] += cm[ax0 * 4 + 2] * d0;
    }

    SpkSyncWorld(g_spkFrame, "marco", sm);
    SpkEnsureRw(g_spkFrame, "marco");
    SpkUpdate(g_spkFrame.e);

    if (cmx)
    {
        // Misma orientacion y tamano que el marco.
        for (int i = 0; i < 3; i++)
        {
            cmx[i]     = sm[i];
            cmx[4 + i] = sm[4 + i];
            cmx[8 + i] = sm[8 + i];
        }

        // Empuje del cono con el bajo (metros, sobre el eje elegido del carro).
        int ax = (int)g_cfgAxis;
        float d = g_spkBass * g_cfgPush;

        for (int i = 0; i < 3; i++)
        {
            cmx[12 + i] = sm[12 + i]
                        + cm[i]          * g_cfgConeSide
                        - cm[4 + i]      * g_cfgConeBack
                        + cm[8 + i]      * g_cfgConeUp
                        + cm[ax * 4 + i] * d;
        }

        SpkSyncWorld(g_spkCone, "cono", cmx);
        SpkEnsureRw(g_spkCone, "cono");
        SpkUpdate(g_spkCone.e);
    }

    // ---- 5) Diagnostico: una linea por segundo aprox ----
    if (++g_spkLogCnt >= 60)
    {
        g_spkLogCnt = 0;
        char b[200];
        snprintf(b, sizeof(b), "SPK: bajo=%.2f pico=%.2f vibra=%.2f marco3d=%d cono3d=%d pos=%.1f,%.1f,%.1f",
                 raw, g_spkPeak, g_spkBass,
                 SpkRwObj(g_spkFrame.e) ? 1 : 0,
                 (g_spkCone.e && SpkRwObj(g_spkCone.e)) ? 1 : 0,
                 sm[12], sm[13], sm[14]);
        Log(b);
        g_spkPeak = 0.0f;
    }
}
