// eq.h - Ecualizador de 3 barras bajo la radio, boton de encendido con luz azul,
// sonido fuerte y claro, efecto cajuela (cerrada = suave, abierta = fuerte).
// Se incluye en main.cpp DESPUES de radio.h y speaker.h. No cambia radio.h.
//
// Cambios v3: graves controlados para que no ahoguen la musica.
#pragma once

#include <cmath>
#include <set>
#include <cctype>
#include <cstring>

// ---------------- DATOS ----------------
static std::atomic<float> g_tone[3];          // dB: bajo, medio, agudo
static const float kToneMax = 15.0f;          // de -15 a +15
static const float kExtraGain = 4.4f;         // pequeno aumento adicional de musica
static const float kBassBoost = 5.5f;         // un poco mas de golpe de graves
static const float kSubBoost = 4.2f;          // un poco mas de subgrave profundo
static const float kTrebleBoost = 1.8f;       // conserva ataque y detalle
static const float kVoiceBoost = 2.6f;        // evita que la musica pierda presencia
static const float kHarmDrive = 2.8f;         // armonicos mas notorios del bajo
static const float kHarmMix = 0.18f;          // mas cuerpo audible en equipos pequenos
static bool g_eqOpen = false;
static int  g_eqDrag = -1;                    // barra que se esta moviendo
static int  g_eqFinger = -1;
static Box  g_eqBox, g_eqToggle, g_eqPreset[3], g_eqTrack[3], g_reverbBox;
static std::atomic<bool> g_reverbOn{false};

// Un estilo puede mover los botones: pone g_btn y devuelve true.
static bool (*g_btnHook)() = nullptr;

// ---------------- CAJUELA ----------------
static const float kClosedGain = 0.80f;       // 80% con cajuela cerrada; 100% al abrirla
static const float kClosedCutoff = 2200.0f;   // Hz: con cajuela cerrada se oyen solo los graves/medios
static const int   kTrunkDoor = 1;            // 1 = cajuela (BOOT)

typedef float (*FnDoorRatio)(void*, unsigned int);
static FnDoorRatio g_doorRatio = nullptr;
static bool        g_doorTried = false;

// ---------------- BOTON DE ENCENDIDO Y LUZ ----------------
// Posicion del boton en coordenadas de tu PNG (1080 x 280).
// Para moverlo, cambia estos tres numeros.
static const float kPwrX = 1003.0f;
static const float kPwrY = 217.0f;
static const float kPwrR = 15.0f;             // radio del boton

static const long long kLongPressMs = 600;    // mantener para cambiar el efecto

static const int   kLightCount = 4;
static const char* kLightName[kLightCount] = { "RESPIRAR", "TITILAR", "CARGA", "BAJO" };

static bool      g_radioOn = true;
static int       g_lightFx = 0;
static Box       g_pwrBox;
static int       g_pwrFinger = -1;
static long long g_pwrStart = 0;
static long long g_labelUntil = 0;

// ---------------- SONIDO ----------------
struct ToneSlot
{
    void* node;
    float gain[3];
    float sub;         // ganancia suavizada del sub-bajo
    float z[5][2][2];  // bajo, medio, agudo, voces, sub-bajo
    float bl[2][2];    // filtro que saca el bajo para crear armonicos
    float bassCompLp[2]; // separacion de graves para compresion dinamica
    float bassEnv[2];    // envolvente del grave para controlar golpes
    float lp[2];       // filtro de cajuela cerrada
    float openS;       // apertura suavizada (0 cerrada, 1 abierta)
    float lim;         // ganancia del limitador
    float reverb[2][8192];
    int reverbPos;
};

static float ToneClip(float x)
{
    float a = fabsf(x);
    if (a <= 0.95f) return x;
    float y = 0.95f + 0.05f * tanhf((a - 0.95f) / 0.05f);
    return x < 0.0f ? -y : y;
}

