// eq.h - Ecualizador de 3 barras bajo la radio, y radio oculta al bajar del carro.
// Se incluye en main.cpp DESPUES de radio.h y speaker.h. No cambia radio.h.
#pragma once

#include <cmath>

// ---------------- DATOS ----------------
static std::atomic<float> g_tone[3];          // dB: bajo, medio, agudo
static const float kToneMax = 12.0f;          // de -12 a +12
static const float kExtraGain = 1.35f;        // 35% mas fuerte
static bool g_eqOpen = false;
static int  g_eqDrag = -1;                    // barra que se esta moviendo
static int  g_eqFinger = -1;
static Box  g_eqBox, g_eqToggle, g_eqPreset[3], g_eqTrack[3];

// ---------------- SONIDO ----------------
struct ToneSlot
{
    void* node;
    float gain[3];
    float z[3][2][2];
};

static float ToneClip(float x)
{
    float a = fabsf(x);
    if (a <= 0.9f) return x;
    float y = 0.9f + 0.1f * tanhf((a - 0.9f) / 0.1f);
    return x < 0.0f ? -y : y;
}

// type: 0 = bajo (shelf 120 Hz), 1 = medio (pico 1 kHz), 2 = agudo (shelf 6 kHz)
static void ToneCoefs(int type, float db, float* c)
{
    float freq = (type == 0) ? 120.0f : (type == 1) ? 1000.0f : 6000.0f;
    float A = powf(10.0f, db / 40.0f);
    float w = 6.2831853f * freq / g_engSr;
    float cw = cosf(w), sw = sinf(w);
    float b0, b1, b2, a0, a1, a2;

    if (type == 1)
    {
        float al = sw / (2.0f * 0.8f);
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
    }

    tmp.assign(in[0], in[0] + (size_t)frames * ch);

    float c[3][5];
    float boost = 0.0f;
    for (int f = 0; f < 3; f++)
    {
        s->gain[f] += 0.3f * (g_tone[f].load() - s->gain[f]);
        ToneCoefs(f, s->gain[f], c[f]);
        if (s->gain[f] > boost) boost = s->gain[f];
    }

    // Baja un poco el nivel general cuando se sube una barra, para no distorsionar.
    float pre = kExtraGain * powf(10.0f, -boost * 0.5f / 20.0f);

    for (ma_uint32 i = 0; i < frames; i++)
    {
        for (ma_uint32 k = 0; k < ch && k < 2; k++)
        {
            float x = tmp[i * ch + k] * pre;

            for (int f = 0; f < 3; f++)
            {
                float y = c[f][0] * x + s->z[f][k][0];
                s->z[f][k][0] = c[f][1] * x - c[f][3] * y + s->z[f][k][1];
                s->z[f][k][1] = c[f][2] * x - c[f][4] * y;
                x = y;
            }

            tmp[i * ch + k] = ToneClip(x);   // evita que se rompa el sonido
        }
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
    fprintf(f, "%.1f %.1f %.1f\n", g_tone[0].load(), g_tone[1].load(), g_tone[2].load());
    fclose(f);
}

static void EqLoad()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicEQ.cfg", kBaseDir);
    FILE* f = fopen(path, "r");
    if (!f) return;
    float v[3];
    if (fscanf(f, "%f %f %f", &v[0], &v[1], &v[2]) == 3)
        for (int i = 0; i < 3; i++)
            g_tone[i] = fmaxf(-kToneMax, fminf(kToneMax, v[i]));
    fclose(f);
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

    for (int i = 0; i < 3; i++)
    {
        float x = g_eqBox.l + w * (0.02f + 0.325f * i);
        g_eqPreset[i] = { x, top + h * 0.04f, x + w * 0.31f, top + h * 0.25f };

        float y = top + h * (0.29f + 0.235f * i);
        g_eqTrack[i] = { g_eqBox.l + w * 0.25f, y, g_eqBox.l + w * 0.83f, y + h * 0.21f };
    }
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

// La musica sigue a cada carro, aunque otro lo maneje (por ejemplo, si te lo roban).
static void EqFollowCars()
{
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

    if (!g_eqOpen)
        return;

    float w = g_eqBox.r - g_eqBox.l;
    FillBox(g_eqBox, CRGBA(8, 12, 22, 225));

    static const char* preset[3] = { "NORMAL", "BAJO+", "MEDIO" };
    static const char* name[3] = { "BAJO", "MEDIO", "AGUDO" };

    for (int i = 0; i < 3; i++)
    {
        const Box& p = g_eqPreset[i];
        FillBox(p, CRGBA(25, 70, 130, 255));
        EqText(p.l + w * 0.05f, (p.t + p.b) * 0.5f, preset[i]);

        const Box& t = g_eqTrack[i];
        float cy = (t.t + t.b) * 0.5f;
        float v = g_tone[i].load();
        float mid = (t.l + t.r) * 0.5f;
        float knob = mid + (v / kToneMax) * (t.r - t.l) * 0.5f;

        FillBox(t.l, cy - 3.0f, t.r, cy + 3.0f, CRGBA(40, 55, 90, 255));
        FillBox(fminf(mid, knob), cy - 3.0f, fmaxf(mid, knob), cy + 3.0f,
                CRGBA(40, 150, 255, 255));
        FillCircle(knob, cy, (t.b - t.t) * 0.30f, CRGBA(170, 220, 255, 255));

        char val[12];
        snprintf(val, sizeof(val), "%+d", (int)lroundf(v));
        EqText(g_eqBox.l + w * 0.03f, cy, name[i]);
        EqText(g_eqBox.l + w * 0.88f, cy, val);
    }
}

static void EqSetFromX(int i, float x)
{
    const Box& t = g_eqTrack[i];
    float v = ((x - t.l) / (t.r - t.l) * 2.0f - 1.0f) * kToneMax;
    g_tone[i] = fmaxf(-kToneMax, fminf(kToneMax, v));
}

static void EqOnTouch(int action, int finger, int x, int y)
{
    if (!g_inVeh.load() || !RadioVisible())
    {
        g_dragging = g_resizing = false;
        g_touchId = g_eqDrag = g_eqFinger = -1;
        return;
    }

    float fx = (float)x, fy = (float)y;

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

        if (EqInside(g_eqToggle, fx, fy))
        {
            g_eqOpen = !g_eqOpen;
            return;
        }

        if (g_eqOpen && EqInside(g_eqBox, fx, fy))
        {
            static const float preset[3][3] = { {0, 0, 0}, {9, 0, 2}, {-2, 6, 0} };

            for (int i = 0; i < 3; i++)
            {
                if (EqInside(g_eqPreset[i], fx, fy))
                {
                    for (int k = 0; k < 3; k++) g_tone[k] = preset[i][k];
                    EqSave();
                }
                else if (EqInside(g_eqTrack[i], fx, fy))
                {
                    g_eqDrag = i;
                    g_eqFinger = finger;
                    EqSetFromX(i, fx);
                }
            }
            return;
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
    g_tapVtable.onProcess = EqProcess;
    Events::drawHudEvent += EqOnDraw;
    Events::touchScreenEvent += EqOnTouch;
}
