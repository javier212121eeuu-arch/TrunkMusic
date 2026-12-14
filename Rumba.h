// rumba.h - Rumba callejera, PASO 1: boton de prueba con 2 o 3 deportivos.
// Se incluye en main.cpp DESPUES de eq.h y skins.h.
#pragma once

static const int kRumbaMax = 3;
static const float kRumbaLejos = 120.0f; // si te alejas, la rumba se quita

struct RumbaCarro { CVehicle* v; void* vt; float x, y; };
static RumbaCarro g_rumba[kRumbaMax];
static int g_rumbaN = 0;
static bool g_rumbaPedida = false;
static Box g_rumbaBox;

typedef void (*FnRReq)(int, int);
typedef void (*FnRLoad)(bool);
typedef CVehicle* (*FnRCar)(int, CVector, unsigned char);
typedef void (*FnREnt)(void*);
typedef float (*FnRGround)(float, float);
typedef void (*FnRUp)(void*, int);

static FnRReq rReq;
static FnRLoad rLoad;
static FnRCar rCar;
static FnREnt rRemove, rRefs;
static FnRGround rGround;
static FnRUp rUpgrade;

static bool RumbaResolve()
{
    static bool tried = false, ok = false;
    if (tried) return ok;
    tried = true;

    rReq = (FnRReq)FindGameSym("_ZN10CStreaming12RequestModelEii", "CStreaming_RequestModel");
    rLoad = (FnRLoad)FindGameSym("_ZN10CStreaming22LoadAllRequestedModelsEb", "CStreaming_LoadAllRequestedModels");
    rCar = (FnRCar)FindGameSym("_ZN8CCarCtrl18CreateCarForScriptEi7CVectorh", "CCarCtrl_CreateCarForScript");
    rRemove = (FnREnt)FindGameSym("_ZN6CWorld6RemoveEP7CEntity", "CWorld_Remove");
    rRefs = (FnREnt)FindGameSym("_ZN6CWorld32RemoveReferencesToDeletedObjectEP7CEntity", "CWorld_RemoveReferences");
    rGround = (FnRGround)FindGameSym("_ZN6CWorld19FindGroundZForCoordEff", "CWorld_FindGroundZForCoord");
    rUpgrade = (FnRUp)FindGameSym("_ZN7CVehicle17AddVehicleUpgradeEi", "CVehicle_AddVehicleUpgrade");

    ok = rReq && rLoad && rCar && rRemove;
    Log(std::string("RUMBA: funciones ") + (ok ? "OK" : "FALTAN") +
        " carro=" + (rCar ? "1" : "0") + " suelo=" + (rGround ? "1" : "0") +
        " tuning=" + (rUpgrade ? "1" : "0"));
    return ok;
}

static void RumbaModelo(int id)
{
    rReq(id, 8);
    rLoad(false);
}

static void RumbaQuitar()
{
    CVehicle* mio = FindPlayerVehicle(-1, false);
    for (int i = 0; i < g_rumbaN; i++)
    {
        CVehicle* v = g_rumba[i].v;
        // Si ya no es el mismo objeto, o te montaste en el, no se toca.
        if (*(void**)v != g_rumba[i].vt || v == mio) continue;

        RumbaRemoveCar(v); // primero la musica
        rRemove(v);
        if (rRefs) rRefs(v);
        (*(void (***)(void*))v)[1](v); // destructor que libera la memoria
    }
    g_rumbaN = 0;
    Log("RUMBA: quitada.");
}

static void RumbaCrear()
{
    if (!RumbaResolve()) return;

    // Elegy, Flash, Jester, Stratum, Sultan, Uranus
    static const int kDeportivos[6] = { 562, 565, 559, 561, 560, 558 };
    static std::mt19937 rng(std::random_device{}());

    CVector p = FindPlayerCoors(-1);
    CVector right = reinterpret_cast<CPlaceable*>(&TheCamera)->GetRight();
    float len = sqrtf(right.x * right.x + right.y * right.y);
    if (len < 0.01f) return;
    float rx = right.x / len, ry = right.y / len;
    float fx = -ry, fy = rx; // hacia donde mira la camara

    int n = 2 + (int)(rng() % 2u);
    int primero = (int)(rng() % 6u);

    for (int i = 0; i < n; i++)
    {
        int id = kDeportivos[(primero + i) % 6];
        float lado = (i - (n - 1) * 0.5f) * 4.5f;

        CVector pos = p;
        pos.x = p.x + fx * 10.0f + rx * lado;
        pos.y = p.y + fy * 10.0f + ry * lado;
        pos.z = p.z + 0.5f;
        if (rGround)
        {
            float z = rGround(pos.x, pos.y);
            if (fabsf(z - p.z) < 4.0f) pos.z = z + 1.0f;
        }

        RumbaModelo(id);
        CVehicle* v = rCar(id, pos, 0);
        if (!v) { Log("RUMBA: no se pudo crear el carro."); continue; }

        if (rUpgrade)
        {
            int rines = 1073 + (int)(rng() % 13u); // rines 1073 a 1085
            RumbaModelo(rines);
            rUpgrade(v, rines);
            RumbaModelo(1010); // nitro
            rUpgrade(v, 1010);
        }

        g_rumba[g_rumbaN].v = v;
        g_rumba[g_rumbaN].vt = *(void**)v;
        g_rumba[g_rumbaN].x = pos.x;
        g_rumba[g_rumbaN].y = pos.y;
        g_rumbaN++;

        RumbaAddCar(v); // musica, 10 a 65 %
        SkCar* skin = SkCarFor((void*)v);
        skin->style = kSkList[i % 4];
        skin->on = true;
    }

    Log("RUMBA: carros creados = " + std::to_string(g_rumbaN));
}

// Se llama desde el hook del juego, sin g_mtx tomado.
static void RumbaTick()
{
    if (g_gamePaused.load()) return;

    if (g_rumbaPedida)
    {
        g_rumbaPedida = false;
        if (g_rumbaN > 0) RumbaQuitar();
        else RumbaCrear();
        return;
    }

    if (g_rumbaN > 0)
    {
        CVector p = FindPlayerCoors(-1);
        float dx = p.x - g_rumba[0].x, dy = p.y - g_rumba[0].y;
        if (dx * dx + dy * dy > kRumbaLejos * kRumbaLejos) RumbaQuitar();
    }
}

static void RumbaOnDraw()
{
    if (g_gamePaused.load()) return;
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    g_rumbaBox = { W * 0.02f, H * 0.42f, W * 0.15f, H * 0.50f };
    FillBox(g_rumbaBox, CRGBA(200, 60, 150, 220));
    GarTexto(g_rumbaBox, g_rumbaN > 0 ? "QUITAR" : "RUMBA");
}

static void RumbaOnTouch(int action, int finger, int x, int y)
{
    if (action != 2 || g_gamePaused.load()) return; // 2 = toque nuevo
    if (GarDentro(g_rumbaBox, (float)x, (float)y)) g_rumbaPedida = true;
}

static void RumbaInstall()
{
    Events::drawHudEvent += RumbaOnDraw;
    Events::touchScreenEvent += RumbaOnTouch;
    Log("RUMBA: paso 1 listo.");
}