// type: 0 = bajo (shelf 120 Hz), 1 = medio (pico 1 kHz),
//       2 = agudo (shelf 6 kHz), 3 = voces (pico 3 kHz),
//       4 = sub-bajo (pico 60 Hz)
static void ToneCoefs(int type, float db, float* c)
{
    float freq = (type == 0) ? 120.0f : (type == 1) ? 1000.0f
               : (type == 2) ? 6000.0f : (type == 3) ? 3000.0f : 60.0f;
    float A = powf(10.0f, db / 40.0f);
    float w = 6.2831853f * freq / g_engSr;
    float cw = cosf(w), sw = sinf(w);
    float b0, b1, b2, a0, a1, a2;

    if (type == 1 || type == 3 || type == 4)
    {
        float q = (type == 4) ? 0.9f : 0.8f;
        float al = sw / (2.0f * q);
        b0 = 1 + al * A;  b1 = -2 * cw;  b2 = 1 - al * A;
        a0 = 1 + al / A;  a1 = -2 * cw;  a2 = 1 - al / A;
    }
    else
    {
        float al = sw * 0.7071f;
        float k = 2.0f * sqrtf(A) * al;
        float s = (type == 0) ? 1.0f : -1.0f;
        b0 = A * ((A + 1) - s * (A - 1) * cw + k);
        b1 = s * 2 * A * ((A - 1) - s * (A + 1) * cw);
        b2 = A * ((A + 1) - s * (A - 1) * cw - k);
        a0 = (A + 1) + s * (A - 1) * cw + k;
        a1 = s * -2 * ((A - 1) + s * (A + 1) * cw);
        a2 = (A + 1) + s * (A - 1) * cw - k;
    }

    c[0] = b0 / a0; c[1] = b1 / a0; c[2] = b2 / a0;
    c[3] = a1 / a0; c[4] = a2 / a0;
}

