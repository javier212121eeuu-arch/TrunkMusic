// speaker.h v6 - VARIOS parlantes con nombre. Cada uno = marco fijo + cono que late con el bajo.
// Se incluye en main.cpp DESPUES de radio.h (usa FindGameSym, Log, g_eq, g_mtx, Track...).
//
// Ajustes en TrunkMusicSpeakers.cfg (carpeta del juego), se relee solo cada par de segundos.
// Cada parlante es una seccion con su nombre:
//
//   [cajon_izq]
//   carro=0          modelo del VEHICULO donde aparece (0 = en cualquier carro)
//   marco=2006       ID del objeto del marco (fijo)
//   cono=2940        ID del objeto del cono (late). 0 = sin cono
//   lado=-0.4        + derecha, - izquierda (metros)
//   atras=1.8        metros detras del centro del carro
//   altura=0.6       metros hacia arriba
//   tamano=1.0
//   empuje=0.12      metros que se mueve el cono con el bajo
//   eje=1            0 = lado, 1 = adelante/atras, 2 = arriba/abajo
//   cono_lado=0  cono_atras=0  cono_altura=0   (ajuste fino del cono)
//
// El marco NUNCA se mueve. Solo late el cono.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>

// ---------------- AJUSTES FIJOS ----------------
static const float kSpkBeatGain = 1.3f;   // sensibilidad del golpe (sube = vibra mas)
static const int   kSpkBands    = 3;      // bandas de g_eq usadas como "bajo"
static const bool  kSpkEnabled  = true;   // false = apaga TODO el parlante
static const float kSpkReAdd    = 6.0f;   // metros antes de re-registrarlo en el mundo
static const int   kSpkMax      = 8;      // maximo de parlantes
static const int   kVehModelOff = 0x2E;   // offset del ID de modelo en CEntity (64 bits)
// -----------------------------------------------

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

// Ajustes de UN parlante (una seccion del cfg).
struct SpkParams
{
    char  name[32] = "";
    int   carro = 0;
    int   marco = 2006;
    int   cono = 0;
    float side = 0.0f, back = 1.8f, up = 0.6f, size = 1.0f;
    float push = 0.12f, axis = 1.0f;
    float cSide = 0.0f, cBack = 0.0f, cUp = 0.0f;
};

// Un objeto del parlante (el marco o el cono).
struct SpkObj
{
    int   model = 0;
    void* e = nullptr;
    void* vt = nullptr;     // vtable al crearlo (para detectar que el juego lo libero)
    bool  tried = false;
    bool  noMat = false;
    bool  inWorld = false;
    bool  rwOk = false;
    int   rwWait = 0;
    int   rwTries = 0;
    int   retryWaitFrames = 0; // espera antes de recrear un objeto invalidado por el juego
    float addX = 0.0f, addY = 0.0f, addZ = 0.0f;
    int   reAddCnt = 0;
};

struct SpkSlot
{
    SpkParams p;
    SpkObj    frame;
    SpkObj    cone;
    bool      seen = false;        // sigue existiendo en el cfg
    bool      noConeLogged = false;
};

static SpkSlot g_spk[kSpkMax];
static int     g_spkCount = 0;

static bool  g_spkSymTried = false;
static bool  g_spkSymOk = false;
static float g_spkBass = 0.0f;
static float g_spkAvg = 0.0f;
static float g_spkHi = 0.0f;
static float g_spkPeak = 0.0f;
static int   g_spkLogCnt = 0;
static bool  g_spkFrameLogged = false;
static int   g_cfgTimer = 0;
static int   g_spkCarModel = -1;

// Copia de la ultima matriz del carro (para no leer el carro cuando estas a pie).
static float g_cmCopy[16];
static bool  g_cmValid = false;

// ---------------- ARCHIVO DE AJUSTES ----------------
static void SpkSanitize(SpkParams& p)
{
    if (p.size < 0.1f) p.size = 0.1f;
    if (p.size > 5.0f) p.size = 5.0f;
    if (p.push < -1.0f) p.push = -1.0f;
    if (p.push > 1.0f) p.push = 1.0f;
    if (p.axis < 0.5f) p.axis = 0.0f;
    else if (p.axis < 1.5f) p.axis = 1.0f;
    else p.axis = 2.0f;
    if (p.marco < 0 || p.marco > 20000) p.marco = 0;
    if (p.cono < 0 || p.cono > 20000) p.cono = 0;
    if (p.carro < 0 || p.carro > 20000) p.carro = 0;
}

