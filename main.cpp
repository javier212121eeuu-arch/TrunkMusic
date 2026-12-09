#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Placeable.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/Events.h>
#include <aml-psdk/game_sa/engine/Sprite2d.h>
#include <aml-psdk/game_sa/engine/RsGlobal.h>
#include <aml-psdk/gta_base/Rect.h>
#include <aml-psdk/gta_base/RGBA.h>
#include <mod/config.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <random>
#include <atomic>
#include <cmath>
#include <dirent.h>
#include <strings.h>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.7.1, Javi)

static const char* kBaseDir = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";
static std::atomic<float> g_volume{0.0f};   // volumen por distancia (0 hasta la primera vez en carro)
static std::atomic<float> g_pan{0.0f};
static std::atomic<float> g_userVol{1.0f};  // volumen de los botones
static std::atomic<int> g_cmd{0};           // 1=siguiente 2=anterior 3=pausa/play
static std::atomic<bool> g_paused{false};
static std::atomic<bool> g_inVeh{false};
static std::atomic<bool> g_everInVeh{false};

static const float kUserVolMax = 1.5f;
static const float kUserVolStep = 0.1f;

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

    // Esperar a que el jugador se suba a un carro por primera vez
    while (!g_everInVeh.load())
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    Log("Primera vez en carro: arranca la musica");

    std::mt19937 rng(std::random_device{}());
    std::vector<int> history;
    int cur = -1;
    bool goPrev = false;

    while (true)
    {
        int idx;
        if (goPrev && !history.empty())
        {
            idx = history.back();
            history.pop_back();
        }
        else
        {
            idx = (int)(rng() % songs.size());
            if (songs.size() > 1 && idx == cur) idx = (idx + 1) % (int)songs.size();
            if (cur >= 0)
            {
                history.push_back(cur);
                if (history.size() > 50) history.erase(history.begin());
            }
        }
        goPrev = false;
        cur = idx;

        const std::string& file = songs[idx];
        ma_sound sound;
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, NULL, NULL, &sound) != MA_SUCCESS)
        {
            Log("No se pudo abrir: " + file);
            std::this_thread::sleep_for(std::chrono::seconds(3));
            continue;
        }
        Log("Reproduciendo: " + file);
        g_paused = false;
        g_cmd = 0;
        ma_sound_set_volume(&sound, g_volume.load() * g_userVol.load());
        ma_sound_set_pan(&sound, g_pan.load());
        ma_sound_start(&sound);

        while (!ma_sound_at_end(&sound))
        {
            int cmd = g_cmd.exchange(0);
            if (cmd == 1) { goPrev = false; break; }
            if (cmd == 2) { goPrev = true; break; }
            if (cmd == 3)
            {
                if (g_paused.load()) { ma_sound_start(&sound); g_paused = false; }
                else { ma_sound_stop(&sound); g_paused = true; }
            }
            ma_sound_set_volume(&sound, g_volume.load() * g_userVol.load());
            ma_sound_set_pan(&sound, g_pan.load());
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ma_sound_uninit(&sound);
    }
}

static bool g_hasTrunk = false;
static float g_trunkX = 0, g_trunkY = 0, g_trunkZ = 0;
static int g_frame = 0;

static const float kBaseVol = 0.6f;
static const float kNearDist = 4.0f;
static const float kFarDist = 45.0f;
static const float kTrunkBack = 2.5f;
static const float kPanFull = 8.0f;
static const float kPanMax = 0.9f;

DECL_HOOKv(CTimer__Update)
{
    CTimer__Update();
    if (++g_frame % 2 != 0) return;

    CVehicle* veh = FindPlayerVehicl
