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
#include <algorithm>
#include <list>
#include <mutex>
#include <thread>
#include <chrono>
#include <random>
#include <atomic>
#include <cmath>
#include <dirent.h>
#include <strings.h>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.9.4, Javi)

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
        if (HasExt(n, ".mp3") || HasExt(n, ".wav") || HasExt(n, ".flac") || HasExt(n, ".ogg"))
            out.push_back(dir + "/" + n);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

// ===================== ECUALIZADOR REAL =====================
static const int kEqBands = 12;
static std::atomic<float> g_eq[kEqBands];
static ma_uint32 g_engCh = 2;
static float g_engSr = 44100.0f;
static const float kEqFloorDb = -75.0f; // sube si las barras se ven muy bajas
static const float kEqTopDb = -20.0f;   // baja si las barras se ven pegadas al tope

struct TapNode
{
    ma_node_base base;
    std::atomic<bool> active{false};
    std::atomic<float> trunkOpen{1.0f}; // 0 = cajuela cerrada, 1 = abierta
};

// Deja pasar el audio igual y, de paso, lo analiza por bandas.
static void TapProcess(ma_node* pNode, const float** ppIn, ma_uint32* pInCount,
                       float** ppOut, ma_uint32* pOutCount)
{
    TapNode* tn = (TapNode*)pNode;
    ma_uint32 frames = *pInCount < *pOutCount ? *pInCount : *pOutCount;
    ma_uint32 ch = g_engCh;
    if (ch == 0 || !ppIn[0] || !ppOut[0])
    {
        *pInCount = 0;
        *pOutCount = 0;
        return;
    }
    if (ppOut[0] != ppIn[0])
        memcpy(ppOut[0], ppIn[0], frames * ch * sizeof(float));
    *pInCount = frames;
    *pOutCount = frames;

    if (!tn->active.load(std::memory_order_relaxed))
        return;

    static const int N = 2048;
    static const float fr[kEqBands] =
        {60, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000};
    static float buf[N];
    static float win[N];
    static int pos = 0;
    static bool winInit = false;

    if (!winInit)
    {
        for (int i = 0; i < N; i++)
            win[i] = 0.5f - 0.5f * cosf(6.2831853f * i / (N - 1));
        winInit = true;
    }

    for (ma_uint32 i = 0; i < frames; i++)
    {
        float m = 0.0f;
        for (ma_uint32 c = 0; c < ch; c++)
            m += ppIn[0][i * ch + c];
        buf[pos] = (m / (float)ch) * win[pos];
        pos++;

        if (pos >= N)
        {
            pos = 0;
            for (int b = 0; b < kEqBands; b++)
            {
                float k = 2.0f * cosf(6.2831853f * fr[b] / g_engSr);
                float s1 = 0.0f, s2 = 0.0f;
                for (int n = 0; n < N; n++)
                {
                    float s0 = buf[n] + k * s1 - s2;
                    s2 = s1;
                    s1 = s0;
                }
                float mag = sqrtf(s1 * s1 + s2 * s2 - k * s1 * s2);
                float amp = 4.0f * mag / (float)N;
                float db = 20.0f * log10f(amp + 1e-7f);
                float v = (db - kEqFloorDb) / (kEqTopDb - kEqFloorDb);
                if (v < 0.0f) v = 0.0f;
                if (v > 1.0f) v = 1.0f;
                float old = g_eq[b].load();
                g_eq[b].store(v > old ? v : old * 0.80f + v * 0.20f);
            }
        }
    }
}

static ma_node_vtable g_tapVtable = { TapProcess, NULL, 1, 1, 0 };
// ============================================================

// ===================== INFO DE LA CANCION =====================
static std::mutex g_infoMtx;
static std::string g_infoTitle = "";
static std::string g_infoArtist = "";
static std::atomic<float> g_posSec{0.0f};
static std::atomic<float> g_lenSec{0.0f};

static std::string CleanText(const std::string& in)
{
    // La fuente del juego solo dibuja ASCII: se quitan acentos y simbolos raros.
    std::string o;
    for (unsigned char c : in)
        if (c >= 32 && c < 127) o += (char)c;
    size_t a = o.find_first_not_of(' ');
    size_t b = o.find_last_not_of(' ');
    if (a == std::string::npos) return "";
    return o.substr(a, b - a + 1);
}