// Lee el cfg nuevo. Devuelve cuantas secciones leyo, o -1 si el archivo no existe.
static int SpkParseFile(const char* path, SpkParams* out, int maxN)
{
    FILE* f = fopen(path, "r");
    if (!f) return -1;

    int n = 0;
    bool have = false;
    char line[200];

    while (fgets(line, sizeof(line), f))
    {
        char* p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#' || *p == ';' || *p == '\n' || *p == '\r') continue;

        if (*p == '[')
        {
            char* e = strchr(p, ']');
            if (!e) continue;
            *e = 0;
            if (n >= maxN) { have = false; continue; }
            out[n] = SpkParams();
            strncpy(out[n].name, p + 1, sizeof(out[n].name) - 1);
            out[n].name[sizeof(out[n].name) - 1] = 0;
            n++;
            have = true;
            continue;
        }

        if (!have) continue;

        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        for (char* k = eq - 1; k >= p && (*k == ' ' || *k == '\t'); k--) *k = 0;

        float v = (float)atof(eq + 1);
        if (!std::isfinite(v)) continue;

        SpkParams& s = out[n - 1];
        if      (!strcmp(p, "carro"))       s.carro = (int)v;
        else if (!strcmp(p, "marco"))       s.marco = (int)v;
        else if (!strcmp(p, "cono"))        s.cono = (int)v;
        else if (!strcmp(p, "lado"))        s.side = v;
        else if (!strcmp(p, "atras"))       s.back = v;
        else if (!strcmp(p, "altura"))      s.up = v;
        else if (!strcmp(p, "tamano"))      s.size = v;
        else if (!strcmp(p, "empuje"))      s.push = v;
        else if (!strcmp(p, "eje"))         s.axis = v;
        else if (!strcmp(p, "cono_lado"))   s.cSide = v;
        else if (!strcmp(p, "cono_atras"))  s.cBack = v;
        else if (!strcmp(p, "cono_altura")) s.cUp = v;
    }

    fclose(f);
    return n;
}

// Si existe el cfg viejo (TrunkMusicSpeaker2.cfg), se aprovechan sus valores.
static void SpkMigrateOld(SpkParams& d)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSpeaker2.cfg", kBaseDir);
    FILE* f = fopen(path, "r");
    if (!f) { d.cono = 2940; return; }

    char key[48];
    float v;
    while (fscanf(f, " %47[^=\n]=%f", key, &v) == 2)
    {
        if (!std::isfinite(v)) continue;
        if      (!strcmp(key, "lado"))        d.side = v;
        else if (!strcmp(key, "atras"))       d.back = v;
        else if (!strcmp(key, "altura"))      d.up = v;
        else if (!strcmp(key, "tamano"))      d.size = v;
        else if (!strcmp(key, "empuje"))      d.push = v;
        else if (!strcmp(key, "eje"))         d.axis = v;
        else if (!strcmp(key, "modelo_cono")) d.cono = (int)v;
        else if (!strcmp(key, "cono_lado"))   d.cSide = v;
        else if (!strcmp(key, "cono_atras"))  d.cBack = v;
        else if (!strcmp(key, "cono_altura")) d.cUp = v;
    }
    fclose(f);
}

static void SpkWriteDefaultCfg(const char* path, const SpkParams& d)
{
    FILE* f = fopen(path, "w");
    if (!f) return;

    fprintf(f, "# Cada [nombre] es un parlante. Copia el bloque y cambia el nombre para agregar otro (maximo %d).\n", kSpkMax);
    fprintf(f, "# carro = modelo del vehiculo (0 = cualquier carro). marco/cono = ID de los objetos.\n");
    fprintf(f, "# Para otro parlante igual, repite marco y cono y cambia lado/atras/altura.\n\n");
    fprintf(f, "[%s]\n", d.name);
    fprintf(f, "carro=%d\n", d.carro);
    fprintf(f, "marco=%d\n", d.marco);
    fprintf(f, "cono=%d\n", d.cono);
    fprintf(f, "lado=%.2f\n", d.side);
    fprintf(f, "atras=%.2f\n", d.back);
    fprintf(f, "altura=%.2f\n", d.up);
    fprintf(f, "tamano=%.2f\n", d.size);
    fprintf(f, "empuje=%.3f\n", d.push);
    fprintf(f, "eje=%.0f\n", d.axis);
    fprintf(f, "cono_lado=%.2f\n", d.cSide);
    fprintf(f, "cono_atras=%.2f\n", d.cBack);
    fprintf(f, "cono_altura=%.2f\n", d.cUp);
    fclose(f);
}

