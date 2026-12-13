// conos.h - Mueve los conos del carro (partes del DFF llamadas cono_1, cono_2, ...)
// con el bajo de la musica. Se incluye en main.cpp DESPUES de speaker.h.
#pragma once

// ---------------- AJUSTES ----------------
static const float kConoEmpuje = 0.04f;  // metros que sale el cono (sube = se nota mas)
static const int   kConoEje    = 1;      // 0 = lado, 1 = adelante/atras, 2 = arriba/abajo
static const float kConoDir    = -1.0f;  // -1 = hacia atras, 1 = hacia adelante
// -----------------------------------------

static const int kConoMax = 24;

typedef const char* (*FnNodeName)(void*);
typedef void (*FnFrameDirty)(void*);

static FnNodeName   s_nodeName   = nullptr;
static FnFrameDirty s_frameDirty = nullptr;

struct ConoMem
{
    void* frame = nullptr;
    float base = 0.0f;   // posicion original
    float last = 0.0f;   // ultima posicion que escribimos
};

static ConoMem g_conos[kConoMax];
static int     g_conoNext  = 0;
static int     g_conoFound = 0;

// Ultimo carro (para que sigan vibrando cuando te bajas).
static void* g_conoVeh   = nullptr;
static void* g_conoVt    = nullptr;
static void* g_conoClump = nullptr;

static void ConoMover(void* frame)
{
    float* pos = (float*)((char*)frame + 32) + 12;  // matriz local del frame
    float* v = pos + kConoEje;

    ConoMem* m = nullptr;
    for (int i = 0; i < kConoMax; i++)
        if (g_conos[i].frame == frame) { m = &g_conos[i]; break; }

    // Nuevo, o el juego lo cambio: se toma la posicion actual como original.
    if (!m || *v != m->last)
    {
        if (!m)
        {
            m = &g_conos[g_conoNext];
            g_conoNext = (g_conoNext + 1) % kConoMax;
        }
        m->frame = frame;
        m->base = *v;
    }

    float nuevo = m->base + g_spkBass * kConoEmpuje * kConoDir;
    m->last = nuevo;
    if (nuevo == *v) return;
    *v = nuevo;
    s_frameDirty(frame);
}

// Recorre todas las partes del carro buscando nombres que empiecen por "cono_".
static void ConoBuscar(void* frame, int depth)
{
    int n = 0;
    while (frame && depth < 16 && n++ < 128)
    {
        const char* name = s_nodeName(frame);
        if (name && !strncasecmp(name, "cono_", 5))
        {
            g_conoFound++;
            ConoMover(frame);
        }
        ConoBuscar(*(void**)((char*)frame + 176), depth + 1);  // hijo
        frame = *(void**)((char*)frame + 184);                 // hermano
    }
}

static void ConosTick()
{
    static bool init = false;
    if (!init)
    {
        init = true;
        s_nodeName = (FnNodeName)FindGameSym("_Z16GetFrameNodeNameP7RwFrame", "GetFrameNodeName");
        s_frameDirty = (FnFrameDirty)FindGameSym("_Z20RwFrameUpdateObjectsP7RwFrame", "RwFrameUpdateObjects");
        Log(s_nodeName && s_frameDirty ? "CONOS: listo."
                                       : "CONOS: faltan funciones del juego.");
    }
    if (!s_nodeName || !s_frameDirty || g_gamePaused.load()) return;

    void* veh = (void*)FindPlayerVehicle(-1, false);
    if (veh && SpkRwObj(veh))
    {
        g_conoVeh = veh;
        g_conoVt = *(void**)veh;
        g_conoClump = SpkRwObj(veh);
    }

    // Si el carro desaparecio, no se toca.
    if (!g_conoVeh) return;
    if (*(void**)g_conoVeh != g_conoVt || SpkRwObj(g_conoVeh) != g_conoClump)
    {
        g_conoVeh = nullptr;
        return;
    }

    void* root = *(void**)((char*)g_conoClump + 8);
    if (!root) return;

    g_conoFound = 0;
    ConoBuscar(root, 0);

    static void* logged = nullptr;
    if (logged != g_conoClump)
    {
        logged = g_conoClump;
        Log("CONOS: encontrados en este carro = " + std::to_string(g_conoFound));
    }
}
