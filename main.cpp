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

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.7.0, Javi)

static const char* kBaseDir = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa";
static std::atomic<float> g_volume{0.6f};   // volumen por distancia
static std::atomic<float> g_pan{0.0f};
static std::atomic<float> g_userVol{1.0f};  // volumen de los botones
static std::atomic<int> g_cmd{0};           // 1=siguiente 2=anterior 3=pausa/play
static std::atomic<bool> g_paused{false};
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

// ---------- RADIO FLOTANTE ----------
enum { BTN_PREV = 0, BTN_PAUSE, BTN_NEXT, BTN_VOLDOWN, BTN_VOLUP, BTN_COUNT };

struct Box { float l, t, r, b; };
static Box g_panel;
static Box g_btn[BTN_COUNT];
static Box g_volBar;
static int g_flashBtn = -1;
static long long g_flashUntil = 0;
static long long g_lastPress = 0;

static long long NowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void Layout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    float pw = W * 0.28f;
    float ph = H * 0.17f;
    float px = W * 0.5f - pw * 0.5f;
    float py = H * 0.03f;
    g_panel = { px, py, px + pw, py + ph };

    float m = pw * 0.03f;
    float bw = (pw - m * (BTN_COUNT + 1)) / BTN_COUNT;
    float bt = py + ph * 0.10f;
    float bb = bt + ph * 0.55f;
    for (int i = 0; i < BTN_COUNT; i++)
    {
        float l = px + m + i * (bw + m);
        g_btn[i] = { l, bt, l + bw, bb };
    }
    g_volBar = { px + m, py + ph * 0.78f, px + pw - m, py + ph * 0.88f };
}

static void FillBox(float l, float t, float r, float b, const CRGBA& c)
{
    CRect rc(l, t, r, b);
    CSprite2d::DrawRect(rc, c);
}

static void FillBox(const Box& bx, const CRGBA& c) { FillBox(bx.l, bx.t, bx.r, bx.b, c); }

// triangulo hecho con 5 tiras: dir=+1 apunta a la derecha, -1 a la izquierda; s = ancho total
static void Wedge(float cx, float cy, float s, int dir, const CRGBA& c)
{
    for (int j = 0; j < 5; j++)
    {
        float factor = (dir > 0) ? (1.0f - 0.2f * j) : (0.2f + 0.2f * j);
        float hh = s * 0.5f * factor;
        float x0 = cx - s * 0.5f + j * s * 0.2f;
        FillBox(x0, cy - hh, x0 + s * 0.2f, cy + hh, c);
    }
}

static void DrawIcon(int i, const Box& b, const CRGBA& w)
{
    float cx = (b.l + b.r) * 0.5f, cy = (b.t + b.b) * 0.5f;
    float s = (b.b - b.t) * 0.55f;
    if (s > (b.r - b.l) * 0.55f) s = (b.r - b.l) * 0.55f;

    switch (i)
    {
    case BTN_PREV:
        FillBox(cx - s * 0.5f, cy - s * 0.5f, cx - s * 0.36f, cy + s * 0.5f, w);
        Wedge(cx + s * 0.07f, cy, s * 0.8f, -1, w);
        break;
    case BTN_NEXT:
        Wedge(cx - s * 0.07f, cy, s * 0.8f, +1, w);
        FillBox(cx + s * 0.36f, cy - s * 0.5f, cx + s * 0.5f, cy + s * 0.5f, w);
        break;
    case BTN_PAUSE:
        if (g_paused.load())
            Wedge(cx, cy, s * 0.9f, +1, w);
        else
        {
            FillBox(cx - s * 0.30f, cy - s * 0.5f, cx - s * 0.10f, cy + s * 0.5f, w);
            FillBox(cx + s * 0.10f, cy - s * 0.5f, cx + s * 0.30f, cy + s * 0.5f, w);
        }
        break;
    case BTN_VOLDOWN:
        FillBox(cx - s * 0.4f, cy - s * 0.07f, cx + s * 0.4f, cy + s * 0.07f, w);
        break;
    case BTN_VOLUP:
        FillBox(cx - s * 0.4f, cy - s * 0.07f, cx + s * 0.4f, cy + s * 0.07f, w);
        FillBox(cx - s * 0.07f, cy - s * 0.4f, cx + s * 0.07f, cy + s * 0.4f, w);
        break;
    }
}

static void OnDraw()
{
    static bool sizeLogged = false;
    if (!sizeLogged)
    {
        sizeLogged = true;
        char b[120];
        snprintf(b, sizeof(b), "PANTALLA %d x %d", (int)RsGlobal.maximumWidth, (int)RsGlobal.maximumHeight);
        Log(b);
    }

    if (!g_inVeh) return;

    Layout();
    long long now = NowMs();

    CRGBA bg(0, 0, 0, 170);
    CRGBA btnC(45, 45, 45, 225);
    CRGBA flashC(200, 200, 200, 235);
    CRGBA white(255, 255, 255, 255);
    CRGBA barBg(70, 70, 70, 210);
    CRGBA barFill(80, 200, 120, 255);

    FillBox(g_panel, bg);
    for (int i = 0; i < BTN_COUNT; i++)
    {
        bool flash = (g_flashBtn == i && now < g_flashUntil);
        FillBox(g_btn[i], flash ? flashC : btnC);
        DrawIcon(i, g_btn[i], flash ? CRGBA(0, 0, 0, 255) : white);
    }

    FillBox(g_volBar, barBg);
    float frac = g_userVol.load() / kUserVolMax;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    FillBox(g_volBar.l, g_volBar.t, g_volBar.l + (g_volBar.r - g_volBar.l) * frac, g_volBar.b, barFill);
}

static std::atomic<int> g_touchLogs{0};

static void OnTouch(int actionType, int trackNum, int x, int y)
{
    // log corto: solo toques que no son "mover" (accion 3)
    if (actionType != 3 && g_touchLogs.fetch_add(1) < 60)
    {
        char b[160];
        snprintf(b, sizeof(b), "TOQUE accion=%d dedo=%d x=%d y=%d", actionType, trackNum, x, y);
        Log(b);
    }

    if (!g_inVeh) return;
    if (actionType != 2) return;   // 2 = el dedo toca la pantalla

    long long now = NowMs();
    if (now - g_lastPress < 250) return;

    Layout();
    float fx = (float)x, fy = (float)y;
    for (int i = 0; i < BTN_COUNT; i++)
    {
        const Box& bx = g_btn[i];
        if (fx >= bx.l && fx <= bx.r && fy >= bx.t && fy <= bx.b)
        {
            g_lastPress = now;
            g_flashBtn = i;
            g_flashUntil = now + 150;
            if (i == BTN_PREV) g_cmd = 2;
            else if (i == BTN_NEXT) g_cmd = 1;
            else if (i == BTN_PAUSE) g_cmd = 3;
            else if (i == BTN_VOLDOWN)
            {
                float v = g_userVol.load() - kUserVolStep;
                g_userVol = v < 0.0f ? 0.0f : v;
            }
            else if (i == BTN_VOLUP)
            {
                float v = g_userVol.load() + kUserVolStep;
                g_userVol = v > kUserVolMax ? kUserVolMax : v;
            }
            char b[80];
            snprintf(b, sizeof(b), "RADIO boton=%d vol=%.1f", i, g_userVol.load());
            Log(b);
            return;
        }
    }
}

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    HOOK(CTimer__Update, CTimer::Update);
    Events::drawHudEvent += OnDraw;
    Events::touchScreenEvent += OnTouch;
    Log("v0.7.0 radio flotante");
    std::thread(PlayerThread).detach();
}
