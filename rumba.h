// rumba.h v3 - Rumba callejera: gente con vida (beben, bailan, fuman los hombres),
// borrachos, llegada al azar segun dia y hora, y sin desaparecer frente a ti.
// Se incluye en main.cpp DESPUES de eq.h y skins.h.
#pragma once
#include <ctime>

static const float kRumbaLejos = 120.0f;       // si te alejas, se quita
static const long long kRumbaPausa = 10000;    // pausa o app fuera mas de 10 s = quitar todo
static const long long kRumbaDados = 120000;   // tira los dados cada 2 minutos

enum { R_TRANQUILA = 0, R_FIESTA, R_EXHIBICION };

struct RCar { CVehicle* v; void* vt; int ref; };
struct RPed
{
    void* p; void* vt; int ref; int anim;
    bool mujer, borracho, pendiente;
    int fallos, rol;       // rol = lo que quiere hacer (beber, bailar...)
    bool camina;           // esta dando una vuelta
    float tx, ty;          // hacia donde camina
    long long proxMs;      // cuando decide caminar otra vez
    int copas, limite;
    long long animMs, estadoMs;
    float hx, hy, rumbo;   // lugar de origen y hacia donde mira
};
static std::vector<RCar> g_rCars;
static std::vector<RPed> g_rPeds;
static std::mt19937 g_rRng(std::random_device{}());

static bool g_rActiva = false, g_rPedida = false, g_rPolicia = false;
static float g_rAtencion = 0.0f, g_rRitmo = 1.0f, g_rX = 0.0f, g_rY = 0.0f;
static long long g_rPoliciaMs = 0, g_rPasoMs = 0, g_rAnimMs = 0, g_rCajuelaMs = 0;
static Box g_rBtn, g_rBar;

// ---------------- FUNCIONES DEL JUEGO ----------------
typedef void (*FnRReq)(int, int);
typedef void (*FnRLoad)(bool);
typedef CVehicle* (*FnRMakeCar)(int, CVector, unsigned char);
typedef void (*FnREnt)(void*);
typedef float (*FnRGround)(float, float);
typedef void (*FnRInt)(void*, int);
typedef void (*FnRBoot)(void*);
typedef void* (*FnRNew)(size_t);
typedef void (*FnRPedCtor)(void*, int, unsigned int);
typedef void (*FnRByte)(void*, unsigned char);
typedef int (*FnRGetRef)(void*);
typedef void* (*FnRFromRef)(int);
typedef int (*FnRBlockIdx)(const char*);
typedef void* (*FnRBlock)(const char*);
typedef void* (*FnRAnim)(const char*, const void*);
typedef void* (*FnRBlend)(void*, void*, int, float);
typedef void (*FnRIntOnly)(int);

static FnRReq rReq;
static FnRLoad rLoad;
static FnRMakeCar rMakeCar;
static FnREnt rAdd, rRemove, rRefs;
static FnRGround rGround;
static FnRInt rUpgrade, rRemap;
static FnRBoot rBoot;
static FnRNew rPedNew;
static FnRPedCtor rPedCtor;
static FnRByte rCreatedBy;
static FnRGetRef rVehRef, rPedRef;
static FnRFromRef rVehFrom, rPedFrom;
static FnRBlockIdx rBlockIdx;
static FnRBlock rBlock;
static FnRAnim rAnim;
static FnRBlend rBlend;
static FnRIntOnly rAddRef;
static uint8_t* rDia = nullptr;

template <class T> static void RSym(T& f, const char* name)
{
    f = (T)FindGameSym(name, name);
    if (!f) Log(std::string("RUMBA: FALTA ") + name);
}