static void SpkLoadCfg()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSpeakers.cfg", kBaseDir);

    SpkParams tmp[kSpkMax];
    int n = SpkParseFile(path, tmp, kSpkMax);

    if (n < 0)
    {
        SpkParams d;
        strcpy(d.name, "parlante");
        SpkMigrateOld(d);
        SpkSanitize(d);
        SpkWriteDefaultCfg(path, d);
        Log("SPK: creado TrunkMusicSpeakers.cfg con el parlante 'parlante'.");
        tmp[0] = d;
        n = 1;
    }

    for (int j = 0; j < g_spkCount; j++) g_spk[j].seen = false;

    for (int i = 0; i < n; i++)
    {
        SpkSanitize(tmp[i]);

        int found = -1;
        for (int j = 0; j < g_spkCount; j++)
            if (!strcmp(g_spk[j].p.name, tmp[i].name)) { found = j; break; }

        if (found >= 0)
        {
            SpkSlot& s = g_spk[found];
            int keepM = s.p.marco, keepC = s.p.cono;
            s.p = tmp[i];
            if (s.frame.tried) s.p.marco = keepM;   // los modelos ya creados no cambian en vivo
            if (s.cone.tried)  s.p.cono = keepC;
            s.seen = true;
        }
        else if (g_spkCount < kSpkMax)
        {
            SpkSlot& s = g_spk[g_spkCount++];
            s.p = tmp[i];
            s.seen = true;
            char b[100];
            snprintf(b, sizeof(b), "SPK: parlante '%s' agregado (marco %d, cono %d, carro %d).",
                     s.p.name, s.p.marco, s.p.cono, s.p.carro);
            Log(b);
        }
    }
}

// ---------------- ACCESO A LA ENTIDAD ----------------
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

// ID de modelo del vehiculo (400-611) o -1 si no parece valido.
static int SpkVehModel(void* veh)
{
    uint16_t m = *(uint16_t*)((char*)veh + kVehModelOff);
    return (m >= 400 && m <= 611) ? (int)m : -1;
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

    // IMPORTANTE: quitarlo del mundo con su posicion VIEJA.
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
        char b[120];
        snprintf(b, sizeof(b), "SPK: %s re-registrado en el mundo (el carro se movio).", tag);
        Log(b);
    }
}

// Si el objeto no tiene modelo 3D, pide al juego que lo cree.
static void SpkEnsureRw(SpkObj& o, const char* tag)
{
    if (!o.e || o.rwOk) return;

    char b[160];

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

    char b[160];
    if (!o.e)
    {
        snprintf(b, sizeof(b), "SPK: %s (modelo %d): CObject::Create devolvio null; reintento limitado.", tag, o.model);
        Log(b);
        o.retryWaitFrames = 180;
        return;
    }

    o.vt = *(void**)o.e;

    snprintf(b, sizeof(b), "SPK: %s creado (modelo %d). modelo3d=%d matriz=%d",
             tag, o.model, SpkRwObj(o.e) ? 1 : 0, SpkMat(o.e) ? 1 : 0);
    Log(b);
}

// Procesa UN parlante. vis=false lo manda bajo el mapa (otro carro o quitado del cfg).
// CMatrix: right en [0..2], adelante en [4..6], arriba en [8..10], posicion en [12..14]
static void SpkInvalidateObj(SpkObj& o)
{
    // Nunca volver a consultar el objeto viejo: el juego pudo liberar esa memoria.
    o.e = nullptr;
    o.vt = nullptr;
    o.inWorld = false;
    o.rwOk = false;
    o.noMat = false;
    o.tried = true;
    o.retryWaitFrames = 180;
    o.rwWait = 0;
    o.rwTries = 0;
}

