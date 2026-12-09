#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Placeable.h>
#include <aml-psdk/game_sa/entity/Camera.h>
#include <aml-psdk/game_sa/Events.h>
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

    CVehicle* veh = FindPlayerVehicle(-1, false);
    CVector p = FindPlayerCoors(-1);
    char buf[200];

    if (veh)
    {
        CPlaceable* plc = reinterpret_cast<CPlaceable*>(veh);
        CVector vp = plc->GetPosition();
        CVector fw = plc->GetForward();
        g_trunkX = vp.x - fw.x * kTrunkBack;
        g_trunkY = vp.y - fw.y * kTrunkBack;
        g_trunkZ = vp.z - fw.z * kTrunkBack;
        g_hasTrunk = true;
        g_everInVeh = true;
        g_volume = kBaseVol;
        g_pan = 0.0f;
        if (!g_inVeh)
        {
            g_inVeh = true;
            Log("SUBISTE al vehiculo");
        }
    }
    else
    {
        if (g_inVeh)
        {
            g_inVeh = false;
            snprintf(buf, sizeof(buf), "BAJASTE. Cajuela en %.1f %.1f %.1f", g_trunkX, g_trunkY, g_trunkZ);
            Log(buf);
        }
        if (g_hasTrunk)
        {
            float dx = p.x - g_trunkX, dy = p.y - g_trunkY, dz = p.z - g_trunkZ;
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            float f;
            if (d <= kNearDist) f = 1.0f;
            else if (d >= kFarDist) f = 0.0f;
            else { f = 1.0f - (d - kNearDist) / (kFarDist - kNearDist); f = f * f; }
            g_volume = kBaseVol * f;

            // Estereo: lado del carro respecto a la camara
            float pan = 0.0f;
            CPlaceable* cam = reinterpret_cast<CPlaceable*>(&TheCamera);
            CVector right = cam->GetRight();
            float tx = g_trunkX - p.x, ty = g_trunkY - p.y;
            float dxy = sqrtf(tx * tx + ty * ty);
            float rlen = sqrtf(right.x * right.x + right.y * right.y);
            if (dxy > 0.1f && rlen > 0.01f)
            {
                pan = (tx * right.x + ty * right.y) / (dxy * rlen);
                float k = dxy / kPanFull;
                if (k > 1.0f) k = 1.0f;
                pan *= k * kPanMax;
            }
            g_pan = pan;

            if (g_frame % 120 == 0)
            {
                snprintf(buf, sizeof(buf), "dist=%.1f vol=%.2f pan=%.2f", d, kBaseVol * f, pan);
                Log(buf);
            }
        }
    }
}

// Radio flotante (panel y botones) en radio.h
#include "radio.h"

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    HOOK(CTimer__Update, CTimer::Update);
    Events::drawHudEvent += OnDraw;
    Events::touchScreenEvent += OnTouch;
    Log("v0.7.1 radio flotante, musica arranca al subir al carro");
    std::thread(PlayerThread).detach();
}