static bool RumbaResolve()
{
    static bool tried = false, ok = false;
    if (tried) return ok;
    tried = true;

    RSym(rReq, "_ZN10CStreaming12RequestModelEii");
    RSym(rLoad, "_ZN10CStreaming22LoadAllRequestedModelsEb");
    RSym(rMakeCar, "_ZN8CCarCtrl18CreateCarForScriptEi7CVectorh");
    RSym(rAdd, "_ZN6CWorld3AddEP7CEntity");
    RSym(rRemove, "_ZN6CWorld6RemoveEP7CEntity");
    RSym(rRefs, "_ZN6CWorld32RemoveReferencesToDeletedObjectEP7CEntity");
    RSym(rGround, "_ZN6CWorld19FindGroundZForCoordEff");
    RSym(rUpgrade, "_ZN8CVehicle17AddVehicleUpgradeEi");
    RSym(rRemap, "_ZN8CVehicle8SetRemapEi");
    RSym(rBoot, "_ZN11CAutomobile7PopBootEv");
    RSym(rPedNew, "_ZN4CPednwEm");
    RSym(rPedCtor, "_ZN12CCivilianPedC1E8ePedTypej");
    RSym(rCreatedBy, "_ZN4CPed16SetCharCreatedByEh");
    RSym(rVehRef, "_ZN6CPools13GetVehicleRefEP8CVehicle");
    RSym(rVehFrom, "_ZN6CPools10GetVehicleEi");
    RSym(rPedRef, "_ZN6CPools9GetPedRefEP4CPed");
    RSym(rPedFrom, "_ZN6CPools6GetPedEi");
    RSym(rBlockIdx, "_ZN12CAnimManager22GetAnimationBlockIndexEPKc");
    RSym(rBlock, "_ZN12CAnimManager17GetAnimationBlockEPKc");
    RSym(rAnim, "_ZN12CAnimManager12GetAnimationEPKcPK10CAnimBlock");
    RSym(rBlend, "_ZN12CAnimManager14BlendAnimationEP7RpClumpP19CAnimBlendHierarchyif");
    RSym(rAddRef, "_ZN12CAnimManager15AddAnimBlockRefEi");
    rDia = (uint8_t*)FindGameSym("_ZN6CClock10CurrentDayE", "_ZN6CClock10CurrentDayE");

    // Rumba crea y destruye entidades. Sin referencias de pool y limpieza de referencias
    // del mundo no es seguro liberar peds/vehiculos: se desactiva en vez de arriesgar un crash.
    ok = rReq && rLoad && rMakeCar && rAdd && rRemove && rRefs &&
         rVehRef && rVehFrom && rPedRef && rPedFrom;
    return ok;
}

static void RModelo(int id) { rReq(id, 8); rLoad(false); }
static int RAzar(int n) { return (int)(g_rRng() % (unsigned)n); }

static float RSuelo(float x, float y, float z)
{
    if (!rGround) return z;
    float g = rGround(x, y);
    return fabsf(g - z) < 4.0f ? g + 1.0f : z;
}

// ---------------- ANIMACIONES ----------------
struct RAnimDef { const char* bloque; const char* nombre; };
enum { A_BAILE0 = 0, A_BAILE_F, A_BAILE_M, A_BEBER_H, A_BEBER_M, A_FUMAR,
       A_MIRAR, A_GRITAR, A_SALUDAR, A_COMER, A_BORRACHO,
       A_CHARLAR, A_MANOS, A_QUIETO, A_CAMINAR_H, A_CAMINAR_M, A_TOTAL };   // los ultimos 3: de repuesto (bloque PED)
static const RAnimDef kRAnims[A_TOTAL] = {
    { "DANCING", "dance_loop" },       // 0 bailar
    { "DANCING", "DAN_Loop_A" },       // 1 bailar (ella)
    { "DANCING", "DNCE_M_A" },         // 2 bailar (el)
    { "BAR", "dnk_stndM_loop" },       // 3 beber (hombre)
    { "BAR", "dnk_stndF_loop" },       // 4 beber (mujer)
    { "SMOKING", "M_smkstnd_loop" },   // 5 fumar (SOLO hombres)
    { "ON_LOOKERS", "lkaround_loop" }, // 6 mirar
    { "ON_LOOKERS", "shout_loop" },    // 7 gritar
    { "ON_LOOKERS", "wave_loop" },     // 8 saludar
    { "FOOD", "EAT_Burger" },          // 9 comer
    { "PED", "WALK_drunk" },           // 10 caminar borracho
    { "PED", "IDLE_chat" },            // 11 platicar (repuesto)
    { "PED", "handsup" },              // 12 manos arriba + vaiven (repuesto de bailar)
    { "PED", "idle_stance" },          // 13 parado (repuesto final)
    { "PED", "WALK_civi" },            // 14 caminar (hombre)
    { "PED", "woman_walknorm" },       // 15 caminar (mujer)
};

// Si el bloque de animaciones no carga, usa algo parecido del bloque PED (siempre cargado).
static int RRepuesto(int a)
{
    switch (a)
    {
        case A_BAILE0: case A_BAILE_F: case A_BAILE_M: return A_MANOS;
        case A_BEBER_H: case A_BEBER_M: case A_FUMAR: case A_COMER: return A_CHARLAR;
        case A_MIRAR: case A_GRITAR: case A_SALUDAR: return A_QUIETO;
        case A_CHARLAR: case A_MANOS: case A_CAMINAR_H: case A_CAMINAR_M: return A_QUIETO;
        default: return -1;
    }
}