// Filtra el audio y despues lo pasa al analizador (las barras muestran el cambio).
static void EqProcess(ma_node* node, const float** in, ma_uint32* inCount,
                      float** out, ma_uint32* outCount)
{
    static ToneSlot slots[32];
    static int nextSlot = 0;
    static std::vector<float> tmp;

    ma_uint32 frames = *inCount < *outCount ? *inCount : *outCount;
    ma_uint32 ch = g_engCh;

    ToneSlot* s = nullptr;
    for (int i = 0; i < 32; i++)
        if (slots[i].node == (void*)node) { s = &slots[i]; break; }

    if (!s)
    {
        s = &slots[nextSlot];
        nextSlot = (nextSlot + 1) % 32;
        memset(s, 0, sizeof(*s));
        s->node = (void*)node;
        s->openS = 1.0f;
        s->lim = 1.0f;
    }

    tmp.assign(in[0], in[0] + (size_t)frames * ch);

    float c[5][5];
    float maxBoost = 0.0f;
    for (int f = 0; f < 3; f++)
    {
        float fixedDb = (f == 0) ? kBassBoost : (f == 2) ? kTrebleBoost : 0.0f;
        float tgt = g_tone[f].load() + fixedDb;
        s->gain[f] += 0.3f * (tgt - s->gain[f]);
        ToneCoefs(f, s->gain[f], c[f]);
        maxBoost = fmaxf(maxBoost, fmaxf(0.0f, s->gain[f]));
    }
    ToneCoefs(3, kVoiceBoost, c[3]);

    // Sub-bajo: siempre un poco, y mas si subes la barra BAJO.
    float subTgt = kSubBoost + fmaxf(0.0f, g_tone[0].load()) * 0.4f;
    s->sub += 0.3f * (subTgt - s->sub);
    ToneCoefs(4, s->sub, c[4]);
    maxBoost = fmaxf(maxBoost, fmaxf(0.0f, s->sub));

    // No sumar los dB de bandas distintas: esa compensacion excesiva apagaba
    // toda la musica al subir MEDIOS, GRAVES y AGUDOS juntos.
    // Se usa el mayor realce como referencia y el limitador controla los picos.
    float pre = kExtraGain * powf(10.0f, -maxBoost * 0.12f / 20.0f);

    // Armonicos del bajo: hacen que el bajo se OIGA en bocinas de celular y audifonos.
    float aB = 1.0f - expf(-6.2831853f * 130.0f / g_engSr);
    float hmix = kHarmMix * (1.0f + fmaxf(0.0f, g_tone[0].load()) / kToneMax);

    // Cajuela: apertura de ESTE carro (la calcula EqFollowCars).
    TapNode* tn = (TapNode*)node;
    float openT = tn->trunkOpen.load();
    s->openS += 0.08f * (openT - s->openS);
    float op = s->openS;

    float trunkGain = kClosedGain + (1.0f - kClosedGain) * op;
    float cutoff = kClosedCutoff + (20000.0f - kClosedCutoff) * op * op;
    bool useLp = op < 0.97f;
    float lpA = 1.0f - expf(-6.2831853f * cutoff / g_engSr);
    const float limiterAttack = 1.0f - expf(-1.0f / (0.003f * g_engSr));
    const float limiterRelease = 1.0f - expf(-1.0f / (0.080f * g_engSr));

    for (ma_uint32 i = 0; i < frames; i++)
    {
        float v[2] = { 0.0f, 0.0f };
        float peak = 0.0f;

        for (ma_uint32 k = 0; k < ch && k < 2; k++)
        {
            float x = tmp[i * ch + k] * pre;

            // Saca el bajo, lo satura y lo suma (crea armonicos que si se escuchan).
            s->bl[k][0] += aB * (x - s->bl[k][0]);
            s->bl[k][1] += aB * (s->bl[k][0] - s->bl[k][1]);
            x += tanhf(s->bl[k][1] * kHarmDrive) * hmix;

            for (int f = 0; f < 5; f++)
            {
                float y = c[f][0] * x + s->z[f][k][0];
                s->z[f][k][0] = c[f][1] * x - c[f][3] * y + s->z[f][k][1];
                s->z[f][k][1] = c[f][2] * x - c[f][4] * y;
                x = y;
            }

            // Compresion dinamica SOLO en graves: conserva el golpe medio,
            // pero evita que los picos de subgrave tapen voces e instrumentos.
            const float bassA = 1.0f - expf(-6.2831853f * 115.0f / g_engSr);
            s->bassCompLp[k] += bassA * (x - s->bassCompLp[k]);
            float bass = s->bassCompLp[k];
            float absBass = fabsf(bass);
            const float attack = 1.0f - expf(-1.0f / (0.008f * g_engSr));
            const float releaseBass = 1.0f - expf(-1.0f / (0.150f * g_engSr));
            float envCoef = (absBass > s->bassEnv[k]) ? attack : releaseBass;
            s->bassEnv[k] += envCoef * (absBass - s->bassEnv[k]);
            float bassGain = 1.0f;
            const float threshold = 0.28f;
            if (s->bassEnv[k] > threshold)
            {
                float over = s->bassEnv[k] / threshold;
                bassGain = powf(over, -(1.0f - 1.0f / 2.2f));
                if (bassGain < 0.70f) bassGain = 0.70f;
            }
            x += bass * (bassGain - 1.0f);

            if (useLp)
            {
                s->lp[k] += lpA * (x - s->lp[k]);
                x = s->lp[k];
            }
            else
                s->lp[k] = x;

            // Reverberacion ligera por retardo; no altera el audio si esta apagada.
            int delay = (int)(g_engSr * 0.13f);
            if (delay < 1) delay = 1;
            if (delay > 8191) delay = 8191;
            int readPos = s->reverbPos - delay;
            if (readPos < 0) readPos += 8192;
            float echo = s->reverb[k][readPos];
            s->reverb[k][s->reverbPos] = x + echo * 0.30f;
            if (g_reverbOn.load(std::memory_order_relaxed))
                x += echo * 0.22f;

            v[k] = x;
            if (fabsf(x) > peak) peak = fabsf(x);
        }

        // Limitador con ataque y recuperacion rapidos: evita que el grave
        // mantenga todo el tema hundido despues de cada golpe.
        float targetLim = (peak > 0.95f) ? (0.95f / peak) : 1.0f;
        float limCoef = (targetLim < s->lim) ? limiterAttack : limiterRelease;
        s->lim += (targetLim - s->lim) * limCoef;

        for (ma_uint32 k = 0; k < ch && k < 2; k++)
            tmp[i * ch + k] = ToneClip(v[k] * s->lim) * trunkGain;
        s->reverbPos = (s->reverbPos + 1) & 8191;
    }

    const float* filtered[1] = { tmp.data() };
    TapProcess(node, filtered, inCount, out, outCount);
}

// ---------------- AJUSTE GUARDADO ----------------
static void EqSave()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicEQ.cfg", kBaseDir);
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%.1f %.1f %.1f %.3f %d\n", g_tone[0].load(), g_tone[1].load(), g_tone[2].load(), g_userVol.load(), g_reverbOn.load() ? 1 : 0);
    fclose(f);
}

static void EqLoad()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicEQ.cfg", kBaseDir);
    FILE* f = fopen(path, "r");
    if (!f) return;
    float v[3], volume = 1.0f;
    int reverb = 0;
    int n = fscanf(f, "%f %f %f %f %d", &v[0], &v[1], &v[2], &volume, &reverb);
    if (n >= 3)
        for (int i = 0; i < 3; i++)
            g_tone[i] = fmaxf(-kToneMax, fminf(kToneMax, v[i]));
    if (n >= 4)
        g_userVol = fmaxf(0.0f, fminf(1.0f, volume));
    if (n >= 5)
        g_reverbOn = (reverb != 0);
    fclose(f);
}

