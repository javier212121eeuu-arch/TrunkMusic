// speaker.h - parlante sin colision + conos + garaje
#pragma once

#define SpeakerTick SpeakerTickBase
#include "speaker_base.h"
#undef SpeakerTick

#include "conos.h"
#include "garaje.h"

static void SpkSinColision(SpkObj& o)
{
    if (!o.e || *(void**)o.e != o.vt) return;
    uint32_t* flags = (uint32_t*)((char*)o.e + 40);
    *flags &= ~1u;
}

static void SpeakerTick()
{
    GarajeTick();       // botones del garaje
    SpeakerTickBase();  // tu parlante

    for (int i = 0; i < g_spkCount; i++)
    {
        SpkSinColision(g_spk[i].frame);
        SpkSinColision(g_spk[i].cone);
    }

    ConosTick();        // conos del carro
}
