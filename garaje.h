// garaje.h v2 - Poner, mover y quitar piezas en el carro.
// El boton sale cuando estas en el carro y DETENIDO (en cualquier sitio).
// La lista de piezas esta en TrunkMusicPiezas.cfg  (nombre=ID, una por linea).
#pragma once

static const float kGarPaso = 0.05f;   // metros por cada toque
static const int   kPiezaMax = 64;

enum { GB_IZQ, GB_DER, GB_ADEL, GB_ATRAS, GB_SUBIR, GB_BAJAR,
       GB_PIEZA, GB_PONER, GB_OTRO, GB_QUITAR, GB_TOTAL };

static const char* kGarNombre[GB_TOTAL] =
    { "IZQUIERDA", "DERECHA", "ADELANTE", "ATRAS", "SUBIR", "BAJAR",
      "PIEZA", "PONER", "OTRO", "QUITAR" };

struct Pieza { char nombre[24]; int id; };
static Pieza g_piezas[kPiezaMax];
static int   g_piezaN = 0;
static int   g_piezaSel = 0;

static Box  g_garAbrir;
static Box  g_garBtn[GB_TOTAL];
static bool g_garZona = false;
static bool g_garAbierto = false;
static int  g_garSel = 0;

static void PiezasLoad()
{
    char path[512];
    snprintf(path, sizeof(path), "%s/TrunkMusicPiezas.cfg", kBaseDir);
    FILE* f = fopen(path, "r");
    if (!f)
    {
        f = fopen(path, "w");
        if (f)
        {
            fprintf(f, "# nombre=ID del objeto\nparlante=2006\ncono=2940\n");
            for (int id = 1851; id <= 1882; id++) fprintf(f, "pieza%d=%d\n", id, id);
            fclose(f);
        }
        f = fopen(path, "r");
        if (!f) return;
    }

    g_piezaN = 0;
    g_piezaSel = 0;
    char line[100];
    while (g_piezaN < kPiezaMax && fgets(line, sizeof(line), f))
    {
        Pieza p;
        if (line[0] == '#') continue;
        if (sscanf(line, " %23[^=\r\n]=%d", p.nombre, &p.id) == 2 && p.id > 0 && p.id <= 20000)
            g_piezas[g_piezaN++] = p;
    }
    fclose(f);
    Log("GARAJE: piezas en la lista = " + std::to_string(g_piezaN));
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
}

// Selecciona la siguiente pieza puesta que se ve en este carro.
static void GarSiguiente()
{
    for (int n = 1; n <= g_spkCount; n++)
    {
        int i = (g_garSel + n) % g_spkCount;
        const SpkSlot& s = g_spk[i];
        if (s.seen && (s.p.carro == 0 || s.p.carro == g_spkCarModel)) { g_garSel = i; return; }
    }
}

static void GarPoner()
{
    if (g_piezaN == 0) return;

    // Reutiliza primero cualquier espacio retirado; solo amplia el contador si hace falta.
    int slot = -1;
    for (int i = 0; i < g_spkCount; i++)
    {
        if (!g_spk[i].seen)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
    {
        if (g_spkCount >= kSpkMax)
        {
            Log("GARAJE: limite de 8 piezas activas/registradas alcanzado.");
            return;
        }
        slot = g_spkCount++;
    }

    char nombre[32];
    for (int k = 1; ; k++)
    {
        snprintf(nombre, sizeof(nombre), "pieza_%d", k);
        bool usado = false;
        for (int i = 0; i < g_spkCount; i++)
            if (!strcmp(g_spk[i].p.name, nombre)) usado = true;
        if (!usado) break;
    }

    SpkSlot& s = g_spk[slot];
    s = SpkSlot();
    strcpy(s.p.name, nombre);
    s.p.marco = g_piezas[g_piezaSel].id;
    s.p.cono = 0;
    s.p.carro = g_spkCarModel > 0 ? g_spkCarModel : 0;
    s.seen = true;
    g_garSel = slot;
    GarGuardar();
}

static bool GarDentro(const Box& b, float x, float y)
{
    return x >= b.l && x <= b.r && y >= b.t && y <= b.b;
}

static void GarLayout()
{
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    float bw = W * 0.13f, bh = H * 0.08f, gap = H * 0.012f;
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

static void GarOnDraw()
{
    if (!g_garZona || g_gamePaused.load()) return;
    GarLayout();

    FillBox(g_garAbrir, CRGBA(40, 150, 255, 220));
    GarTexto(g_garAbrir, g_garAbierto ? "LISTO" : "GARAJE");
    if (!g_garAbierto) return;

    for (int i = 0; i < GB_TOTAL; i++)
    {
        FillBox(g_garBtn[i], CRGBA(20, 45, 90, 220));
        const char* s = kGarNombre[i];
        if (i == GB_PIEZA && g_piezaN > 0) s = g_piezas[g_piezaSel].nombre;
        if (i == GB_OTRO && g_garSel < g_spkCount) s = g_spk[g_garSel].p.name;
        GarTexto(g_garBtn[i], s);
    }
}

static void GarOnTouch(int action, int finger, int x, int y)
{
    if (action != 2 || !g_garZona) return;   // 2 = toque nuevo
    GarLayout();
    float fx = (float)x, fy = (float)y;

    if (GarDentro(g_garAbrir, fx, fy))
    {
        g_garAbierto = !g_garAbierto;
        if (g_garAbierto) PiezasLoad();
        return;
    }
    if (!g_garAbierto) return;

    for (int i = 0; i < GB_TOTAL; i++)
    {
        if (!GarDentro(g_garBtn[i], fx, fy)) continue;

        if (i == GB_PIEZA) { if (g_piezaN > 0) g_piezaSel = (g_piezaSel + 1) % g_piezaN; return; }
        if (i == GB_PONER) { GarPoner(); return; }
        if (g_spkCount == 0) return;
        if (g_garSel >= g_spkCount) g_garSel = 0;
        if (i == GB_OTRO) { GarSiguiente(); return; }

        SpkSlot& s = g_spk[g_garSel];
        if (!s.seen) return;

        if (i == GB_IZQ)         s.p.side -= kGarPaso;
        else if (i == GB_DER)    s.p.side += kGarPaso;
        else if (i == GB_ADEL)   s.p.back -= kGarPaso;
        else if (i == GB_ATRAS)  s.p.back += kGarPaso;
        else if (i == GB_SUBIR)  s.p.up += kGarPaso;
        else if (i == GB_BAJAR)  s.p.up -= kGarPaso;
        else if (i == GB_QUITAR) s.seen = false;

        GarGuardar();
        if (i == GB_QUITAR) GarSiguiente();
        return;
    }
}

static void GarajeTick()
{
    static bool listo = false;
    static float lx = 0.0f, ly = 0.0f;
    static int quieto = 0;

    if (!listo)
    {
        listo = true;
        Events::drawHudEvent += GarOnDraw;
        Events::touchScreenEvent += GarOnTouch;
        Log("GARAJE: v2 listo.");
    }

    bool zona = false;
    if (g_inVeh.load() && g_cmValid)
    {
        float dx = g_cmCopy[12] - lx, dy = g_cmCopy[13] - ly;
        lx = g_cmCopy[12];
        ly = g_cmCopy[13];
        if (dx * dx + dy * dy < 0.0004f) { if (quieto < 30) quieto++; }
        else quieto = 0;
        zona = quieto >= 30;
    }
    else quieto = 0;

    g_garZona = zona;
    if (!zona) g_garAbierto = false;

    // Mientras editas, no se relee el archivo.
    if (g_garAbierto) g_cfgTimer = 120;
}