static void LightSave()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicLuz.cfg", kBaseDir);
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%d\n", g_lightFx);
    fclose(f);
}

static void LightLoad()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicLuz.cfg", kBaseDir);
    FILE* f = fopen(path, "r");
    if (!f) return;
    int v = 0;
    if (fscanf(f, "%d", &v) == 1 && v >= 0 && v < kLightCount)
        g_lightFx = v;
    fclose(f);
}

// ---------------- ENCENDIDO ----------------
static void PowerToggle()
{
    g_radioOn = !g_radioOn;

    // "Apagar" pausa la musica; "encender" la reanuda.
    bool wantPaused = !g_radioOn;
    if (g_paused.load() != wantPaused)
        g_cmd = 3;

    if (!g_radioOn)
        g_eqOpen = false;

    Log(g_radioOn ? "RADIO: encendida." : "RADIO: apagada.");
}

static void LightNext()
{
    g_lightFx = (g_lightFx + 1) % kLightCount;
    g_labelUntil = NowMs() + 1500;
    LightSave();

    char b[80];
    snprintf(b, sizeof(b), "LUZ: efecto %d (%s)", g_lightFx, kLightName[g_lightFx]);
    Log(b);
}

// ---------------- PANTALLA ----------------
static void EqLayout()
{
    Layout();

    float H = (float)RsGlobal.maximumHeight;
    float w = g_panel.r - g_panel.l;
    float h = w * 0.55f;                       // mismo ancho que la radio

    float top = g_panel.b + 4.0f;
    if (top + h > H) top = g_panel.t - h - 4.0f;
    g_eqBox = { g_panel.l, top, g_panel.r, top + h };

    // Boton EQ: sobre el boton azul de la radio (con zona de toque mas grande).
    g_eqToggle = SB(786.0f, 178.0f, 896.0f, 268.0f);

    // Boton de encendido (zona de toque).
    g_pwrBox = SB(kPwrX - 22.0f, kPwrY - 22.0f, kPwrX + 22.0f, kPwrY + 22.0f);

    for (int i = 0; i < 3; i++)
    {
        float x = g_eqBox.l + w * (0.02f + 0.325f * i);
        g_eqPreset[i] = { x, top + h * 0.03f, x + w * 0.31f, top + h * 0.20f };

        float y = top + h * (0.25f + 0.19f * i);
        g_eqTrack[i] = { g_eqBox.l + w * 0.25f, y, g_eqBox.l + w * 0.83f, y + h * 0.15f };
    }
    g_reverbBox = { g_eqBox.l + w * 0.30f, top + h * 0.83f,
                    g_eqBox.l + w * 0.70f, top + h * 0.97f };
}

static bool EqInside(const Box& b, float x, float y)
{
    return x >= b.l && x <= b.r && y >= b.t && y <= b.b;
}

static void EqText(float x, float cy, const char* s)
{
    float unit = ((float)RsGlobal.maximumHeight / 448.0f) * g_panelScale;
    DrawText(x, cy - 3.0f * unit, kSmallScale * unit * 0.62f, kSmallScale * unit,
             CRGBA(255, 255, 255, 255), s);
}

// Boton de encendido dibujado encima del circulo blanco de la imagen.
static void DrawPowerButton()
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;

    float cx = g_panel.l + kPwrX * sx;
    float cy = g_panel.t + kPwrY * ((g_panel.b - g_panel.t) / kSkinH);
    float r = kPwrR * sx;

    // Tapa el circulo blanco que viene pintado en la imagen.
    FillCircle(cx, cy, r * 1.25f, CRGBA(10, 14, 24, 255));

    CRGBA col = g_radioOn ? CRGBA(70, 175, 255, 255) : CRGBA(200, 50, 50, 255);

    // Aro con hueco arriba.
    for (int k = 0; k < 10; k++)
    {
        float ang = (130.0f + k * 31.0f) * 0.0174533f;
        float px = cx + cosf(ang) * r * 0.80f;
        float py = cy - sinf(ang) * r * 0.80f;
        float dr = r * 0.13f;
        if (dr < 1.6f) dr = 1.6f;
        FillCircle(px, py, dr, col);
    }

    // Barrita vertical del simbolo de encendido.
    float bw = r * 0.10f;
    if (bw < 1.2f) bw = 1.2f;
    FillBox(cx - bw, cy - r * 0.95f, cx + bw, cy - r * 0.10f, col);
}

