// speaker.h - parlante + conos, parlante SIN colision
#pragma once

#define SpeakerTick SpeakerTickBase
#include "speaker_base.h"
#undef SpeakerTick

#include "conos.h"

static void SpkSinColision(SpkObj& o)
{
    // Solo si el objeto sigue vivo
    if (!o.e || *(void**)o.e != o.vt) return;
    uint32_t* flags = (uint32_t*)((char*)o.e + 40);
    *flags &= ~1u;   // bit 0 = usa colision
}

static void SpeakerTick()
{
    SpeakerTickBase();  // tu parlante (marco + cono)

    for (int i = 0; i < g_spkCount; i++)
    {
        SpkSinColision(g_spk[i].frame);
        SpkSinColision(g_spk[i].cone);
    }

    ConosTick();        // conos_1, cono_2... del carro
}