// Saca titulo y artista del nombre del archivo.
// Si el nombre es "Artista - Titulo" los separa; si no, solo hay titulo.
static void BuildInfo(const std::string& path, std::string& title, std::string& artist)
{
    size_t s = path.find_last_of('/');
    std::string n = (s == std::string::npos) ? path : path.substr(s + 1);
    size_t d = n.find_last_of('.');
    if (d != std::string::npos) n.erase(d);
    size_t p = n.find("(MP3");
    if (p != std::string::npos) n.erase(p);
    n = CleanText(n);

    artist = "";
    title = n;
    size_t sep = n.find(" - ");
    if (sep != std::string::npos)
    {
        artist = CleanText(n.substr(0, sep));
        title = CleanText(n.substr(sep + 3));
    }
    if (title.empty()) title = "Sin titulo";
}
// ==============================================================

// Un Track representa el reproductor independiente de un vehículo.
struct Track
{
    void* veh = nullptr;
    ma_sound snd;
    TapNode tap;
    bool tapInit = false;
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

static const float kBaseVol = 1.0f;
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

// ===================== RUMBA CALLEJERA =====================
static const float kRumbaVolMin = 0.10f;
static const float kRumbaVolMax = 0.65f;

// Pone música a un carro estacionado del evento.
// Llamar solo desde el hilo del juego y sin tener g_mtx tomado.
static void RumbaAddCar(CVehicle* veh)
{
    if (!veh) return;

    static std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> vol(kRumbaVolMin, kRumbaVolMax);

    CPlaceable* plc = reinterpret_cast<CPlaceable*>(veh);
    CVector p = plc->GetPosition();
    CVector f = plc->GetForward();

    std::lock_guard<std::mutex> lk(g_mtx);
    for (Track* x : g_tracks)
        if (x->veh == (void*)veh) return;

    Track* t = new Track();
    t->veh = (void*)veh;
    t->paused = false;     // arranca sonando
    t->userVol = vol(rng); // independiente de tu carro
    t->x = p.x - f.x * kTrunkBack;
    t->y = p.y - f.y * kTrunkBack;
    t->z = p.z - f.z * kTrunkBack;
    g_tracks.push_back(t);
}

// Apaga la música. Llamar ANTES de que el juego borre el carro.
static void RumbaRemoveCar(CVehicle* veh)
{
    if (!veh) return;

    std::lock_guard<std::mutex> lk(g_mtx);
    for (Track* x : g_tracks)
    {
        if (x->veh == (void*)veh)
        {
            x->dead = true;
            x->veh = nullptr;
        }
    }
}
// ===========================================================

static void PlayerThread()
{
    std::this_thread::sleep_for(std::chrono::seconds(5));

    ma_engine engine;
    ma_result engineResult = MA_ERROR;
    while (engineResult != MA_SUCCESS)
    {
        engineResult = ma_engine_init(NULL, &engine);
        if (engineResult != MA_SUCCESS)
        {
            Log("ERROR: no se pudo iniciar el audio; nuevo intento en 3 segundos.");
            std::this_thread::sleep_for(std::chrono::seconds(3));
        }
    }
    Log("Audio iniciado.");

    g_engCh = ma_engine_get_channels(&engine);
    g_engSr = (float)ma_engine_get_sample_rate(&engine);
    if (g_engCh == 0) g_engCh = 2;
    if (!std::isfinite(g_engSr) || g_engSr < 8000.0f)
    {
        g_engSr = 44100.0f;
        Log("Audio: frecuencia no valida; se usa 44100 Hz para el analizador.");
    }

    const std::string musicDir = std::string(kBaseDir) + "/Music";
    std::vector<std::string> songs = ListSongs(musicDir);
    Log("Canciones encontradas: " + std::to_string(songs.size()));

    // No abandona el hilo si la carpeta aún está vacía: el usuario puede
    // copiar música después de iniciar el juego y el reproductor la detectará.
    auto nextSongScan = std::chrono::steady_clock::now();

    std::mt19937 rng(std::random_device{}());

    while (true)
    {
        if (songs.empty())
        {
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextSongScan)
            {
                songs = ListSongs(musicDir);
                Log("Reescaneo de Music: " + std::to_string(songs.size()) + " canciones.");
                nextSongScan = now + std::chrono::seconds(5);
            }
            if (songs.empty())
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                continue;
            }
        }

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
                    if (t->tapInit)
                    {
                        ma_node_uninit(&t->tap.base, NULL);
                        t->tapInit = false;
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

                    // Nodo del ecualizador (se crea una sola vez por carro).
                    if (!t->tapInit)
                    {
                        ma_uint32 ch = g_engCh;
                        ma_node_config nc = ma_node_config_init();
                        nc.vtable = &g_tapVtable;
                        nc.pInputChannels = &ch;
                        nc.pOutputChannels = &ch;
                        if (ma_node_init(ma_engine_get_node_graph(&engine),
                                         &nc, NULL, &t->tap.base) == MA_SUCCESS)
                        {
                            ma_node_attach_output_bus(
                                &t->tap.base, 0,
                                ma_engine_get_endpoint(&engine), 0);
                            t->tapInit = true;
                        }
                    }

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
                        // El sonido pasa por el nodo del ecualizador.
                        if (t->tapInit)
                            ma_node_attach_output_bus(&t->snd, 0,
                                                      &t->tap.base, 0);
                        // Los Tracks nuevos comienzan pausados.
                        if (!t->paused)
                            ma_sound_start(&t->snd);
                    }
                }

                // El carro activo (o el último, si estás a pie) alimenta las barras.
                if (t->tapInit)
                    t->tap.active.store(t == (g_active ? g_active : g_lastActive));

                if (t->loaded)
                {
                    // Cada carro usa SU propio volumen.
                    ma_sound_set_volume(&t->snd, t->vol * t->userVol);
                    ma_sound_set_pan(&t->snd, t->pan);
                }
                ++it;
            }

            g_paused = g_active ? g_active->paused : false;

            // Datos de la cancion que se muestran en la radio.
            {
                static Track* infoT = nullptr;
                static int infoCur = -2;
                Track* a = g_active ? g_active : g_lastActive;
                if (a && !a->dead && a->loaded && a->cur >= 0 &&
                    a->cur < (int)songs.size())
                {
                    if (a != infoT || a->cur != infoCur)
                    {
                        infoT = a;
                        infoCur = a->cur;
                        std::string ti, ar;
                        BuildInfo(songs[a->cur], ti, ar);
                        std::lock_guard<std::mutex> il(g_infoMtx);
                        g_infoTitle = ti;
                        g_infoArtist = ar;
                    }
                    ma_uint32 sr = 0;
                    ma_sound_get_data_format(&a->snd, NULL, NULL, &sr, NULL, 0);
                    ma_uint64 c = a->pausedCursor;
                    if (!a->paused)
                        ma_sound_get_cursor_in_pcm_frames(&a->snd, &c);
                    ma_uint64 len = 0;
                    ma_sound_get_length_in_pcm_frames(&a->snd, &len);
                    if (sr > 0)
                    {
                        g_posSec.store((float)c / (float)sr);
                        g_lenSec.store((float)len / (float)sr);
                    }
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

// Definida en speaker.h (parlante que late con el bajo).
static void SpeakerTick();
// Definida en rumba.h.
static void RumbaTick();

DECL_HOOKv(CTimer__Update)
{
    CTimer__Update();
    SpeakerTick();
    RumbaTick();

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
// Parlante que late con el bajo.
#include "speaker.h"
// Ecualizador y radio oculta a pie.
#include "eq.h"
// Estilos de radio.
#include "skins.h"
// Puntos del mapa y revision de funciones.
#include "eventos.h"
// Rumba callejera.
#include "rumba.h"

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    LoadPanelSettings();
    HOOK(CTimer__Update, CTimer::Update);
    EqInstall(); // registra el dibujo y los toques
    SkinsInstall();   // va DESPUES de EqInstall
    EventosInstall();
    RumbaInstall();
    Events::userPauseEvent += OnUserPause;
    Events::userResumeEvent += OnUserResume;
    Log("v0.10.1: cajuela, mas volumen, parlante.");
    std::thread(PlayerThread).detach();
}
