#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <cstdio>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.1.3, Javi)

static void WriteProof(const char* msg)
{
    const char* paths[] = {
        "/storage/emulated/0/Android/data/com.rockstargames.gtasa/TrunkMusic.log",
        "/sdcard/Android/data/com.rockstargames.gtasa/TrunkMusic.log"
    };
    for (const char* p : paths)
    {
        FILE* f = fopen(p, "a");
        if (f)
        {
            fprintf(f, "%s\n", msg);
            fclose(f);
            return;
        }
    }
}

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    logger->Info("Trunk Music & Vehicle Control: base AML cargada.");
    WriteProof("Trunk Music & Vehicle Control 0.1.3: mod cargado por AML.");
}