static void SpkRetryGate(SpkObj& o)
{
    if (!o.e && o.tried && o.retryWaitFrames > 0)
    {
        --o.retryWaitFrames;
        if (o.retryWaitFrames == 0)
            o.tried = false;
    }
}

static void SpkTickSlot(SpkSlot& s, const float* cm, bool vis, bool haveVeh)
{
    SpkParams& p = s.p;
    SpkRetryGate(s.frame);
    SpkRetryGate(s.cone);
    if (p.marco <= 0) return;

    char tagF[48], tagC[48];
    snprintf(tagF, sizeof(tagF), "%s/marco", p.name);
    snprintf(tagC, sizeof(tagC), "%s/cono", p.name);

    // ---- Crear el marco una sola vez ----
    if (!s.frame.e && vis && haveVeh && !s.frame.tried)
    {
        if (!SpkResolve())
        {
            s.frame.tried = true;
            return;
        }
        s.frame.model = p.marco;
        SpkCreateObj(s.frame, tagF);
    }

    // ---- Crear el cono una sola vez ----
    if (s.frame.e && !s.cone.tried && p.cono > 0 && s_spkReq)
    {
        if (p.cono == p.marco)
        {
            s.cone.tried = true;
            Log(std::string("SPK: ") + p.name + ": cono no puede ser igual al marco.");
        }
        else
        {
            s.cone.model = p.cono;
            SpkCreateObj(s.cone, tagC);
        }
    }

    if (s.frame.e && p.cono <= 0 && !s.noConeLogged)
    {
        s.noConeLogged = true;
        Log(std::string("SPK: ") + p.name + ": cono=0 -> solo marco, nada late.");
    }

    // Si el juego invalida un objeto, se deja de tocar inmediatamente y se espera
    // antes de recrearlo. Esto evita bucles de liberar/crear en cada frame.
    bool frameInvalid = s.frame.e && *(void**)s.frame.e != s.frame.vt;
    bool coneInvalid = s.cone.e && *(void**)s.cone.e != s.cone.vt;
    if (frameInvalid)
    {
        Log(std::string("SPK: ") + p.name + ": marco invalidado por el juego; pausa de recreacion.");
        SpkInvalidateObj(s.frame);
        SpkInvalidateObj(s.cone);
        s.noConeLogged = false;
        return;
    }
    if (coneInvalid)
    {
        Log(std::string("SPK: ") + p.name + ": cono invalidado por el juego; pausa de recreacion.");
        SpkInvalidateObj(s.cone);
        return;
    }

    if (!s.frame.e || s.frame.noMat) return;

    float* sm = SpkMat(s.frame.e);
    if (!sm)
    {
        s.frame.noMat = true;
        Log(std::string("SPK: ") + p.name + ": el marco no tiene matriz.");
        return;
    }

    float* cmx = nullptr;
    if (s.cone.e && !s.cone.noMat)
    {
        cmx = SpkMat(s.cone.e);
        if (!cmx)
        {
            s.cone.noMat = true;
            Log(std::string("SPK: ") + p.name + ": el cono no tiene matriz.");
        }
    }

    // ---- El MARCO sigue la cajuela y se queda QUIETO ----
    float sc = p.size;
    if (!std::isfinite(sc) || sc < 0.05f) sc = 1.0f;

    for (int i = 0; i < 3; i++)
    {
        sm[i]     = cm[i] * sc;
        sm[4 + i] = cm[4 + i] * sc;
        sm[8 + i] = cm[8 + i] * sc;
    }

    sm[12] = cm[12] + cm[0] * p.side - cm[4] * p.back + cm[8] * p.up;
    sm[13] = cm[13] + cm[1] * p.side - cm[5] * p.back + cm[9] * p.up;
    sm[14] = cm[14] + cm[2] * p.side - cm[6] * p.back + cm[10] * p.up;
    if (!vis) sm[14] -= 100.0f;

    SpkSyncWorld(s.frame, tagF, sm);
    SpkEnsureRw(s.frame, tagF);
    SpkUpdate(s.frame.e);

    // ---- El CONO es lo unico que se mueve con el bajo ----
    if (cmx)
    {
        for (int i = 0; i < 3; i++)
        {
            cmx[i]     = sm[i];
            cmx[4 + i] = sm[4 + i];
            cmx[8 + i] = sm[8 + i];
        }

        int ax = (int)p.axis;
        float d = vis ? g_spkBass * p.push : 0.0f;

        for (int i = 0; i < 3; i++)
        {
            cmx[12 + i] = sm[12 + i]
                        + cm[i]          * p.cSide
                        - cm[4 + i]      * p.cBack
                        + cm[8 + i]      * p.cUp
                        + cm[ax * 4 + i] * d;
        }

        SpkSyncWorld(s.cone, tagC, cmx);
        SpkEnsureRw(s.cone, tagC);
        SpkUpdate(s.cone.e);
    }
}

