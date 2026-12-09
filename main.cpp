#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <aml-psdk/game_sa/base/Timer.h>
#include <aml-psdk/game_sa/entity/PlayerPed.h>
#include <aml-psdk/game_sa/entity/Vehicle.h>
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

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.9.2, Javi)

static const char* kBaseDir =
    "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";

// Volumen que usan los botones - y +. Siempre refleja el carro activo.
static std::atomic<float> g_userVol{1.0f};
static std::atomic<int> g_cmd{0}; // 1=siguiente, 2=anterior, 3=pausa/play
static std::atomic<bool> g_paused{false};
static std::atomic<bool> g_inVeh{false};

// true cuando el juego está en pausa (menú o mapa).
static std::atomic<bool> g_gamePaused{false};

// true cuando la radio debe dibujarse y aceptar toques.
static std::atomic<bool> g_showRadio{false};

// false: la radio queda visible al bajarte mientras el carro siga vivo.
// true: la radio solo se ve cuando estás dentro del carro.
static const bool kHideRadioOnFoot = false;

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

// Un Track representa el reproductor independiente de un vehículo.
struct Track
{
    void* veh = nullptr;
    ma_sound snd;
    bool loaded = false;
    bool paused = true;
    bool autoPaused = false; // pausado por el menú/mapa, no por el usuario
    bool dead = false;
    bool goPrev = false;
    int cur = -1;
    ma_uint64 pausedCursor = 0;
    std::vector<int> history;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vol = 0.0f, pan = 0.0f;
    float userVol = 1.0f; // volumen propio de este carro
};

static std::list<Track*> g_tracks;
static std::mutex g_mtx;
static Track* g_active = nullptr;
static Track* g_lastActive = nullptr;
static int g_frame = 0;

static const float kBaseVol = 0.6f;
static const float kNearDist = 4.0f;
static const float kFarDist = 45.0f;
static const float kTrunkBack = 2.5f;
static const float kPanFull = 8.0f;
static const float kPanMax = 0.9f;

static void PauseTrack(Track* t)
{
    if (!t || !t->loaded || t->paused) return;

    // Guardar la posición antes de detener el sonido.
    ma_sound_get_cursor_in_pcm_frames(&t->snd, &t->pausedCursor);
    ma_sound_stop(&t->snd);
    t->paused = true;
}