static void RDiag(int a, const char* txt, bool ok = false)
{
    static bool fallo[A_TOTAL] = {}, bien[A_TOTAL] = {};
    if (a < 0 || a >= A_TOTAL) return;
    bool& dicho = ok ? bien[a] : fallo[a];
    if (dicho) return;
    dicho = true;
    Log(std::string("RUMBA: anim ") + kRAnims[a].bloque + "/" + kRAnims[a].nombre + " -> " + txt);
}

// Datos del bloque en el log (una vez por bloque) para saber por que no carga.
static void RDiagBloque(const char* nombre, int idx, void* block, const char* cuando)
{
    static std::string vistos;
    std::string clave = std::string(nombre) + cuando + ";";
    if (vistos.find(clave) != std::string::npos) return;
    vistos += clave;
    std::string hex;
    if (block)
    {
        char t[8];
        for (int i = 16; i < 40; i++) { snprintf(t, sizeof(t), "%02X ", ((uint8_t*)block)[i]); hex += t; }
    }
    Log(std::string("RUMBA: bloque ") + nombre + " idx=" + std::to_string(idx) +
        " id=" + std::to_string(25575 + idx) + " " + cuando + " bytes[16..39]=" + hex);
}

static void RAnimar(RPed& r)
{
    r.animMs = NowMs();
    r.pendiente = false;
    if (r.anim < 0 || r.anim >= A_TOTAL) return;
    if (!rBlockIdx || !rBlock || !rAnim || !rBlend) { RDiag(r.anim, "faltan funciones"); return; }
    const RAnimDef& d = kRAnims[r.anim];
    int idx = rBlockIdx(d.bloque);
    if (idx < 0) { RDiag(r.anim, "el bloque no existe"); return; }

    static int intentos[A_TOTAL] = {};
    static bool conRef[A_TOTAL] = {};
    void* block = rBlock(d.bloque);
    if (intentos[r.anim] < 4)
    {
        intentos[r.anim]++;
        RDiagBloque(d.bloque, idx, block, "antes");
        if (rAddRef && !conRef[r.anim]) { conRef[r.anim] = true; rAddRef(idx); } // que no lo descarguen
        RModelo(25575 + idx); // archivo IFP
        block = rBlock(d.bloque);
        RDiagBloque(d.bloque, idx, block, "despues");
    }

    void* clump = SpkRwObj(r.p);
    void* anim = (block && clump) ? rAnim(d.nombre, block) : nullptr;
    if (!anim)
    {
        RDiag(r.anim, !block ? "GetAnimationBlock devolvio 0"
                             : (!clump ? "el ped no tiene modelo 3D"
                                       : "no esta en el bloque / no cargo"));
        if (++r.fallos >= 4)
        {
            int rep = RRepuesto(r.anim);
            Log(std::string("RUMBA: ") + d.nombre + " no sirve, se usa repuesto " +
                (rep >= 0 ? kRAnims[rep].nombre : "ninguno"));
            r.anim = rep;
            r.fallos = 0;
            if (rep < 0) return;
        }
        r.pendiente = true; // reintento en 0.7 s
        return;
    }
    void* res = rBlend(clump, anim, 2, 4.0f); // 2 = en bucle
    r.fallos = 0;
    RDiag(r.anim, res ? "OK" : "BlendAnimation devolvio 0", true);
}

// Elige que hace cada quien. Las mujeres NUNCA fuman.
static int RElegirAnim(bool mujer, int tipo)
{
    int pBeber, pBailar, pExtra;
    if (tipo == R_FIESTA)        { pBeber = 40; pBailar = 70; pExtra = 82; }
    else if (tipo == R_TRANQUILA) { pBeber = 45; pBailar = 50; pExtra = 75; }
    else                          { pBeber = 25; pBailar = 35; pExtra = 45; }
    int d = RAzar(100);
    if (d < pBeber) return mujer ? A_BEBER_M : A_BEBER_H;
    if (d < pBailar) return mujer ? A_BAILE_F : (RAzar(2) ? A_BAILE0 : A_BAILE_M);
    if (d < pExtra) return mujer ? A_COMER : (RAzar(4) ? A_FUMAR : A_COMER);
    return A_MIRAR + RAzar(3); // mirar, gritar o saludar
}

