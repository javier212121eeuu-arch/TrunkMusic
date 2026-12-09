#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <cstdio>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.1.4, Javi)

static void WriteProof(const char* msg)
{
    const char* paths[] = {
        "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/TrunkMusic.log",
        "/storage/emulated/0/Android/data/com.rockstargames.gtasa/TrunkMusic.log",
        "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/TrunkMusic.log",
        "/sdcard/Android/data/com.rockstargames.gtasa/TrunkMusic.log"
    }
    for (const char* p : paths)
    {
        FILE* f = fopen(p, "a");
        if (f)
        {
            fprintf(f, "%s [%s]\n", msg, p);
            fclose(f);
        }
    }
}

__attribute__((constructor)) static void TrunkMusicLoaded()
{
    WriteProof("1) libTrunkMusic.so cargada en memoria.");
}

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    logger->Info("Trunk Music & Vehicle Control: base AML cargada.");
    WriteProof("2) AML llamo a OnModLoad.");
}
