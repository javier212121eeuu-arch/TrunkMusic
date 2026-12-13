// speaker.h - une el parlante de siempre con los conos del carro
#pragma once

#define SpeakerTick SpeakerTickBase
#include "speaker_base.h"
#undef SpeakerTick

#include "conos.h"

static void SpeakerTick()
{
    SpeakerTickBase();  // tu parlante (marco + cono)
    ConosTick();        // conos_1, cono_2... del carro
}