// Nivel de brillo (0 a 1) para los efectos que no son "carga".
static float LightLevel(float t)
{
    if (g_lightFx == 0)   // respirar: sube y baja lento
        return 0.15f + 0.85f * (0.5f + 0.5f * sinf(t * 1.6f));

    if (g_lightFx == 1)   // titilar: prende y apaga lento
    {
        float v = sinf(t * 2.6f) * 3.0f + 0.5f;
        if (v < 0.0f) v = 0.0f;
        if (v > 1.0f) v = 1.0f;
        return 0.12f + 0.88f * v;
    }

    // bajo: brilla con el bajo de la musica
    float s = 0.0f;
    for (int i = 0; i < 3; i++) s += g_eq[i].load();
    s = (s / 3.0f) * 1.2f;
    if (s > 1.0f) s = 1.0f;
    return 0.15f + 0.85f * s;
}

static void DrawLightFrame()
{
    float sx = (g_panel.r - g_panel.l) / kSkinW;
    Box f = SB(5.0f, 5.0f, 1075.0f, 275.0f);

    float th = 3.0f * sx;
    if (th < 2.0f) th = 2.0f;

    float t = (float)(NowMs() % 3600000LL) / 1000.0f;

    if (g_lightFx != 2)
    {
        float lv = LightLevel(t);
        uint8_t aCore = (uint8_t)(lv * 235.0f);
        uint8_t aGlow = (uint8_t)(lv * 70.0f);

        // Brillo suave (mas grueso) y nucleo (mas fino).
        float gt = th * 2.4f;
        FillBox(f.l, f.t, f.r, f.t + gt, CRGBA(40, 150, 255, aGlow));
        FillBox(f.l, f.b - gt, f.r, f.b, CRGBA(40, 150, 255, aGlow));
        FillBox(f.l, f.t, f.l + gt, f.b, CRGBA(40, 150, 255, aGlow));
        FillBox(f.r - gt, f.t, f.r, f.b, CRGBA(40, 150, 255, aGlow));

        FillBox(f.l, f.t, f.r, f.t + th, CRGBA(60, 170, 255, aCore));
        FillBox(f.l, f.b - th, f.r, f.b, CRGBA(60, 170, 255, aCore));
        FillBox(f.l, f.t, f.l + th, f.b, CRGBA(60, 170, 255, aCore));
        FillBox(f.r - th, f.t, f.r, f.b, CRGBA(60, 170, 255, aCore));
        return;
    }

    // Carga: marco tenue y una luz que lo recorre.
    CRGBA dim(40, 150, 255, 40);
    FillBox(f.l, f.t, f.r, f.t + th, dim);
    FillBox(f.l, f.b - th, f.r, f.b, dim);
    FillBox(f.l, f.t, f.l + th, f.b, dim);
    FillBox(f.r - th, f.t, f.r, f.b, dim);

    float w = f.r - f.l;
    float h = f.b - f.t;
    float P = 2.0f * (w + h);
    float headS = fmodf(t * 0.40f, 1.0f) * P;
    float len = P * 0.22f;
    float st = th * 2.0f;

    for (float d = 0.0f; d < len; d += st)
    {
        float s = headS - d;
        if (s < 0.0f) s += P;

        float x, y;
        if (s < w)               { x = f.l + s;                 y = f.t; }
        else if (s < w + h)      { x = f.r;                     y = f.t + (s - w); }
        else if (s < 2 * w + h)  { x = f.r - (s - w - h);       y = f.b; }
        else                     { x = f.l;                     y = f.b - (s - 2 * w - h); }

        float a = 1.0f - d / len;
        FillBox(x - th, y - th, x + th, y + th, CRGBA(70, 175, 255, (uint8_t)(a * 255.0f)));
    }
}

typedef bool (*FnDoorBool)(void*, unsigned int);
static FnDoorBool g_doorClosed = nullptr;