// ---------------- CREAR Y QUITAR ----------------
static bool RPedVivo(const RPed& r)
{
    if (rPedFrom && rPedRef && rPedFrom(r.ref) != r.p) return false;
    return *(void**)r.p == r.vt;
}

static bool RCarVivo(const RCar& r)
{
    if (rVehFrom && rVehRef && rVehFrom(r.ref) != (void*)r.v) return false;
    return *(void**)r.v == r.vt;
}

static void RBorrar(void* e)
{
    // La resolución estricta garantiza ambas funciones antes de permitir Rumba.
    if (!e || !rRemove || !rRefs) return;
    rRemove(e);
    rRefs(e);
    (*(void (***)(void*))e)[1](e); // destructor que libera la memoria
}

static void RPonerPed(RPed& r, float x, float y, float z, float mira)
{
    float* s = (float*)((char*)r.p + 8); // x, y, z, giro
    s[0] = x; s[1] = y; s[2] = z; s[3] = mira;
    float* m = SpkMat(r.p);
    if (m)
    {
        float c = cosf(mira), n = sinf(mira);
        m[0] = c;  m[1] = n; m[2] = 0;
        m[4] = -n; m[5] = c; m[6] = 0;
        m[8] = 0;  m[9] = 0; m[10] = 1;
        m[12] = x; m[13] = y; m[14] = z;
    }
}

static void RumbaPed(int modelo, int tipo, float x, float y, float z, float mira, int anim, bool mujer)
{
    if (!rPedNew || !rPedCtor) return;
    RModelo(modelo);
    void* p = rPedNew(0x1000);
    if (!p) return;
    rPedCtor(p, tipo, (unsigned)modelo);
    if (rCreatedBy) rCreatedBy(p, 2); // que el juego no lo borre solo

    RPed r = {};
    r.p = p; r.vt = *(void**)p; r.ref = rPedRef ? rPedRef(p) : 0; r.anim = anim; r.rol = anim;
    r.mujer = mujer; r.borracho = false; r.copas = 0; r.limite = 3 + RAzar(4);
    r.hx = x; r.hy = y; r.rumbo = mira; r.estadoMs = NowMs();
    r.proxMs = NowMs() + 4000 + RAzar(8000);
    RPonerPed(r, x, y, z, mira);
    rAdd(p);

    g_rPeds.push_back(r);
    RAnimar(g_rPeds.back());
}

static CVehicle* RumbaCarro(int modelo, float x, float y, float z)
{
    CVector pos = FindPlayerCoors(-1);
    pos.x = x;
    pos.y = y;
    pos.z = RSuelo(x, y, z);
    RModelo(modelo);
    CVehicle* v = rMakeCar(modelo, pos, 0);
    if (!v) return nullptr;
    g_rCars.push_back({ v, *(void**)v, rVehRef ? rVehRef(v) : 0 });
    return v;
}

// escape, techo, falda, falda, parachoques delantero, trasero, aleron
struct RTuner { int modelo; int kit[2][7]; };
static const RTuner kRTuners[6] = {
    { 562, { {1034,1038,1036,1040,1171,1149,1147}, {1037,1035,1039,1041,1172,1148,1146} } },
    { 565, { {1046,1054,1047,1051,1153,1150,1049}, {1045,1053,1048,1052,1152,1151,1050} } },
    { 559, { {1065,1067,1069,1071,1160,1159,1162}, {1066,1068,1070,1072,1173,1161,1158} } },
    { 561, { {1064,1055,1056,1062,1155,1154,1058}, {1059,1061,1057,1063,1157,1156,1060} } },
    { 560, { {1028,1032,1026,1027,1169,1141,1138}, {1029,1033,1031,1030,1170,1140,1139} } },
    { 558, { {1092,1088,1090,1094,1166,1168,1164}, {1089,1091,1093,1095,1165,1167,1163} } },
};

static void RPieza(CVehicle* v, int id)
{
    RModelo(id);
    rUpgrade(v, id);
}

// nivel: 0 = solo rines, 1 = a medias, 2 = completo
static void RTunear(CVehicle* v, const RTuner& t, int nivel)
{
    if (!rUpgrade) return;
    RPieza(v, 1073 + RAzar(13)); // rines
    if (nivel == 0) return;
    const int* k = t.kit[RAzar(2)];
    RPieza(v, k[0]);
    RPieza(v, k[6]);
    RPieza(v, 1010); // nitro
    if (nivel == 1) return;
    for (int i = 1; i <= 5; i++) RPieza(v, k[i]);
    if (rRemap) rRemap(v, RAzar(3)); // vinilos
}

