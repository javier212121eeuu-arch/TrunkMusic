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
#include <list>
#include <mutex>
#include <thread>
#include <chrono>
#include <random>
#include <atomic>
#include <cmath>
#include <dirent.h>
#include <strings.h>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.8.0, Javi)

static const char* kBaseDir = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";
static std::atomic<float> g_userVol{1.0f};  // volumen de los botones
static std::atomic<int> g_cmd{0};           // 1=siguiente 2=anterior 3=pausa/play
static std::atomic<bool> g_paused{false};   // estado del carro activo (para el icono)
static std::atomic<bool> g_inVeh{false};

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

// Un "Track" = la musica de UN carro
struct Track {
    void* veh = nullptr;
    ma_sound snd;
    bool loaded = false;
    bool paused = true;    // arranca en pausa
    bool dead = false;
    bool goPrev = false;
    int cur = -1;
    std::vector<int> history;
    float x = 0, y = 0, z = 0;   // donde esta su cajuela
    float vol = 0, pan = 0;
};

static std::list<Track*> g_tracks;
static std::mutex g_mtx;
static Track* g_active = nullptr;   // carro donde estas ahora
static Track* g_lastActive = nullptr;
static int g_frame = 0;

static const float kBaseVol = 0.6f;
static const float kNearDist = 4.0f;
static const float kFarDist = 45.0f;
static const float kTrunkBack = 2.5f;
static const float kPanFull = 8.0f;
static const float kPanMax = 0.9f;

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

    std::vector<std::string> songs = ListSongs(std::string(kBaseDir) + "/Music");
    Log("Canciones encontradas: " + std::to_string(songs.size()));
    if (songs.empty()) return;

    std::mt19937 rng(std::random_device{}());

    while (true)
    {
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            int cmd = g_cmd.exchange(0);

            for (auto it = g_tracks.begin(); it != g_tracks.end();)
            {
                Track* t = *it;
                if (t->dead)
                {
                    if (t->loaded) ma_sound_uninit(&t->snd);
                    if (t == g_active) g_active = nullptr;
                    if (t == g_lastActive) g_lastActive = nullptr;
                    delete t;
                    it = g_tracks.erase(it);
                    Log("Musica de un carro apagada (destruido)");
                    continue;
                }

                bool skip = false;
                if (t == g_active && cmd)
                {
                    if (cmd == 3)
                    {
                        t->paused = !t->paused;
                        if (t->loaded)
                        {
                            if (t->paused) ma_sound_stop(&t->snd);
                            else ma_sound_start(&t->snd);
                        }
                    }
                    else
                    {
                        skip = true;
                        t->goPrev = (cmd == 2);
                        t->paused = false;
                    }
                }

                if (t->loaded && (skip || ma_sound_at_end(&t->snd)))
                {
                    ma_sound_uninit(&t->snd);
                    t->loaded = false;
                }

                if (!t->loaded)
                {
                    int idx;
                    if (t->goPrev && !t->history.empty())
                    {
                        idx = t->history.back();
                        t->history.pop_back();
                    }
                    else
                    {
                        idx = (int)(rng() % songs.size());
                        if (songs.size() > 1 && idx == t->cur) idx = (idx + 1) % (int)songs.size();
                        if (t->cur >= 0)
                        {
                            t->history.push_back(t->cur);
                            if (t->history.size() > 50) t->history.erase(t->history.begin());
                        }
                    }
                    t->goPrev = false;
                    t->cur = idx;

                    if (ma_sound_init_from_file(&engine, songs[idx].c_str(), MA_SOUND_FLAG_STREAM, NULL, NULL, &t->snd) != MA_SUCCESS)
                    {
                        Log("No se pudo abrir: " + songs[idx]);
                        t->dead = true;
                    }
                    else
                    {
                        t->loaded = true;
                        Log("Reproduciendo: " + songs[idx]);
                        if (!t->paused) ma_sound_start(&t->snd);
                    }
                }

                if (t->loaded)
                {
                    ma_sound_set_volume(&t->snd, t->vol * g_userVol.load());
                    ma_sound_set_pan(&t->snd, t->pan);
                }
                ++it;
            }
            g_paused = g_active ? g_active->paused : false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

DECL_HOOKv(CTimer__Update)
{
    CTimer__Update();
    if (++g_frame % 2 != 0) return;

    CVehicle* veh = FindPlayerVehicle(-1, false);
    CVector p = FindPlayerCoors(-1);

    std::lock_guard<std::mutex> lk(g_mtx);

    if (veh)
    {
        CPlaceable* plc = reinterpret_cast<CPlaceable*>(veh);
        CVector vp = plc->GetPosition();
        CVector fw = plc->GetForward();

        Track* t = nullptr;
        for (Track* x : g_tracks) if (x->veh == (void*)veh) { t = x; break; }
        if (!t)
        {
            t = new Track();
            t->veh = (void*)veh;
            g_tracks.push_back(t);
            Log("Carro nuevo: su musica arranca en pausa");
        }
        t->x = vp.x - fw.x * kTrunkBack;
        t->y = vp.y - fw.y * kTrunkBack;
        t->z = vp.z - fw.z * kTrunkBack;
        t->vol = kBaseVol;
        t->pan = 0.0f;
        g_active = t;
        g_lastActive = t;

        // si el carro explota contigo adentro, se apaga su musica
        if (veh->m_fHealth <= 0.0f) t->dead = true;

        if (!g_inVeh)
        {
            g_inVeh = true;
            Log("SUBISTE al vehiculo");
        }
    }
    else
    {
        // justo al bajarte (o salir volando): revisa si el carro quedo destruido
        if (g_inVeh && g_lastActive)
        {
            CVehicle* lv = (CVehicle*)g_lastActive->veh;
            if (lv && lv->m_fHealth <= 0.0f) g_lastActive->dead = true;
        }
        g_active = nullptr;
        if (g_inVeh)
        {
            g_inVeh = false;
            Log("BAJASTE");
        }
    }

    CPlaceable* cam = reinterpret_cast<CPlaceable*>(&TheCamera);
    CVector right = cam->GetRight();
    float rlen = sqrtf(right.x * right.x + right.y * right.y);

    for (Track* t : g_tracks)
    {
        if (t == g_active) continue;

        float dx = p.x - t->x, dy = p.y - t->y, dz = p.z - t->z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        float f;
        if (d <= kNearDist) f = 1.0f;
        else if (d >= kFarDist) f = 0.0f;
        else { f = 1.0f - (d - kNearDist) / (kFarDist - kNearDist); f = f * f; }
        t->vol = kBaseVol * f;

        float pan = 0.0f;
        float tx = t->x - p.x, ty = t->y - p.y;
        float dxy = sqrtf(tx * tx + ty * ty);
        if (dxy > 0.1f && rlen > 0.01f)
        {
            pan = (tx * right.x + ty * right.y) / (dxy * rlen);
            float k = dxy / kPanFull;
            if (k > 1.0f) k = 1.0f;
            pan *= k * kPanMax;
        }
        t->pan = pan;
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
    Log("v0.8.0 musica independiente por carro");
    std::thread(PlayerThread).detach();
}