// Diagnostico: lista en el log los simbolos del juego que tienen "Door" en el nombre.
static void EqScanSymbols()
{
    char line[600], path[400] = "";
    FILE* m = fopen("/proc/self/maps", "r");
    if (m)
    {
        while (fgets(line, sizeof(line), m))
        {
            char* p = strstr(line, "libGTASA.so");
            if (p)
            {
                char* s = strchr(line, '/');
                if (s) { strncpy(path, s, sizeof(path) - 1); char* nl = strchr(path, '\n'); if (nl) *nl = 0; }
                break;
            }
        }
        fclose(m);
    }

    if (!path[0]) { Log("SIM: no encontre la ruta de libGTASA.so"); return; }
    Log(std::string("SIM: leyendo ") + path);

    FILE* f = fopen(path, "rb");
    if (!f) { Log("SIM: no se pudo abrir la libreria"); return; }

    std::set<std::string> seen;
    std::vector<char> buf(1 << 20);
    std::string carry;
    size_t total = 0;

    while (seen.size() < 150 && total < (size_t)200 << 20)
    {
        size_t n = fread(buf.data(), 1, buf.size(), f);
        if (n == 0) break;
        total += n;

        std::string chunk = carry + std::string(buf.data(), n);
        size_t pos = 0;
        while ((pos = chunk.find("Door", pos)) != std::string::npos && seen.size() < 150)
        {
            size_t a = pos;
            while (a > 0 && (isalnum((unsigned char)chunk[a - 1]) || chunk[a - 1] == '_')) a--;
            size_t b = pos;
            while (b < chunk.size() && (isalnum((unsigned char)chunk[b]) || chunk[b] == '_')) b++;
            if (b < chunk.size() && chunk.compare(a, 2, "_Z") == 0 && b - a < 120)
                seen.insert(chunk.substr(a, b - a));
            pos = b;
        }
        carry = chunk.size() > 200 ? chunk.substr(chunk.size() - 200) : chunk;
    }
    fclose(f);

    for (auto& s : seen) Log("SIM: " + s);
    Log("SIM: fin de lista.");
}

// Busca la funcion del juego que dice cuanto esta abierta una puerta (0 a 1).
static void EqFindDoorFn()
{
    g_doorTried = true;

    static const char* names[] = {
        "_ZN11CAutomobile23GetDooorAngleOpenRatioEj",
        "_ZNK11CAutomobile23GetDooorAngleOpenRatioEj",
        "_ZN8CVehicle23GetDooorAngleOpenRatioEj",
        "_ZNK8CVehicle23GetDooorAngleOpenRatioEj",
        "_ZN11CAutomobile23GetDooorAngleOpenRatioE6eDoors",
        "_ZNK11CAutomobile23GetDooorAngleOpenRatioE6eDoors",
        "_ZN8CVehicle23GetDooorAngleOpenRatioE6eDoors",
        "_ZNK8CVehicle23GetDooorAngleOpenRatioE6eDoors",
    };

    for (const char* n : names)
    {
        g_doorRatio = (FnDoorRatio)FindGameSym(n, "CAutomobile_GetDooorAngleOpenRatio");
        if (g_doorRatio) { Log(std::string("CAJUELA: usando ") + n); break; }
    }

    if (!g_doorRatio)
    {
        static const char* n2[] = {
            "_ZN8CVehicle12IsDoorClosedE6eDoors", "_ZNK8CVehicle12IsDoorClosedE6eDoors",
            "_ZN8CVehicle12IsDoorClosedEj", "_ZNK8CVehicle12IsDoorClosedEj",
            "_ZN8CVehicle13IsDoorClosedUEj", "_ZN8CVehicle12IsDoorClosedUEj",
        };
        for (const char* n : n2)
        {
            g_doorClosed = (FnDoorBool)FindGameSym(n, "CVehicle_IsDoorClosed");
            if (g_doorClosed) { Log(std::string("CAJUELA: usando ") + n); break; }
        }
    }

    if (!g_doorRatio && !g_doorClosed)
    {
        Log("CAJUELA: NO se encontro ninguna funcion de puerta (sonido siempre fuerte). Buscando simbolos...");
        EqScanSymbols();
    }
}

// La musica sigue a cada carro y se ajusta segun la cajuela.
static void EqFollowCars()
{
    static int logCnt = 0;

    if (!g_doorTried) EqFindDoorFn();

    std::lock_guard<std::mutex> lk(g_mtx);

    for (Track* t : g_tracks)
    {
        if (t->dead || !t->veh) continue;

        CPlaceable* plc = reinterpret_cast<CPlaceable*>(t->veh);
        CVector vp = plc->GetPosition();
        CVector fw = plc->GetForward();

        t->x = vp.x - fw.x * kTrunkBack;
        t->y = vp.y - fw.y * kTrunkBack;
        t->z = vp.z - fw.z * kTrunkBack;

        float open = 1.0f;   // sin funcion: siempre fuerte
        float raw = 1.0f;

        if (g_doorClosed && !g_doorRatio)
        {
            raw = g_doorClosed(t->veh, (unsigned int)kTrunkDoor) ? 0.0f : 1.0f;
            open = raw;
        }
        else if (g_doorRatio)
        {
            raw = g_doorRatio(t->veh, (unsigned int)kTrunkDoor);
            if (!(raw >= 0.0f)) raw = 0.0f;           // por si sale NaN
            open = raw * 1.5f;                        // medio abierta ya suena fuerte
            if (open > 1.0f) open = 1.0f;
        }

        t->tap.trunkOpen.store(open);

        if (t == (g_active ? g_active : g_lastActive) && ++logCnt >= 120)
        {
            logCnt = 0;
            char b[100];
            snprintf(b, sizeof(b), "CAJUELA: apertura=%.2f", raw);
            Log(b);
        }
    }
}