static void RumbaQuitar()
{
    for (auto& r : g_rPeds)
        if (RPedVivo(r)) RBorrar(r.p);
    g_rPeds.clear();

    CVehicle* mio = FindPlayerVehicle(-1, false);
    for (auto& r : g_rCars)
    {
        RumbaRemoveCar(r.v); // primero la musica
        if (RCarVivo(r) && r.v != mio) RBorrar(r.v); // el tuyo no se toca
    }
    g_rCars.clear();
    g_rActiva = g_rPolicia = false;
    Log("RUMBA: quitada.");
}

// Al cargar partida el mundo ya se borro: solo soltamos la lista, sin tocar nada.
static void RumbaOlvidar()
{
    g_rPeds.clear();
    g_rCars.clear();
    g_rActiva = g_rPolicia = false;
    Log("RUMBA: partida nueva detectada, lista limpiada.");
}

static void RumbaCrear(float distancia)
{
    if (!RumbaResolve()) return;

    int tipo = RAzar(3);
    CVector p = FindPlayerCoors(-1);
    CVector right = reinterpret_cast<CPlaceable*>(&TheCamera)->GetRight();
    float len = sqrtf(right.x * right.x + right.y * right.y);
    if (len < 0.01f) return;
    float cx = p.x - right.y / len * distancia; // delante de la camara
    float cy = p.y + right.x / len * distancia;

    // Carro principal: el unico que suena, con la cajuela arriba.
    int primero = RAzar(6);
    CVehicle* dj = RumbaCarro(kRTuners[primero].modelo, cx, cy, p.z);
    if (!dj) return;
    RTunear(dj, kRTuners[primero], 2);

    CPlaceable* plc = reinterpret_cast<CPlaceable*>(dj);
    CVector dp = plc->GetPosition();
    CVector f = plc->GetForward();
    float sx = f.y, sy = -f.x; // lado derecho del carro

    // Otros tuneados a los lados, con distinto nivel.
    int tuneados = (tipo == R_TRANQUILA) ? 1 : 2;
    for (int i = 0; i < tuneados; i++)
    {
        const RTuner& t = kRTuners[(primero + i + 1) % 6];
        float lado = (i == 0) ? -4.5f : 4.5f;
        CVehicle* v = RumbaCarro(t.modelo, dp.x + sx * lado, dp.y + sy * lado, dp.z);
        if (v) RTunear(v, t, tipo == R_EXHIBICION ? 2 : RAzar(3));
    }

    // Carros normales, sin tuning.
    static const int kNormales[8] = { 400, 405, 422, 475, 536, 567, 489, 421 };
    int normales = (tipo == R_TRANQUILA) ? 1 : 2;
    for (int i = 0; i < normales; i++)
    {
        float lado = (i == 0) ? 9.0f : -9.0f;
        RumbaCarro(kNormales[RAzar(8)], dp.x + sx * lado, dp.y + sy * lado, dp.z);
    }

    for (auto& r : g_rCars)
    {
        SkCar* skin = SkCarFor((void*)r.v);
        skin->on = true;
    }
    RumbaAddCar(dj);

    // Gente detras de la cajuela, mirando al carro.
    bool playa = dp.z < 7.0f;
    static const int kPlayaH[2] = { 18, 45 }, kPlayaM[3] = { 138, 139, 140 };
    static const int kCalleH[5] = { 19, 21, 23, 28, 29 }, kCalleM[4] = { 55, 56, 91, 93 };
    int gente = tipo == R_FIESTA ? 8 : (tipo == R_TRANQUILA ? 4 : 6);

    for (int i = 0; i < gente; i++)
    {
        float lado = ((i % 4) - 1.5f) * 1.6f + (RAzar(60) - 30) * 0.01f;
        float atras = 4.0f + (i / 4) * 1.7f + RAzar(50) * 0.01f;
        float x = dp.x - f.x * atras + sx * lado;
        float y = dp.y - f.y * atras + sy * lado;
        float mira = atan2f(-(dp.x - x), dp.y - y);
        bool mujer = RAzar(100) < 45;
        int modelo = playa ? (mujer ? kPlayaM[RAzar(3)] : kPlayaH[RAzar(2)])
                           : (mujer ? kCalleM[RAzar(4)] : kCalleH[RAzar(5)]);
        RumbaPed(modelo, mujer ? 5 : 4, x, y, RSuelo(x, y, dp.z), mira,
                 RElegirAnim(mujer, tipo), mujer);
    }

    g_rActiva = true;
    g_rPolicia = false;
    g_rAtencion = 0.0f;
    g_rRitmo = 0.5f + RAzar(120) * 0.01f; // la policia tarda de 1 a 3 minutos
    g_rX = dp.x;
    g_rY = dp.y;
    g_rPasoMs = NowMs();
    Log("RUMBA: tipo=" + std::to_string(tipo) + " carros=" + std::to_string(g_rCars.size()) +
        " gente=" + std::to_string(g_rPeds.size()));
}