static void SpeakerTick()
{
    static bool verLogged = false;
    if (!verLogged)
    {
        verLogged = true;
        Log(kSpkEnabled ? "SPK: version v6 activa (varios parlantes, solo late el cono)."
                        : "SPK: version v6 APAGADA (kSpkEnabled=false).");
    }
    if (!kSpkEnabled) return;

    if (g_cfgTimer-- <= 0)
    {
        g_cfgTimer = 120;
        SpkLoadCfg();
    }

    // ---- 1) Nivel de bajo (viene del reproductor real) ----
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
                float sum = 0.0f;
                for (int i = 0; i < kSpkBands; i++)
                    sum += g_eq[i].load();
                raw = sum / (float)kSpkBands;
            }
        }
    }

    if (!std::isfinite(raw)) raw = 0.0f;
    if (!std::isfinite(g_spkBass)) g_spkBass = 0.0f;
    if (raw > g_spkPeak) g_spkPeak = raw;

    // Se mide el golpe dentro del rango real de la cancion (promedio lento y maximo lento).
    g_spkAvg += 0.02f * (raw - g_spkAvg);
    if (raw > g_spkHi) g_spkHi = raw;
    else               g_spkHi += 0.004f * (raw - g_spkHi);

    float range = g_spkHi - g_spkAvg;
    if (range < 0.03f) range = 0.03f;

    float target = ((raw - g_spkAvg) / range) * kSpkBeatGain;
    if (!std::isfinite(target) || target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;

    g_spkBass += (target > g_spkBass ? 0.7f : 0.25f) * (target - g_spkBass);

    if (g_spkCount == 0) return;

    // ---- 2) Matriz y modelo del carro (solo mientras vas dentro) ----
    if (veh)
    {
        int m = SpkVehModel(veh);
        if (m != g_spkCarModel)
        {
            g_spkCarModel = m;
            char b[80];
            snprintf(b, sizeof(b), "SPK: carro modelo=%d", m);
            Log(b);
        }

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

    if (!g_cmValid) return;

    // ---- 3) Cada parlante ----
    bool logNow = (++g_spkLogCnt >= 300); // diagnostico cada ~5 s, no cada segundo
    if (logNow) g_spkLogCnt = 0;

    for (int i = 0; i < g_spkCount; i++)
    {
        SpkSlot& s = g_spk[i];

        bool vis = s.seen && (s.p.carro == 0 || s.p.carro == g_spkCarModel);
        SpkTickSlot(s, g_cmCopy, vis, veh != nullptr);

        if (logNow && vis && s.frame.e)
        {
            float* sm = SpkMat(s.frame.e);
            char b[220];
            snprintf(b, sizeof(b), "SPK[%s]: bajo=%.2f pico=%.2f vibra=%.2f marco3d=%d cono3d=%d pos=%.1f,%.1f,%.1f",
                     s.p.name, raw, g_spkPeak, g_spkBass,
                     SpkRwObj(s.frame.e) ? 1 : 0,
                     (s.cone.e && SpkRwObj(s.cone.e)) ? 1 : 0,
                     sm ? sm[12] : 0.0f, sm ? sm[13] : 0.0f, sm ? sm[14] : 0.0f);
            Log(b);
        }
    }

    if (logNow) g_spkPeak = 0.0f;
}
