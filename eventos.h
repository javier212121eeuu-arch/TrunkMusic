// eventos.h - Rumba callejera. FASE 0: solo revisa funciones del juego y
// guarda puntos del mapa en TrunkMusic.log. Todavia no crea nada.
// Se incluye en main.cpp DESPUES de eq.h.
#pragma once

static void EventosRevisar()
{
    static const char* f[][2] = {
        { "PEDIR MODELO",   "_ZN10CStreaming12RequestModelEii" },
        { "CARGAR MODELOS", "_ZN10CStreaming22LoadAllRequestedModelsEb" },
        { "CREAR CARRO",    "_ZN8CCarCtrl18CreateCarForScriptEi7CVectorh" },
        { "MEMORIA PED",    "_ZN4CPednwEm" },
        { "CREAR PED",      "_ZN12CCivilianPedC1E8ePedTypej" },
        { "PONER EN MUNDO", "_ZN6CWorld3AddEP7CEntity" },
        { "ANIMACION",      "_ZN12CAnimManager14BlendAnimationEP7RpClump12AssocGroupId11AnimationIdf" },
        { "PEDIR ANIM",     "_ZN12CAnimManager20AddAnimBlockRefEi" },
    };

    for (auto& x : f)
    {
        bool ok = FindGameSym(x[1], x[1]) != nullptr;
        Log(std::string("EVT: ") + x[0] + (ok ? " OK" : " FALTA"));
    }
}

// Si te quedas quieto a pie 5 segundos, guarda ese punto.
static void EventosTick()
{
    static bool revisado = false;
    static CVector antes, guardado;
    static long long quietoDesde = 0;

    if (!revisado) { revisado = true; EventosRevisar(); }
    if (g_inVeh.load() || g_gamePaused.load()) { quietoDesde = 0; return; }

    CVector p = FindPlayerCoors(-1);
    long long now = NowMs();

    float mx = p.x - antes.x, my = p.y - antes.y;
    antes = p;
    if (quietoDesde == 0 || mx * mx + my * my > 0.01f) { quietoDesde = now; return; }
    if (now - quietoDesde < 5000) return;

    float gx = p.x - guardado.x, gy = p.y - guardado.y;
    if (gx * gx + gy * gy < 225.0f) return; // ya guardado cerca (15 m)
    guardado = p;

    char b[100];
    snprintf(b, sizeof(b), "EVT: PUNTO %.1f %.1f %.1f", p.x, p.y, p.z);
    Log(b);
}

static void EventosInstall()
{
    Events::drawHudEvent += EventosTick;
}