// ---------------- POLICIA ----------------
static void RumbaPolicia()
{
    g_rPolicia = true;
    g_rPoliciaMs = NowMs();
    if (g_rCars.empty()) return;

    CVehicle* dj = g_rCars[0].v;
    RumbaRemoveCar(dj); // apagan la musica

    CPlaceable* plc = reinterpret_cast<CPlaceable*>(dj);
    CVector p = plc->GetPosition();
    CVector f = plc->GetForward();
    float x = p.x - f.x * 13.0f, y = p.y - f.y * 13.0f;
    RumbaCarro(596, x, y, p.z); // patrulla
    float mira = atan2f(-(p.x - x), p.y - y);
    for (int i = 0; i < 2; i++)
    {
        float px = x + f.x * 3.0f + f.y * (i ? 1.5f : -1.5f);
        float py = y + f.y * 3.0f - f.x * (i ? 1.5f : -1.5f);
        RumbaPed(280, 6, px, py, RSuelo(px, py, p.z), mira, A_MIRAR, false);
    }
    for (auto& r : g_rPeds)
    {
        r.borracho = false;
        r.camina = false;
        r.anim = A_MIRAR + RAzar(2);
        r.rol = r.anim;
        r.fallos = 0;
        RAnimar(r);
    }
    Log("RUMBA: llego la policia.");
}

// ---------------- CICLO ----------------
// Que no camine encima de los carros.
static bool RLibre(float x, float y)
{
    for (auto& c : g_rCars)
    {
        if (!RCarVivo(c)) continue;
        float* p = (float*)((char*)c.v + 8);
        float dx = x - p[0], dy = y - p[1];
        if (dx * dx + dy * dy < 3.3f * 3.3f) return false;
    }
    return true;
}

static void RGirar(RPed& r, float objetivo, float dt)
{
    float dif = objetivo - r.rumbo;
    while (dif > 3.14159f) dif -= 6.28318f;
    while (dif < -3.14159f) dif += 6.28318f;
    float maxGiro = 2.5f * dt;
    if (dif > maxGiro) dif = maxGiro;
    if (dif < -maxGiro) dif = -maxGiro;
    r.rumbo += dif;
}

