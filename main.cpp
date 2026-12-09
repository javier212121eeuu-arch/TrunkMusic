#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <mod/config.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <random>
#include <dirent.h>
#include <strings.h>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.2.0, Javi)

static const char* kBaseDir = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";

static void Log(const std::string& msg)
{
    std::string path = std::string(kBaseDir) + "/TrunkMusic.log";
    FILE* f = fopen(path.c_str(), "a");
    if (f)
    {
        fprintf(f, "%s\n", msg.c_str());
        fclose(f);
    }
}

static bool HasExt(const char* name, const char* ext)
{
    size_t n = strlen(name), e = strlen(ext);
    return n > e && strcasecmp(name + n - e, ext) == 0;
}

static std::vector<std::string> ListSongs(const std::string& dir)
{
    std::vector<std::string> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent* en = readdir(d))
    {
        const char* n = en->d_name;
        if (HasExt(n, ".mp3") || HasExt(n, ".wav") || HasExt(n, ".flac"))
            out.push_back(dir + "/" + n);
    }
    closedir(d);
    return out;
}

static void PlayerThread()
{
    std::this_thread::sleep_for(std::chrono::seconds(5));

    ma_engine engine;
    if (ma_engine_init(NULL, &engine) != MA_SUCCESS)
    {
        Log("ERROR: no se pudo iniciar el audio.");
        return;
    }
    Log("Audio iniciado.");

    std::string dir = std::string(kBaseDir) + "/Music";
    std::vector<std::string> songs = ListSongs(dir);
    Log("Canciones encontradas: " + std::to_string(songs.size()));
    if (songs.empty()) return;

    std::mt19937 rng(std::random_device{}());
    while (true)
    {
        std::string file = songs[rng() % songs.size()];
        ma_sound sound;
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, NULL, NULL, &sound) != MA_SUCCESS)
        {
            Log("No se pudo abrir: " + file);
            std::this_thread::sleep_for(std::chrono::seconds(3));
            continue;
        }
        Log("Reproduciendo: " + file);
        ma_sound_set_volume(&sound, 0.6f);
        ma_sound_start(&sound);
        while (!ma_sound_at_end(&sound))
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        ma_sound_uninit(&sound);
    }
}
static CVehicle* g_lastVeh = nullptr;
static bool g_inVeh = false;
static int g_frame = 0;

DECL_HOOKv(CTimer__Update)
{
    CTimer__Update();
    if (++g_frame % 15 != 0) return;

    CVehicle* veh = FindPlayerVehicle(-1, false);
    CVector p = FindPlayerCoors(-1);
    char buf[160];

    if (veh && !g_inVeh)
    {
        g_inVeh = true;
        g_lastVeh = veh;
        snprintf(buf, sizeof(buf), "SUBISTE al vehiculo %p en %.1f %.1f %.1f", (void*)veh, p.x, p.y, p.z);
        Log(buf);
    }
    else if (!veh && g_inVeh)
    {
        g_inVeh = false;
        snprintf(buf, sizeof(buf), "BAJASTE del vehiculo %p en %.1f %.1f %.1f", (void*)g_lastVeh, p.x, p.y, p.z);
        Log(buf);
    }
}
ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    Log("AML llamo a OnModLoad (v0.2.0).");
        HOOK(CTimer__Update, CTimer::Update);
    Log("v0.3.0 deteccion de vehiculo activa");
    std::thread(PlayerThread).detach();
}