static void EqOnDraw()
{
    if (!g_gamePaused.load())
        EqFollowCars();

    // A pie no se ve ni la radio ni el ecualizador; la musica sigue sonando.
    if (!g_inVeh.load() || !RadioVisible())
        return;

    OnDraw();
    EqLayout();

    FillBox(SB(808.0f, 192.0f, 882.0f, 232.0f),
            g_eqOpen ? CRGBA(40, 150, 255, 255) : CRGBA(20, 60, 120, 255));
    EqText(g_panel.l + (g_panel.r - g_panel.l) * 0.76f,
           (g_eqToggle.t + g_eqToggle.b) * 0.5f - 3.0f, "EQ");

    // Radio apagada: se oscurece todo el panel.
    if (!g_radioOn)
        FillBox(g_panel, CRGBA(0, 0, 0, 150));

    DrawPowerButton();

    if (g_radioOn)
        DrawLightFrame();

    // Nombre del efecto, un momento despues de cambiarlo.
    if (NowMs() < g_labelUntil)
        EqText(g_panel.l + (g_panel.r - g_panel.l) * 0.70f,
               g_panel.b + 10.0f, kLightName[g_lightFx]);

    if (!g_eqOpen)
        return;

    float w = g_eqBox.r - g_eqBox.l;
    FillBox(g_eqBox, CRGBA(8, 12, 22, 225));

    static const char* preset[3] = { "NORMAL", "BAJO+", "AGUDO+" };
    static const char* name[3] = { "MEDIOS", "GRAVES", "AGUDOS" };

    for (int i = 0; i < 3; i++)
    {
        const Box& p = g_eqPreset[i];
        FillBox(p, CRGBA(25, 70, 130, 255));
        EqText(p.l + w * 0.05f, (p.t + p.b) * 0.5f, preset[i]);

        const Box& t = g_eqTrack[i];
        float cy = (t.t + t.b) * 0.5f;
        float v = (i == 0) ? g_tone[1].load()
                          : (i == 1) ? g_tone[0].load() : g_tone[2].load();
        float norm = (v + 12.0f) / 24.0f;
        norm = fmaxf(0.0f, fminf(1.0f, norm));
        float knob = t.l + norm * (t.r - t.l);

        FillBox(t.l, cy - 3.0f, t.r, cy + 3.0f, CRGBA(40, 55, 90, 255));
        FillBox(t.l, cy - 3.0f, knob, cy + 3.0f, CRGBA(40, 150, 255, 255));
        FillCircle(knob, cy, (t.b - t.t) * 0.30f, CRGBA(170, 220, 255, 255));

        char val[16];
        snprintf(val, sizeof(val), "%+d dB", (int)lroundf(v));
        EqText(g_eqBox.l + w * 0.03f, cy, name[i]);
        EqText(g_eqBox.l + w * 0.85f, cy, val);
    }

    FillBox(g_reverbBox, g_reverbOn.load()
            ? CRGBA(40, 150, 255, 255) : CRGBA(25, 70, 130, 255));
    EqText(g_reverbBox.l + w * 0.08f,
           (g_reverbBox.t + g_reverbBox.b) * 0.5f,
           g_reverbOn.load() ? "REVERB: ACTIVADO" : "REVERB: DESACTIVADO");
}

static void EqSetFromX(int i, float x)
{
    const Box& t = g_eqTrack[i];
    float norm = (x - t.l) / (t.r - t.l);
    norm = fmaxf(0.0f, fminf(1.0f, norm));
    float db = -12.0f + norm * 24.0f;
    if (i == 0)
        g_tone[1] = db; // medios
    else if (i == 1)
        g_tone[0] = db; // graves
    else
        g_tone[2] = db; // agudos
}