static void ResumeTrack(Track* t)
{
    if (!t || !t->loaded || !t->paused) return;

    // Restaurar la posición y continuar desde donde quedó.
    ma_sound_seek_to_pcm_frame(&t->snd, t->pausedCursor);
    ma_sound_start(&t->snd);
    t->paused = false;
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

    std::vector<std::string> songs =
        ListSongs(std::string(kBaseDir) + "/Music");

    Log("Canciones encontradas: " + std::to_string(songs.size()));

    if (songs.empty())
    {
        Log("No hay canciones en la carpeta Music.");
        ma_engine_uninit(&engine);
        return;
    }

    std::mt19937 rng(std::random_device{}());

    while (true)
    {
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            int cmd = g_cmd.exchange(0);
            bool gamePaused = g_gamePaused.load();

            for (auto it = g_tracks.begin(); it != g_tracks.end();)
            {
                Track* t = *it;

                if (t->dead)
                {
                    if (t->loaded)
                    {
                        ma_sound_stop(&t->snd);
                        ma_sound_uninit(&t->snd);
                    }

                    if (t == g_active) g_active = nullptr;
                    if (t == g_lastActive) g_lastActive = nullptr;

                    delete t;
                    it = g_tracks.erase(it);
                    Log("Reproductor eliminado: vehículo destruido.");
                    continue;
                }

                // Menú o mapa abierto: se pausa donde está y no se toca nada más.
                if (gamePaused)
                {
                    if (t->loaded && !t->paused)
                    {
                        PauseTrack(t);
                        t->autoPaused = true;
                    }
                    ++it;
                    continue;
                }

                // Se cerró el menú o mapa: continúa desde el mismo punto.
                if (t->autoPaused)
                {
                    t->autoPaused = false;
                    ResumeTrack(t);
                }

                bool skip = false;

                if (t == g_active && cmd != 0)
                {
                    if (cmd == 3)
                    {
                        if (t->paused) ResumeTrack(t);
                        else PauseTrack(t);
                    }
                    else if (cmd == 1 || cmd == 2)
                    {
                        skip = true;
                        t->goPrev = (cmd == 2);
                        t->paused = false;
                        t->pausedCursor = 0;
                    }
                }

                if (t->loaded &&
                    (skip || (!t->paused && ma_sound_at_end(&t->snd))))
                {
                    ma_sound_uninit(&t->snd);
                    t->loaded = false;
                    t->pausedCursor = 0;
                }

                if (!t->loaded)
                {
                    int idx = 0;

                    if (t->goPrev && !t->history.empty())
                    {
                        idx = t->history.back();
                        t->history.pop_back();
                    }
                    else
                    {
                        idx = (int)(rng() % songs.size());

                        if (songs.size() > 1 && idx == t->cur)
                            idx = (idx + 1) % (int)songs.size();

                        if (t->cur >= 0)
                        {
                            t->history.push_back(t->cur);
                            if (t->history.size() > 50)
                                t->history.erase(t->history.begin());
                        }
                    }

                    t->goPrev = false;
                    t->cur = idx;

                    if (ma_sound_init_from_file(
                            &engine,
                            songs[idx].c_str(),
                            MA_SOUND_FLAG_STREAM,
                            NULL,
                            NULL,
                            &t->snd) != MA_SUCCESS)
                    {
                        Log("No se pudo abrir: " + songs[idx]);
                        t->dead = true;
                    }
                    else
                    {
                        t->loaded = true;
                        t->pausedCursor = 0;
                        Log("Canción cargada: " + songs[idx]);

                        // Los Tracks nuevos comienzan pausados.
                        if (!t->paused)
                            ma_sound_start(&t->snd);
                    }
                }

                if (t->loaded)
                {
                    // Cada carro usa SU propio volumen.
                    ma_sound_set_volume(&t->snd, t->vol * t->userVol);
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

    if (++g_frame % 2 != 0)
        return;

    CVehicle* veh = FindPlayerVehicle(-1, false);
    CVector p = FindPlayerCoors(-1);

    std::lock_guard<std::mutex> lk(g_mtx);

    // Si CUALQUIER carro con reproductor explota (estés dentro o no),
    // se marca para que el hilo de audio apague su música.
    for (Track* x : g_tracks)
    {
        if (x->dead || !x->veh) continue;

        CVehicle* v = (CVehicle*)x->veh;
        if (v->m_fHealth <= 0.0f)
        {
            x->dead = true;
            Log("Vehículo destruido: música apagada.");
        }
    }

    // Un carro destruido no vuelve a crear reproductor.
    if (veh && veh->m_fHealth <= 0.0f)
        veh = nullptr;

    if (veh)
    {
        CPlaceable* plc = reinterpret_cast<CPlaceable*>(veh);
        CVector vp = plc->GetPosition();
        CVector fw = plc->GetForward();

        Track* t = nullptr;

        for (Track* x : g_tracks)
        {
            if (x->veh == (void*)veh)
            {
                t = x;
                break;
            }
        }

        if (!t)
        {
            // Solo los carros nuevos empiezan en pausa.
            t = new Track();
            t->veh = (void*)veh;
            g_tracks.push_back(t);
            Log("Nuevo vehículo: reproductor creado en pausa.");
        }

        // Al subirte NO se pausa: si ya sonaba, sigue sonando.
        bool enteringThisVehicle = (g_active != t);

        if (enteringThisVehicle)
        {
            // Los botones empiezan desde el volumen de ESTE carro.
            g_userVol.store(t->userVol);
            Log("Entrada/cambio de vehículo.");
        }

        // Los botones - y + solo modifican el volumen del carro activo.
        t->userVol = g_userVol.load();

        t->x = vp.x - fw.x * kTrunkBack;
        t->y = vp.y - fw.y * kTrunkBack;
        t->z = vp.z - fw.z * kTrunkBack;
        t->vol = kBaseVol;
        t->pan = 0.0f;

        g_active = t;
        g_lastActive = t;

        if (!g_inVeh.exchange(true))
            Log("SUBISTE al vehículo.");
    }
    else
    {
        g_active = nullptr;

        if (g_inVeh.exchange(false))
            Log("BAJASTE del vehículo.");
    }

    // La radio solo se muestra si hay un carro vivo con música.
    bool show = false;

    if (g_active && !g_active->dead)
        show = true;
    else if (!kHideRadioOnFoot && g_lastActive && !g_lastActive->dead)
        show = true;

    g_showRadio.store(show);

    CPlaceable* cam = reinterpret_cast<CPlaceable*>(&TheCamera);
    CVector right = cam->GetRight();
    float rlen = sqrtf(right.x * right.x + right.y * right.y);

    for (Track* t : g_tracks)
    {
        if (t == g_active || t->dead)
            continue;

        float dx = p.x - t->x;
        float dy = p.y - t->y;
        float dz = p.z - t->z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);

        float f;

        if (d <= kNearDist)
            f = 1.0f;
        else if (d >= kFarDist)
            f = 0.0f;
        else
        {
            f = 1.0f - (d - kNearDist) / (kFarDist - kNearDist);
            f = f * f;
        }

        t->vol = kBaseVol * f;

        float pan = 0.0f;
        float tx = t->x - p.x;
        float ty = t->y - p.y;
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

// Menú de pausa o mapa abierto / cerrado.
static void OnUserPause()
{
    g_gamePaused.store(true);
    Log("Juego en pausa: música pausada.");
}

static void OnUserResume()
{
    g_gamePaused.store(false);
    Log("Juego reanudado: música continúa.");
}

// Panel flotante.
#include "radio.h"

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");

    LoadPanelSettings();

    HOOK(CTimer__Update, CTimer::Update);
    Events::drawHudEvent += OnDraw;
    Events::touchScreenEvent += OnTouch;
    Events::userPauseEvent += OnUserPause;
    Events::userResumeEvent += OnUserResume;

    Log("v0.9.2: sigue sonando al subir, apaga al explotar, pausa con menu/mapa.");
    std::thread(PlayerThread).detach();
}
