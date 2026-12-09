#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>
#include <cstdio>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.1.4, Javi)

static void WriteTo(const char* path, const char* msg)
{
    FILE* f = fopen(path, "a");
    if (f)
    {
        fprintf(f, "%s [%s]\n", msg, path);
        fclose(f);
    }
}

static void WriteProof(const char* msg)
{
    WriteTo("/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/TrunkMusic.log", msg);
    WriteTo("/storage/emulated/0/Android/data/com.rockstargames.gtasa/TrunkMusic.log", msg);
    WriteTo("/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/TrunkMusic.log", msg);
    WriteTo("/sdcard/Android/data/com.rockstargames.gtasa/TrunkMusic.log", msg);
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