// Botones cuando un estilo los movio de lugar (misma accion que en radio.h).
static void EqPressButton(int i)
{
    long long now = NowMs();
    if (now - g_lastPress < 250) return;

    g_lastPress = now;
    g_flashBtn = i;
    g_flashUntil = now + 150;

    if (i == BTN_PREV)        g_cmd = 2;
    else if (i == BTN_NEXT)   g_cmd = 1;
    else if (i == BTN_PAUSE)  g_cmd = 3;
    else if (i == BTN_VOLDOWN)
    {
        float v = g_userVol.load() - kUserVolStep;
        g_userVol = (v < 0.0f) ? 0.0f : v;
    }
    else if (i == BTN_VOLUP)
    {
        float v = g_userVol.load() + kUserVolStep;
        g_userVol = (v > kUserVolMax) ? kUserVolMax : v;
    }
}

static void EqOnTouch(int action, int finger, int x, int y)
{
    if (!g_inVeh.load() || !RadioVisible())
    {
        g_dragging = g_resizing = false;
        g_touchId = g_eqDrag = g_eqFinger = g_pwrFinger = -1;
        return;
    }

    float fx = (float)x, fy = (float)y;

    // Boton de encendido: toque corto = on/off, mantener = cambiar efecto.
    if (g_pwrFinger >= 0 && finger == g_pwrFinger)
    {
        if (action != 2 && action != 3)
        {
            long long held = NowMs() - g_pwrStart;
            g_pwrFinger = -1;

            if (held >= kLongPressMs)
            {
                if (g_radioOn) LightNext();
            }
            else
                PowerToggle();
        }
        return;
    }

    if (g_eqDrag >= 0 && finger == g_eqFinger)
    {
        if (action == 3 || action == 2)
            EqSetFromX(g_eqDrag, fx);
        else
        {
            g_eqDrag = g_eqFinger = -1;
            EqSave();
        }
        return;
    }

    if (action == 2)
    {
        EqLayout();
        bool moved = g_btnHook && g_btnHook();

        if (EqInside(g_pwrBox, fx, fy))
        {
            g_pwrFinger = finger;
            g_pwrStart = NowMs();
            return;
        }

        // Con la radio apagada, los botones y el EQ no responden.
        if (!g_radioOn)
        {
            if (EqInside(g_eqToggle, fx, fy))
                return;

            for (int i = 0; i < BTN_COUNT; i++)
                if (EqInside(g_btn[i], fx, fy))
                    return;
        }

        if (EqInside(g_eqToggle, fx, fy))
        {
            g_eqOpen = !g_eqOpen;
            return;
        }

        if (g_eqOpen && EqInside(g_eqBox, fx, fy))
        {
            // Presets rapidos: equilibrado, bajo con pegada y claridad.
            static const float preset[3][3] = { {0, 0, 0}, {5, -2, 2}, {1, 1, 5} };

            for (int i = 0; i < 3; i++)
            {
                if (EqInside(g_eqPreset[i], fx, fy))
                {
                    for (int k = 0; k < 3; k++) g_tone[k] = preset[i][k];
                    EqSave();
                    return;
                }
                if (EqInside(g_eqTrack[i], fx, fy))
                {
                    g_eqDrag = i;
                    g_eqFinger = finger;
                    EqSetFromX(i, fx);
                    return;
                }
            }
            if (EqInside(g_reverbBox, fx, fy))
            {
                g_reverbOn = !g_reverbOn.load();
                EqSave();
                return;
            }
            return;
        }

        if (moved && EqInside(g_panel, fx, fy))
        {
            for (int i = 0; i < BTN_COUNT; i++)
                if (EqInside(g_btn[i], fx, fy))
                {
                    EqPressButton(i);
                    return;
                }

            // Fuera de la esquina de tamano: solo mover el panel.
            bool corner = fx >= g_panel.r - (g_panel.r - g_panel.l) * 0.13f &&
                          fy >= g_panel.b - (g_panel.b - g_panel.t) * 0.16f;
            if (!corner)
            {
                g_dragging = true;
                g_resizing = false;
                g_touchId = finger;
                g_touchStartX = fx;
                g_touchStartY = fy;
                g_startPanelX = g_panelX;
                g_startPanelY = g_panelY;
                return;
            }
        }
    }

    // Que otro dedo (acelerador, etc.) no corte el arrastre de la radio.
    if (action != 2 && action != 3 && (g_dragging || g_resizing) && finger != g_touchId)
        return;

    OnTouch(action, finger, x, y);
}

static void EqInstall()
{
    EqLoad();
    LightLoad();
    g_tapVtable.onProcess = EqProcess;
    Events::drawHudEvent += EqOnDraw;
    Events::touchScreenEvent += EqOnTouch;
}