// Cada ped: re-aplica su animacion y, si bebe mucho, se emborracha y camina chueco.
static void RumbaGente(long long now, float dt)
{
    for (auto& r : g_rPeds)
    {
        if (!RPedVivo(r)) continue;

        if (r.pendiente)
        {
            if (now - r.animMs > 700) RAnimar(r);
            continue;
        }

        if (g_rPolicia)
        {
            if (now - r.animMs > 3000) RAnimar(r);
            continue;
        }

        bool bebe = (r.rol == A_BEBER_H || r.rol == A_BEBER_M) && !r.borracho && !r.camina;
        if (bebe && now - r.animMs > 3000)
        {
            r.copas++;
            if (r.copas >= r.limite) // ya se emborracho
            {
                r.borracho = true;
                r.anim = A_BORRACHO;
                r.estadoMs = now;
                r.rumbo += (RAzar(100) - 50) * 0.03f;
            }
            RAnimar(r);
        }
        else if (r.borracho)
        {
            if (now - r.estadoMs > 20000 + (long long)RAzar(15000)) // se le pasa un rato
            {
                r.borracho = false;
                r.copas = 0;
                r.limite = 3 + RAzar(4);
                r.anim = r.rol;
                r.fallos = 0;
                RAnimar(r);
                continue;
            }
            float* s = (float*)((char*)r.p + 8);
            float x = s[0], y = s[1];
            float hx = r.hx - x, hy = r.hy - y;
            // Giro suave: zigzaguea despacio, y si se aleja mucho, da la vuelta poco a poco.
            float objetivo = r.rumbo + sinf(now * 0.0012f + (float)(r.ref % 11)) * 0.8f;
            if (hx * hx + hy * hy > 4.5f * 4.5f) objetivo = atan2f(-hx, hy);
            float dif = objetivo - r.rumbo;
            while (dif > 3.14159f) dif -= 6.28318f;
            while (dif < -3.14159f) dif += 6.28318f;
            float maxGiro = 1.2f * dt; // maximo ~70 grados por segundo
            if (dif > maxGiro) dif = maxGiro;
            if (dif < -maxGiro) dif = -maxGiro;
            r.rumbo += dif;
            x += -sinf(r.rumbo) * 0.7f * dt;
            y += cosf(r.rumbo) * 0.7f * dt;
            RPonerPed(r, x, y, RSuelo(x, y, s[2]), r.rumbo);
            if (now - r.animMs > 6000) RAnimar(r);
        }
        else if (r.camina)
        {
            bool caminando = (r.anim == A_CAMINAR_H || r.anim == A_CAMINAR_M);
            float* s = (float*)((char*)r.p + 8);
            float dx = r.tx - s[0], dy = r.ty - s[1];
            float nx = s[0] - sinf(r.rumbo) * 1.1f * dt;
            float ny = s[1] + cosf(r.rumbo) * 1.1f * dt;
            if (!caminando || dx * dx + dy * dy < 0.6f * 0.6f || now - r.estadoMs > 15000 || !RLibre(nx, ny))
            {
                r.camina = false; // llego o se atoro: vuelve a lo suyo
                r.anim = r.rol;
                r.fallos = 0;
                r.proxMs = now + 6000 + RAzar(9000);
                RAnimar(r);
            }
            else
            {
                RGirar(r, atan2f(-dx, dy), dt);
                RPonerPed(r, nx, ny, RSuelo(nx, ny, s[2]), r.rumbo);
                if (now - r.animMs > 4000) RAnimar(r);
            }
        }
        else
        {
            if (now - r.animMs > 3000) RAnimar(r);
            if (r.anim == A_MANOS) // "baila": se mece de lado a lado
            {
                float* s = (float*)((char*)r.p + 8);
                float giro = r.rumbo + 0.7f * sinf(now * 0.0045f + (float)(r.ref % 7));
                RPonerPed(r, s[0], s[1], s[2], giro);
            }
            else if (r.anim >= 0 && now > r.proxMs && r.rol != A_BAILE0 && r.rol != A_BAILE_F && r.rol != A_BAILE_M)
            {
                r.proxMs = now + 3000 + RAzar(5000);
                for (int k = 0; k < 6; k++) // busca un punto libre cerca de donde estaba
                {
                    float ang = RAzar(628) * 0.01f, rad = 2.0f + RAzar(500) * 0.01f;
                    float px = r.hx + cosf(ang) * rad, py = r.hy + sinf(ang) * rad;
                    if (!RLibre(px, py)) continue;
                    r.tx = px; r.ty = py;
                    r.camina = true;
                    r.estadoMs = now;
                    r.fallos = 0;
                    r.anim = r.mujer ? A_CAMINAR_M : A_CAMINAR_H;
                    RAnimar(r);
                    break;
                }
            }
        }
    }
}

