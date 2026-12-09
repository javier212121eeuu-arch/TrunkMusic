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

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.6.0, Javi)

static const char* kBaseDir = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";
static std::atomic<float> g_volume{0.6f};
static std::atomic<float> g_pan{0.0f};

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
        ma_sound_set_volume(&sound, g_volume.load());
        ma_sound_set_pan(&sound, g_pan.load());
        ma_sound_start(&sound);
        while (!ma_sound_at_end(&sound))
        {
            ma_sound_set_volume(&sound, g_volume.load());
            ma_sound_set_pan(&sound, g_pan.load());
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ma_sound_uninit(&sound);
    }
}

static std::atomic<bool> g_inVeh{false};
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

// ---------- PRUEBA DE PANTALLA (v0.6.0) ----------
static void OnDraw()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;

    static bool sizeLogged = false;
    if (!sizeLogged)
    {
        sizeLogged = true;
        char b[120];
        snprintf(b, sizeof(b), "PANTALLA %.0f x %.0f", W, H);
        Log(b);
    }

    if (!g_inVeh) return;

    float w = W * 0.25f;
    float h = H * 0.12f;
    float x2 = W - W * 0.02f;
    float x1 = x2 - w;
    float yTop = H * 0.05f;
    float yBot = yTop + h;

    // CRect(left, bottom, right, top): el 2do valor es el borde de arriba en pantalla (y menor)
    CRect r(x1, yTop, x2, yBot);
    CRGBA color(0, 0, 0, 160);
    CSprite2d::DrawRect(r, color);
}

static std::atomic<int> g_touchLogs{0};
static void OnTouch(int actionType, int trackNum, int x, int y)
{
    if (g_touchLogs.fetch_add(1) >= 80) return;
    char b[160];
    snprintf(b, sizeof(b), "TOQUE accion=%d dedo=%d x=%d y=%d", actionType, trackNum, x, y);
    Log(b);
}

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    HOOK(CTimer__Update, CTimer::Update);
    Events::drawingEvent += OnDraw;
    Events::touchScreenEvent += OnTouch;
    Log("v0.6.0 musica posicional + prueba de pantalla");
    std::thread(PlayerThread).detach();
}
