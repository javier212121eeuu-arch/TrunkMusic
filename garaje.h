// garaje.h - Botones para mover el parlante cuando estas en el garaje.
// Se incluye desde speaker.h. No cambia eq.h ni radio.h.
#pragma once

// ---------------- AJUSTES ----------------
static const float kGarX = 2429.5f;     // mismo punto de tu tuneo.csa
static const float kGarY = -2453.5f;
static const float kGarRadio = 6.0f;    // metros alrededor del punto
static const float kGarPaso = 0.05f;    // metros por cada toque
// -----------------------------------------

enum { GB_IZQ, GB_DER, GB_ADEL, GB_ATRAS, GB_SUBIR, GB_BAJAR,
       GB_OTRO, GB_GUARDAR, GB_TOTAL };

static const char* kGarNombre[GB_TOTAL] =
    { "IZQUIERDA", "DERECHA", "ADELANTE", "ATRAS", "SUBIR", "BAJAR",
      "OTRO", "GUARDAR" };

static Box  g_garAbrir;
static Box  g_garBtn[GB_TOTAL];
static bool g_garZona = false;
static bool g_garAbierto = false;
static int  g_garSel = 0;
static int  g_garMsg = 0;       // cuadros que se muestra "GUARDADO"

static bool GarDentro(const Box& b, float x, float y)
{
    return x >= b.l && x <= b.r && y >= b.t && y <= b.b;
}

static void GarLayout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    float bw = W * 0.13f, bh = H * 0.085f, gap = H * 0.012f;
    float x0 = W * 0.68f, y0 = H * 0.22f;

    g_garAbrir = { x0, y0 - bh - gap, x0 + bw * 2 + gap, y0 - gap };

    for (int i = 0; i < GB_TOTAL; i++)
    {
        float x = x0 + (i % 2) * (bw + gap);
        float y = y0 + (i / 2) * (bh + gap);
        g_garBtn[i] = { x, y, x + bw, y + bh };
    }
}

static void GarTexto(const Box& b, const char* s)
{
    float unit = (float)RsGlobal.maximumHeight / 448.0f;
    DrawText(b.l + (b.r - b.l) * 0.08f, (b.t + b.b) * 0.5f - 5.0f * unit,
             kSmallScale * unit * 0.60f, kSmallScale * unit,
             CRGBA(255, 255, 255, 255), s);
}

static void GarGuardar()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicSpeakers.cfg", kBaseDir);
    FILE* f = fopen(path, "w");
    if (!f) { Log("GARAJE: no se pudo guardar."); return; }

    for (int i = 0; i < g_spkCount; i++)
    {
        if (!g_spk[i].seen) continue;
        const SpkParams& p = g_spk[i].p;
        fprintf(f, "[%s]\ncarro=%d\nmarco=%d\ncono=%d\n", p.name, p.carro, p.marco, p.cono);
        fprintf(f, "lado=%.2f\natras=%.2f\naltura=%.2f\n", p.side, p.back, p.up);
        fprintf(f, "tamano=%.2f\nempuje=%.3f\neje=%.0f\n", p.size, p.push, p.axis);
        fprintf(f, "cono_lado=%.2f\ncono_atras=%.2f\ncono_altura=%.2f\n\n",
                p.cSide, p.cBack, p.cUp);
    }
    fclose(f);
    Log("GARAJE: posicion guardada.");
}

static void GarOnDraw()
{
    if (!g_garZona || g_gamePaused.load()) return;
    GarLayout();

    FillBox(g_garAbrir, CRGBA(40, 150, 255, 220));
    GarTexto(g_garAbrir, g_garAbierto ? "CERRAR" : "MOVER PARLANTE");
    if (!g_garAbierto) return;

    for (int i = 0; i < GB_TOTAL; i++)
    {
        FillBox(g_garBtn[i], CRGBA(20, 45, 90, 220));
        const char* s = kGarNombre[i];
        if (i == GB_OTRO && g_garSel < g_spkCount) s = g_spk[g_garSel].p.name;
        if (i == GB_GUARDAR && g_garMsg > 0) s = "GUARDADO";
        GarTexto(g_garBtn[i], s);
    }
}

static void GarOnTouch(int action, int finger, int x, int y)
{
    if (action != 2 || !g_garZona) return;   // 2 = toque nuevo
    GarLayout();
    float fx = (float)x, fy = (float)y;

    if (GarDentro(g_garAbrir, fx, fy)) { g_garAbierto = !g_garAbierto; return; }
    if (!g_garAbierto || g_spkCount == 0) return;
    if (g_garSel >= g_spkCount) g_garSel = 0;

    SpkParams& p = g_spk[g_garSel].p;

    for (int i = 0; i < GB_TOTAL; i++)
    {
        if (!GarDentro(g_garBtn[i], fx, fy)) continue;

        if (i == GB_IZQ)          p.side -= kGarPaso;
        else if (i == GB_DER)     p.side += kGarPaso;
        else if (i == GB_ADEL)    p.back -= kGarPaso;
        else if (i == GB_ATRAS)   p.back += kGarPaso;
        else if (i == GB_SUBIR)   p.up += kGarPaso;
        else if (i == GB_BAJAR)   p.up -= kGarPaso;
        else if (i == GB_OTRO)    g_garSel = (g_garSel + 1) % g_spkCount;
        else if (i == GB_GUARDAR) { GarGuardar(); g_garMsg = 60; }
        return;
    }
}

static void GarajeTick()
{
    static bool listo = false;
    if (!listo)
    {
        listo = true;
        Events::drawHudEvent += GarOnDraw;
        Events::touchScreenEvent += GarOnTouch;
        Log("GARAJE: listo.");
    }

    bool zona = false;
    if (g_inVeh.load() && g_cmValid)
    {
        float dx = g_cmCopy[12] - kGarX;
        float dy = g_cmCopy[13] - kGarY;
        zona = dx * dx + dy * dy < kGarRadio * kGarRadio;
    }
    g_garZona = zona;
    if (!zona) g_garAbierto = false;
    if (g_garMsg > 0) g_garMsg--;

    // Mientras editas, no se relee el archivo (para no borrar tus cambios).
    if (g_garAbierto) g_cfgTimer = 120;
}