// Se llama desde el hook del juego, sin g_mtx tomado.
static void RumbaTick()
{
    long long now = NowMs();

    // Si saliste del juego (menu largo, otra app, pantalla apagada), se quita todo.
    static long long ultTick = 0, pausaDesde = 0;
    bool pausado = g_gamePaused.load();
    if (g_rActiva && ultTick != 0 && now - ultTick > kRumbaPausa)
    {
        Log("RUMBA: saliste del juego, se quita todo.");
        RumbaQuitar();
    }
    if (pausado)
    {
        if (pausaDesde == 0) pausaDesde = now;
        if (g_rActiva && now - pausaDesde > kRumbaPausa)
        {
            Log("RUMBA: pausa larga, se quita todo.");
            RumbaQuitar();
        }
        ultTick = now;
        return;
    }
    pausaDesde = 0;
    ultTick = now;

    // Si de golpe estas muy lejos, cargaste partida: soltar la lista.
    static CVector ult;
    static bool tiene = false;
    CVector pp = FindPlayerCoors(-1);
    if (tiene)
    {
        float jx = pp.x - ult.x, jy = pp.y - ult.y;
        if (jx * jx + jy * jy > 300.0f * 300.0f && g_rActiva) RumbaOlvidar();
    }
    ult = pp;
    tiene = true;

    static long long dados = 0;
    if (dados == 0) dados = now;

    if (g_rPedida)
    {
        g_rPedida = false;
        if (g_rActiva) RumbaQuitar();
        else RumbaCrear(11.0f);
        return;
    }

    if (!g_rActiva)
    {
        if (now - dados < kRumbaDados) return;
        dados = now;
        if (!RumbaResolve()) return;

        // Dia: 1=domingo, 6=viernes, 7=sabado en el juego (0=domingo, 5, 6 si usamos el reloj real).
        bool finde;
        int dia;
        if (rDia) { dia = *rDia; finde = dia == 0 || dia == 1 || dia == 6 || dia == 7; }
        else
        {
            time_t t = time(nullptr);
            struct tm tmv;
            localtime_r(&t, &tmv);
            dia = tmv.tm_wday;
            finde = dia == 0 || dia == 5 || dia == 6;
        }
        int h = 12, mi = 0;
        bool hayHora = SkClock(h, mi);
        float horaF = !hayHora ? 0.8f : ((h >= 19 || h < 5) ? 1.0f : (h >= 12 ? 0.85f : 0.55f));
        int prob = (int)((finde ? 75 : 12) * horaF);
        int tiro = RAzar(100);
        Log("RUMBA: dados dia=" + std::to_string(dia) + (rDia ? " (juego)" : " (reloj real)") +
            " hora=" + std::to_string(h) + " prob=" + std::to_string(prob) + "% tiro=" +
            std::to_string(tiro) + (tiro < prob ? " -> SALE" : " -> no"));
        if (tiro < prob) RumbaCrear(FindPlayerVehicle(-1, false) ? 30.0f : 15.0f);
        return;
    }

    dados = now;
    float dt = (now - g_rPasoMs) * 0.001f;
    if (dt > 0.2f) dt = 0.2f;
    g_rPasoMs = now;

    float dx = pp.x - g_rX, dy = pp.y - g_rY;
    if (dx * dx + dy * dy > kRumbaLejos * kRumbaLejos) { RumbaQuitar(); return; } // lejos de tu vista

    if (!g_rPolicia)
    {
        g_rAtencion += dt * g_rRitmo;
        if (rBoot && !g_rCars.empty() && RCarVivo(g_rCars[0]) && now - g_rCajuelaMs > 500)
        {
            g_rCajuelaMs = now;
            rBoot(g_rCars[0].v);
        }
        if (g_rAtencion >= 100.0f) RumbaPolicia();
    }
    RumbaGente(now, dt);
}

static void RumbaOnDraw()
{
    if (g_gamePaused.load()) return;
    float W = (float)RsGlobal.maximumWidth;
    float H = (float)RsGlobal.maximumHeight;
    g_rBtn = { W * 0.02f, H * 0.42f, W * 0.15f, H * 0.50f };
    FillBox(g_rBtn, CRGBA(200, 60, 150, 220));
    GarTexto(g_rBtn, g_rActiva ? "QUITAR" : "RUMBA");

    if (!g_rActiva) return;
    g_rBar = { g_rBtn.l, H * 0.51f, g_rBtn.r, H * 0.56f };
    float k = g_rAtencion > 100.0f ? 1.0f : g_rAtencion / 100.0f;
    FillBox(g_rBar, CRGBA(20, 20, 30, 200));
    FillBox({ g_rBar.l, g_rBar.t, g_rBar.l + (g_rBar.r - g_rBar.l) * k, g_rBar.b },
            CRGBA(40, 110, 220, 230));
    char b[32];
    snprintf(b, sizeof(b), "%s %d", g_rPolicia ? "POLICIA" : "ALERTA", (int)(k * 100));
    GarTexto(g_rBar, b);
}

static void RumbaOnTouch(int action, int finger, int x, int y)
{
    if (action != 2 || g_gamePaused.load()) return; // 2 = toque nuevo
    if (GarDentro(g_rBtn, (float)x, (float)y)) g_rPedida = true;
}

static void RumbaInstall()
{
    if (!RumbaResolve())
    {
        Log("RUMBA: desactivada por seguridad; faltan funciones para validar y limpiar entidades.");
        return;
    }
    Events::drawHudEvent += RumbaOnDraw;
    Events::touchScreenEvent += RumbaOnTouch;
    Log("RUMBA: v3.3 lista (limpieza de entidades verificada).");
}
