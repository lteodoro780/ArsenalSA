// ArsenalSA v0.3.3 - limite de armas e roda de armas para GTA SA 1.0 US
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <initializer_list>
#include "logic.h"
#include "icons.h"

template <class T> static T& Mem(uintptr_t a) { return *reinterpret_cast<T*>(a); }
struct Vec { float x, y, z; };
struct Pool { uint8_t* obj; uint8_t* flags; int size; };

static auto FindPlayerPed  = (uint8_t* (__cdecl*)(int))0x56E210;
static auto DrawRect       = (void (__cdecl*)(const float*, const uint8_t*))0x727B60;
static auto SetHelpMessage = (void (__cdecl*)(const char*, bool, bool, bool))0x588BE0;
static auto IsOnMission    = (bool (__cdecl*)())0x464D50;
static const uintptr_t SCRIPT = 0xA49960, PAD = 0xB73458, MOUSE = 0xB73418, GAME_MS = 0xB7CB84, SPEED = 0xB7CB64;

static struct { int on = 1, limit = 1, wheel = 1, slow = 25, hold = 180, key = VK_TAB, pad = 0x100, sound = 1, save = 1, items = 1, pack = 1, meals = 6, holster = 1, detonate = 1, statusKey = 'I', statusPad = 2; float size = 1, home = 12; } cfg;
static char iniPath[MAX_PATH], logPath[MAX_PATH], modDir[MAX_PATH];
static Home home; static Pack pack, loadedPack; static Limiter limiter; static Wheel wheel; static Hold hold;
static int told; // bit 0: limite explicado, bit 1: reserva explicada
static uint64_t owned; static uint8_t lastStyle[64]; // acessorios comprados, e o jeito em que cada um foi usado
static int pendingLoad; static SaveFile loaded; static bool saveFailed;

static void Log(const char* f, ...) {
    if (FILE* h = fopen(logPath, "a")) { va_list v; va_start(v, f); vfprintf(h, f, v); va_end(v); fputc('\n', h); fclose(h); }
}
static void Say(const char* t) { SetHelpMessage(t, true, false, false); }
static uint32_t RealMs() { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (uint32_t)(c.QuadPart * 1000 / (f.QuadPart ? f.QuadPart : 1)); }
static Vec Pos(uint8_t* e) { uint8_t* m = Mem<uint8_t*>((uintptr_t)e + 0x14); return m ? *(Vec*)(m + 0x30) : *(Vec*)(e + 4); }
static bool InCar(uint8_t* p) { return Mem<uint32_t>((uintptr_t)p + 0x46C) & 0x100; }
static float Life(uint8_t* p) { return Mem<float>((uintptr_t)p + 0x540); }
static int PedRef(uint8_t* c) { Pool* p = Mem<Pool*>(0xB74490); int i = (int)((c - p->obj) / 0x7C4); return (i << 8) | p->flags[i]; }
static uint8_t* WeaponInfo(int type) { return ((uint8_t* (__cdecl*)(int, int))0x743C60)(type, 1); }

// Comandos do proprio jogo, os mesmos do main.scm
struct Cmd {
    uint8_t code[96]; int n = 0; alignas(4) uint8_t thread[0x400];
    explicit Cmd(uint16_t op) { memcpy(code, &op, 2); n = 2; }
    Cmd& I(int v)   { code[n++] = 1; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& F(float v) { code[n++] = 6; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& S(const char* t) { int l = (int)strlen(t); code[n++] = 14; code[n++] = (uint8_t)l; memcpy(code + n, t, l); n += l; return *this; }
    Cmd& Out(uint16_t slot) { code[n++] = 3; memcpy(code + n, &slot, 2); n += 2; return *this; }
    bool Run() {
        memset(thread, 0, sizeof thread); memcpy(thread + 8, "arsenal", 8);
        *(uint8_t**)(thread + 0x10) = *(uint8_t**)(thread + 0x14) = code; thread[0xC4] = 1;
        ((char (__thiscall*)(void*))0x469EB0)(thread); return thread[0xC5] != 0;
    }
};
static const char* WeaponName(int w) {
    static const char* const n[WEAPONS] = {"Punhos", "Soco-ingles", "Taco de golfe", "Cassetete", "Faca", "Taco de beisebol", "Pa", "Taco de sinuca", "Katana", "Motosserra",
        "Vibrador", "Vibrador", "Vibrador", "Vibrador", "Flores", "Bengala", "Granadas", "Gas", "Molotov", "", "", "", "9mm", "9mm com silenciador", "Desert Eagle",
        "Escopeta", "Cano serrado", "SPAS-12", "Micro Uzi", "MP5", "AK-47", "M4", "TEC-9", "Rifle", "Rifle de precisao", "Lanca-foguetes", "Lanca-misseis", "Lanca-chamas", "Minigun",
        "Explosivos", "Detonador", "Spray", "Extintor", "Camera", "Visao noturna", "Visao termica", "Paraquedas"};
    return w >= 0 && w < WEAPONS ? n[w] : "";
}

static Bag ReadBag(uint8_t* ped) {
    Bag b; uintptr_t a = (uintptr_t)ped; b.cur = Mem<uint8_t>(a + 0x718); if (b.cur >= SLOTS) b.cur = 0;
    for (int i = 0; i < SLOTS; i++) b.g[i] = {Mem<int>(a + 0x5A0 + i * 0x1C), Mem<int>(a + 0x5AC + i * 0x1C)};
    for (int i = 3; i <= 7; i++) if (b.g[i].ammo <= 0) b.g[i] = {0, 0}; // arma longa descarregada nao ocupa lugar
    return b;
}
static bool Mission() { return IsOnMission() || Mem<uint8_t>(0xB5F851); }
static int ModelNow(uint8_t* ped) { return Mem<uint16_t>((uintptr_t)ped + 0x22); }
static bool IsCj(uint8_t* ped) { int m = ModelNow(ped); return m < 190 || m > 195; } // o HeatSA usa os modelos das namoradas; qualquer outro e o jogador, talvez com uma skin
static bool Playing(uint8_t* ped) { return Mem<uint8_t>(0xB7CD98 + 0xDC) == 0 && Life(ped) > 0.f; }
// Pontos de salvar das casas: o script do jogo guarda as posicoes em $886, $904 e $922, e a quantidade em $885
static bool AtHome(const Vec& p) {
    int n = Mem<int>(SCRIPT + 885 * 4); if (n > 18) n = 18;
    for (int i = 0; i < n; i++) {
        float x = p.x - Mem<float>(SCRIPT + (886 + i) * 4), y = p.y - Mem<float>(SCRIPT + (904 + i) * 4), z = p.z - Mem<float>(SCRIPT + (922 + i) * 4);
        if (x * x + y * y < cfg.home * cfg.home && z > -4 && z < 4) return true;
    }
    return false;
}

static int ModelOf(int type) { uint8_t* w = type > 0 ? WeaponInfo(type) : nullptr; return w ? Mem<int>((uintptr_t)w + 0xC) : -1; }
static void NeedWeapon(int type) {
    uint8_t* w = type > 0 ? WeaponInfo(type) : nullptr; if (!w) return;
    for (int o : {0xC, 0x10}) { int m = Mem<int>((uintptr_t)w + o); if (m > 0) Cmd(0x0247).I(m).Run(); }
}
static void FreeWeapon(int type) {
    uint8_t* w = type > 0 ? WeaponInfo(type) : nullptr; if (!w) return;
    for (int o : {0xC, 0x10}) { int m = Mem<int>((uintptr_t)w + o); if (m > 0) Cmd(0x0249).I(m).Run(); }
}
static void Remove(uint8_t* ped, int type) { Cmd(0x0555).I(PedRef(ped)).I(type).Run(); }
static void ToHome(uint8_t* ped, Gun g) { home.Put(g.type, g.ammo); Remove(ped, g.type); Log("para casa: %s, municao %d", WeaponName(g.type), g.ammo); }
static void ToGround(uint8_t* ped, Gun g) {
    int m = ModelOf(g.type); if (m <= 0) { ToHome(ped, g); return; }
    uint8_t* x = Mem<uint8_t*>((uintptr_t)ped + 0x14); Vec p = Pos(ped); float fx = x ? Mem<float>((uintptr_t)x + 0x10) : 0, fy = x ? Mem<float>((uintptr_t)x + 0x14) : 1;
    Remove(ped, g.type);
    Cmd(0x032B).I(m).I(3).I(g.ammo > 0 ? g.ammo : 1).F(p.x - fx * 1.2f).F(p.y - fy * 1.2f).F(p.z).Out(0).Run(); // fica no chao ate alguem pegar
    Log("no chao: %s, municao %d", WeaponName(g.type), g.ammo);
}

// Arma do chao com o espaco vazio: o jogo pega sozinho. Com as mochilas cheias, so pega se o jogador pedir (L1 ou TAB, o mesmo botao que o jogo ja usa)
static bool lastPad; // o ultimo aparelho usado foi o controle
static uintptr_t prevCan; static uint32_t swapAt, askedAt; static bool swapDone;
static bool __cdecl OnCanPickUp(int type) {
    bool ok = ((bool (__cdecl*)(int))prevCan)(type); if (!ok || !cfg.limit) return ok;
    uint8_t* ped = FindPlayerPed(-1); if (!ped || !IsCj(ped) || Mission() || limiter.Fits(ReadBag(ped), type)) return ok;
    uint32_t now = Mem<uint32_t>(GAME_MS);
    if (swapAt && now - swapAt < 1500) return false;
    if (Mem<int>(0x97D644) && !wheel.open) { swapAt = now ? now : 1; swapDone = false; return true; }
    if (!askedAt || now - askedAt > 6000) {
        char b[160]; snprintf(b, sizeof b, "Voce ja carrega %d armas longas. Aperte ~y~%s~w~ para trocar por: %s.", limiter.maxLong, lastPad ? "L1" : "TAB", WeaponName(type)); Say(b);
    }
    askedAt = now ? now : 1; return false;
}

static void Enforce(uint8_t* ped, uint32_t now, bool mission) {
    static uint32_t freeAt; if (!cfg.limit) return;
    if (mission) { freeAt = now; limiter.known = false; return; } // as missoes dao as armas que quiserem
    if (freeAt && now - freeAt < 3000) return;
    freeAt = 0; Bag b = ReadBag(ped); int fresh = limiter.Watch(b); bool ground = swapAt && !swapDone && now - swapAt < 1500 && fresh >= 0; int moved = 0, last = 0;
    for (int k = 0, v; k < 5 && (v = limiter.Victim(b, fresh, ground)) >= 0; k++) {
        last = b.g[v].type; if (ground) { ToGround(ped, b.g[v]); if (v == b.cur) Cmd(0x01B9).I(PedRef(ped)).I(b.g[fresh].type).Run(); ground = false; swapDone = true; } else { ToHome(ped, b.g[v]); moved++; }
        b.g[v] = {0, 0};
    }
    if (!moved) return;
    b = ReadBag(ped); limiter.Watch(b); char t[200];
    if (moved == 1) snprintf(t, sizeof t, "Voce so carrega %d armas longas. Guardada em casa: ~g~%s~w~. Pegue de volta na roda, perto do disquete.", limiter.maxLong, WeaponName(last));
    else snprintf(t, sizeof t, "Voce so carrega 1 pistola e %d armas longas. ~g~%d armas~w~ foram para casa. Pegue de volta na roda, perto do disquete.", limiter.maxLong, moved);
    Say(t);
}
static void TakeFromHome(uint8_t* ped, int type) {
    int s = SlotOf(type); if (!home.have[type]) return;
    NeedWeapon(type); Cmd(0x038B).Run(); int m = ModelOf(type);
    if (m > 0 && !Cmd(0x0248).I(m).Run()) { Log("ERRO: modelo de %s nao carregou", WeaponName(type)); return; } // continua guardada
    Bag b = ReadBag(ped); Gun old = b.g[s];
    if (old.type > 0 && old.type != type) { ToHome(ped, old); b.g[s] = {0, 0}; }
    Gun g = home.Take(type); b.g[s] = g; int v = cfg.limit ? limiter.Victim(b, s, true) : -1;
    if (v >= 0) ToHome(ped, ReadBag(ped).g[v]);
    int me = PedRef(ped); Cmd(0x01B2).I(me).I(type).I(g.ammo > 0 ? g.ammo : 1).Run(); Cmd(0x01B9).I(me).I(type).Run(); FreeWeapon(type);
    limiter.Watch(ReadBag(ped)); Log("de casa: %s, municao %d", WeaponName(type), g.ammo);
}

// Acessorios: as pecas ficam na descricao da roupa do CJ (modelos em +0, texturas em +0x28)
static uint32_t* Look(uint8_t* ped) { uint8_t* d = Mem<uint8_t*>((uintptr_t)ped + 0x480); return d ? Mem<uint32_t*>((uintptr_t)d + 4) : nullptr; }
static uint32_t Key(const char* t) { return ((uint32_t (__cdecl*)(const char*))0x53CF30)(t); }
static uint32_t texKey[FAMILIES][STYLES];
static Worn WornNow(uint8_t* ped) {
    static bool ready; if (!ready) { ready = true; for (int f = 0; f < FAMILIES; f++) for (int i = 0; i < FAMILY[f].Count(); i++) texKey[f][i] = Key(FAMILY[f].st[i].tex); }
    Worn w = {{-1, -1}, {0, 0}}; uint32_t* d = Look(ped); if (!d) return w;
    for (int f = 0; f < FAMILIES; f++) for (int i = 0; i < FAMILY[f].Count(); i++) if (d[10 + FAMILY[f].part] == texKey[f][i]) { int k = FAMILY[f].part - PART_FACE; w.family[k] = f; w.style[k] = i; }
    return w;
}
static bool Bought(uint32_t key) { // a marca de compra do proprio jogo, que vai no save dele. A funcao do jogo (0x49B5E0) le fora da tabela quando a peca nao existe
    for (int i = 0; i < 560; i++) if (Mem<uint32_t>(0xA97D90 + 4 * i) == key) return Mem<uint8_t>(0xA972A0 + i) != 0;
    return false;
}
static void Learn(uint8_t* ped) { // so o que foi comprado: provar na loja ou ganhar numa missao nao conta
    Worn w = WornNow(ped); uint64_t now = 0;
    for (int f = 0; f < FAMILIES; f++) for (int i = 0; i < FAMILY[f].Count(); i++) if (Bought(texKey[f][i])) {
        now |= 1ull << f; if (!(owned >> f & 1)) { lastStyle[f] = (uint8_t)i; Log("acessorio comprado: %s", FAMILY[f].st[i].tex); } break;
    }
    owned = now; for (int k = 0; k < 2; k++) if (w.family[k] >= 0) lastStyle[w.family[k]] = (uint8_t)w.style[k];
}
static bool SpecialSuit(uint8_t* ped) { uint32_t* d = Look(ped); return !d || d[10 + PART_SPECIAL] != 0; } // roupa de corpo inteiro cobre tudo
static void Wear(int part, const Style* st) {
    int t = st ? (int)Key(st->tex) : 0, m = st ? (int)Key(st->model) : 0; Cmd(0x0784).I(0).I(t).I(m).I(part).Run();
}
static void Rebuild(uint8_t* ped) { // com a arma na mao o jogo refaz o corpo e ela some: guarda e devolve
    int me = PedRef(ped), held = ReadBag(ped).g[Mem<uint8_t>((uintptr_t)ped + 0x718) % SLOTS].type; uint32_t t = RealMs();
    if (held > 0) Cmd(0x01B9).I(me).I(0).Run();
    Cmd(0x070D).I(0).Run(); if (held > 0) Cmd(0x01B9).I(me).I(held).Run();
    Log("visual refeito em %u ms", (unsigned)(RealMs() - t));
}
static void UseAccessory(uint8_t* ped, const Item& i) {
    if (SpecialSuit(ped)) return;
    if (i.type < ACC) { Worn w = WornNow(ped); for (int k = 0; k < 2; k++) if (w.family[k] >= 0) Wear(PART_FACE + k, nullptr); Rebuild(ped); Log("acessorios: tirou tudo"); return; }
    int f = i.type - ACC, st = i.ammo, k = FAMILY[f].part - PART_FACE; Worn w = WornNow(ped); bool off = w.family[k] == f && w.style[k] == st;
    Wear(FAMILY[f].part, off ? nullptr : &FAMILY[f].st[st]); lastStyle[f] = (uint8_t)st; Rebuild(ped); Log("acessorios: %s %s", off ? "tirou" : "colocou", FAMILY[f].st[st].tex);
}

// Guardar e sacar a arma com um toque no L1, como no GTA VI. No SA o mesmo toque atende o telefone e troca a arma do chao: nesses casos nao mexe
static int holstered; static uint32_t drawAt;
static bool OnPhone(uint8_t* ped) { return ((void* (__thiscall*)(void*, int))0x681740)(Mem<uint8_t*>((uintptr_t)ped + 0x47C) + 4, 1600) != nullptr; }
static void Holster(uint8_t* ped, uint32_t t) {
    if (!cfg.holster || Mem<int>(0x97D640)) return;
    Bag b = ReadBag(ped); int held = b.g[b.cur].type;
    if (held > 0) { holstered = held; drawAt = 0; Cmd(0x01B9).I(PedRef(ped)).I(0).Run(); } else drawAt = t ? t : 1; // para sacar espera um pouco: pode ser uma ligacao
}
static void TickDraw(uint8_t* ped, uint32_t t, bool ok) {
    if (!drawAt || t - drawAt < 350) return;
    drawAt = 0; if (!ok || OnPhone(ped)) return;
    Bag b = ReadBag(ped); if (b.g[b.cur].type > 0) return;
    int s = SlotOf(holstered); if (holstered <= 0 || s < 0 || b.g[s].type != holstered || (Shoots(s) && b.g[s].ammo <= 0)) { holstered = 0; for (int k : {2, 5, 4, 3, 6}) if (!holstered && b.g[k].type > 0 && b.g[k].ammo > 0) holstered = b.g[k].type; }
    if (holstered) Cmd(0x01B9).I(PedRef(ped)).I(holstered).Run();
}

// Mochila. Na lanchonete, a comida comprada fica guardada e so faz efeito quando o CJ come
static const char* MealName(int f) { return ((const char* (__thiscall*)(void*, const char*))0x6A0050)((void*)0xC1B340, MEALS[f].gxt); }
// Nas roupas a chave e feita do nome; na comida o jogo guarda o numero do modelo de mesmo nome
static uint32_t MealKey(int f) { int id = -1; ((void* (__cdecl*)(const char*, int*))0x4C5940)(MEALS[f].key, &id); return (uint32_t)id; }
static int MealAt(int f) { uint32_t k = MealKey(f); if ((int)k <= 0) return -1; for (int i = 0; i < 560; i++) if (Mem<uint32_t>(0xA97D90 + 4 * i) == k) return i; return -1; }
static uintptr_t prevBuy; static int stored, ateBefore; static bool boughtNow;
static void __cdecl OnBuy(uint32_t key, int extra) {
    uint8_t* ped = FindPlayerPed(-1); int f = -1; for (int i = 0; i < FOODS; i++) if (MealKey(i) == key) f = i;
    int lesson = Mem<int>(SCRIPT + 88 * 4); // a primeira compra, com o Ryder, segue como no jogo
    int at = f < 0 ? -1 : MealAt(f), price = at < 0 ? -1 : ((int (__cdecl*)(uint32_t))0x49AD50)(key);
    if (price < 0 || !ped || !IsCj(ped) || Mission() || lesson == 1 || lesson == 2 || pack.Meals() >= cfg.meals) {
        if (f >= 0) Log("comeu na loja: %s (missao %d, primeira %d, mochila %d)", MEALS[f].key, Mission(), lesson, pack.Meals());
        ((void (__cdecl*)(uint32_t, int))prevBuy)(key, extra); return;
    }
    auto stat = (void (__cdecl*)(int, float))0x55D090;
    Mem<int>(0xB7CE50) -= price; Mem<uint8_t>(0xA972A0 + at) = 1; stat(0x3E, (float)price); stat(0x14, (float)price); // dinheiro e gastos, como na compra normal
    pack.food[f]++; stored++; if (!boughtNow) ateBefore = Mem<int>(SCRIPT + 10047 * 4); boughtNow = true;
    Log("na mochila: %s, %d de %d", MEALS[f].key, pack.Meals(), cfg.meals);
}
static uint32_t mealUntil;
static void AfterBuy() { // o script da lanchonete conta a refeicao (com 11 o CJ passa mal) e faz o CJ comer ao sair: guardada, nao vale
    if (boughtNow) {
        boughtNow = false; int &ate = Mem<int>(SCRIPT + 10047 * 4), &count = Mem<int>(SCRIPT + 674 * 4);
        if (ate == 1 && count > 0 && count <= 11) { count--; if (!ateBefore) ate = 0; }
    }
    if (stored && !Mem<uint16_t>(PAD + 0x10E)) {
        char t[160]; snprintf(t, sizeof t, "~g~%d lanche%s~w~ na mochila (%d de %d). Segure ~y~%s~w~ e aperte ~y~%s~w~ para comer.", stored, stored > 1 ? "s" : "", pack.Meals(), cfg.meals, lastPad ? "L1" : "TAB", lastPad ? "R1" : "botao direito"); Say(t); stored = 0;
    }
    if (mealUntil && RealMs() - mealUntil < 0x80000000u) { mealUntil = 0; Cmd(0x04EF).S("FOOD").Run(); }
}
static void Eat(uint8_t* ped, int f) {
    int at = MealAt(f); if (at < 0 || pack.food[f] <= 0) return;
    auto effect = (void (__cdecl*)(int, int))0x49BE70; const uintptr_t e = 0xA974D0 + at * 4; // vida e gordura do shopping.dat, pelas contas do jogo
    pack.food[f]--; effect(Mem<int8_t>(e), Mem<int8_t>(e + 1)); effect(Mem<int8_t>(e + 2), Mem<int8_t>(e + 3)); ((void (__cdecl*)(int, float))0x55D090)(0xC8, 1.f);
    Log("comeu: %s, vida %d", MEALS[f].key, (int)Life(ped));
    int me = PedRef(ped); Cmd(0x04ED).S("FOOD").Run(); Cmd(0x038B).Run(); if (!Cmd(0x04EE).S("FOOD").Run()) { Log("ERRO: animacao de comer nao carregou"); return; }
    static const char* const anim[] = {"EAT_BURGER", "EAT_CHICKEN", "EAT_PIZZA"};
    Cmd(0x01B9).I(me).I(0).Run(); Cmd(0x0605).I(me).S(anim[f / 4]).S("FOOD").F(4).I(0).I(0).I(0).I(0).I(-1).Run(); mealUntil = RealMs() + 8000; if (!mealUntil) mealUntil = 1;
}
static void UseGear(uint8_t* ped, int type) { // veste o que esta na mochila, ou guarda o que esta vestido
    Bag b = ReadBag(ped); int me = PedRef(ped), held = b.g[b.cur].type, worn = b.g[11].type;
    if (worn != type) { NeedWeapon(type); Cmd(0x038B).Run(); int m = ModelOf(type); if (m > 0 && !Cmd(0x0248).I(m).Run()) { Log("ERRO: modelo de %s nao carregou", WeaponName(type)); return; } }
    if (IsGear(worn)) { Remove(ped, worn); pack.gear[worn - GEAR0] = 1; if (held == worn) held = 0; }
    if (worn == type) { Log("guardou: %s", WeaponName(type)); return; }
    pack.gear[type - GEAR0] = 0; Cmd(0x01B2).I(me).I(type).I(1).Run(); Cmd(0x01B9).I(me).I(held > 0 ? held : 0).Run(); FreeWeapon(type); Log("vestiu: %s", WeaponName(type));
}

// Roda
enum { PG_GUNS, PG_ITEMS, PG_PACK, PG_HOME, PAGES };
static float slowSet = -1; static uint32_t closedAt;
static void GameSpeed(float v) { // so mexe se a velocidade ainda for a normal ou a que o proprio mod colocou
    float& now = Mem<float>(SPEED); if (now != (slowSet < 0 ? 1.f : slowSet)) { slowSet = -1; return; }
    if (v >= 1.f) { if (slowSet >= 0) now = 1.f; slowSet = -1; } else now = slowSet = v;
}
static void Beep(int e) { if (cfg.sound) ((void (__thiscall*)(void*, int, float, float))0x506EA0)((void*)0xB6BC90, e, 0.f, 1.f); }
static int homeModels[WEAPONS + GEARS]; static int homeModelCount;
static void AskModels(bool on, bool atHome = false) { // para mostrar o desenho das armas guardadas
    if (on) for (int w = 1; w < WEAPONS; w++) if ((atHome && home.have[w]) || (cfg.pack && IsGear(w) && pack.gear[w - GEAR0])) { NeedWeapon(w); homeModels[homeModelCount++] = w; }
    if (!on) while (homeModelCount) FreeWeapon(homeModels[--homeModelCount]);
}
static bool canPage[PAGES]; static Worn wornNow; static int lastPage; static uint32_t pageUntil; // quem esta trocando de roupa volta para a mesma aba
static void ShowPage(uint8_t* ped, int n) {
    Page p; Bag b = ReadBag(ped);
    if (n == PG_HOME) p.FromHome(home); else if (n == PG_ITEMS) AccPage(p, SpecialSuit(ped) ? 0 : owned, wornNow, lastStyle); else if (n == PG_PACK) PackPage(p, pack, b.g[11].type); else p.FromBag(b, cfg.pack);
    if (n == PG_ITEMS || n == PG_PACK) wheel.Tab(p, n); else wheel.Page_(p, n, b.g[b.cur].type);
}
static void OpenWheel(uint8_t* ped) {
    Bag b = ReadBag(ped); Page p; p.FromBag(b, cfg.pack); wheel.Open(p, b.g[b.cur].type, RealMs());
    Learn(ped); wornNow = WornNow(ped); canPage[PG_GUNS] = true; canPage[PG_ITEMS] = cfg.items && !ModelNow(ped); /* so o CJ do jogo troca de roupa por pecas */ canPage[PG_HOME] = !Mission() && home.Count() && AtHome(Pos(ped)); canPage[PG_PACK] = cfg.pack; AskModels(true, canPage[PG_HOME]);
    if (lastPage && RealMs() < pageUntil && canPage[lastPage]) ShowPage(ped, lastPage);
    GameSpeed(cfg.slow / 100.f); Log("roda aberta: pistola %d, longas %d, casa %d", b.g[2].type, b.Longs(), canPage[PG_HOME] ? home.Count() : -1);
}
static void CloseWheel(uint8_t* ped, bool choose) {
    if (!wheel.open) return;
    const Item* i = wheel.Now(); GameSpeed(1.f);
    if (choose && i && ped) {
        if (wheel.page == PG_HOME) TakeFromHome(ped, i->type);
        else if (wheel.page == PG_ITEMS) UseAccessory(ped, *i);
        else if (wheel.page == PG_PACK) { if (i->type >= FOOD) Eat(ped, i->type - FOOD); else UseGear(ped, i->type); }
        else if (i->type != ReadBag(ped).g[Mem<uint8_t>((uintptr_t)ped + 0x718) % SLOTS].type) Cmd(0x01B9).I(PedRef(ped)).I(i->type).Run();
        if (wheel.page == PG_GUNS || wheel.page == PG_HOME) Log("roda: escolheu %s%s", WeaponName(i->type), wheel.page ? " (casa)" : "");
    }
    lastPage = wheel.page == PG_HOME ? 0 : wheel.page; pageUntil = RealMs() + 15000;
    AskModels(false); wheel.Reset(); drawAt = 0; closedAt = RealMs();
}
static bool WheelAllowed(uint8_t* ped) {
    if (!ped || !Playing(ped) || !IsCj(ped) || InCar(ped) || Mem<uint8_t>(0xB5F851)) return false;
    if (Mem<uint16_t>(PAD + 0x10E) || Mem<uint8_t>(0xBA6748 + 0x5C)) return false; // controles travados pelo jogo ou menu aberto
    int st = Mem<int>((uintptr_t)ped + 0x530); return st != 54 && st != 55 && (Mem<uint8_t>((uintptr_t)ped + 0x46C) & 1);
}
struct PadState { DWORD packet; WORD buttons; BYTE lt, rt; SHORT stick[4]; };
static DWORD (WINAPI* PadGet)(DWORD, PadState*);
static float stickX, stickY; static bool trigL, trigR; // o que o XInput mostra: sem o GInput, o jogo pode ler o controle de outro jeito
static int ReadPad() { // botoes do controle pelo XInput, ou -1 se nenhum aparece
    static bool tried, on[4]; static DWORD scan;
    if (!tried) {
        tried = true; HMODULE m = nullptr;
        for (const char* n : {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"}) if (!m) m = GetModuleHandleA(n);
        for (const char* n : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"}) if (!m) m = LoadLibraryA(n);
        if (m) PadGet = reinterpret_cast<decltype(PadGet)>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
    }
    stickX = stickY = 0; trigL = trigR = false; if (!PadGet) return -1;
    DWORD t = GetTickCount(); bool look = !scan || t - scan >= 3000; if (look) scan = t ? t : 1; int all = -1;
    for (int i = 0; i < 4; i++) { PadState p = {}; if (!on[i] && !look) continue; on[i] = !PadGet(i, &p); if (!on[i]) continue; all = (all < 0 ? 0 : all) | p.buttons; trigL |= p.lt > 100; trigR |= p.rt > 100; float x = p.stick[2] / 32768.f, y = -p.stick[3] / 32768.f; if (x * x + y * y > stickX * stickX + stickY * stickY) { stickX = x; stickY = y; } }
    return all;
}
static bool showStatus, eatRight;
static void PollWheel() { // logo depois de o jogo ler os controles e antes de usar
    uint8_t* ped = FindPlayerPed(-1); auto g = (int16_t*)PAD; uint32_t t = RealMs();
    DWORD pid = 0; HWND w = GetForegroundWindow(); if (w) GetWindowThreadProcessId(w, &pid); bool front = pid == GetCurrentProcessId();
    float dx = Mem<float>(MOUSE + 0xC), dy = Mem<float>(MOUSE + 0x10); bool rmb = Mem<uint8_t>(MOUSE + 1);
    if (!Mem<uint8_t>(0xBA67A4)) { if (Mem<uint8_t>(0xBA6744)) dx = -dx; if (Mem<uint8_t>(0xBA6745)) dy = -dy; } // desfaz a inversao do menu: para a direita e para baixo sao positivos
    int pad = front ? ReadPad() : -1; bool typed = front && (GetAsyncKeyState(cfg.key) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000);
    if (dx || dy || typed) lastPad = false;
    if (g[2] || g[3] || pad > 0) lastPad = true;
    const int xb = pad < 0 ? 0 : pad;
    bool now = typed || (pad >= 0 ? (pad & cfg.pad) != 0 : front && lastPad && cfg.pad == 0x100 && g[4]); // sem XInput vale o L1 que o jogo recebeu
    // mirando, ou com o R3 dos atalhos do HeatSA, a roda nao abre
    static int tapFrames; bool aiming = (g[6] || g[19] || (pad >= 0 && (pad & 0x80))) && !wheel.open, ok = WheelAllowed(ped) && !(aiming && !hold.mine);
    Hold::Out o = hold.Step(now, ok, t, cfg.hold);
    if (o == Hold::OPEN) OpenWheel(ped);
    if (o == Hold::CLOSE) CloseWheel(ped, ok);
    if (o == Hold::TAP) { tapFrames = 2; if (ok) Holster(ped, t); }
    TickDraw(ped, t, ok && !wheel.open);
    // Seta para baixo segurada mostra o status, que no jogo ficava no L1. O toque curto e do jogo
    static Hold info; static int infoTap; int arrow = 7 + cfg.statusPad; bool alone = !(g[19] || g[13] || (pad >= 0 && (pad & 0xA0)));
    if (cfg.statusPad) {
        Hold::Out q = info.Step(g[arrow] != 0, ok && alone && !wheel.open, t, 250); if (q == Hold::TAP) infoTap = 2;
        if (info.Hide()) g[arrow] = 0; else if (infoTap > 0) { infoTap--; g[arrow] = 255; }
    }
    showStatus = info.mine || (front && cfg.statusKey && (GetAsyncKeyState(cfg.statusKey) & 0x8000));
    // Seta para a direita detona os explosivos, so quando ha explosivo armado
    static bool rightWas; bool right = g[11] != 0; // so o que o jogo recebeu: com a lista de namoradas aberta, o HeatSA zera as setas
    if (cfg.detonate && right && !rightWas && ok && alone && !wheel.open && Mem<int>((uintptr_t)ped + 0x5A0 + 12 * 0x1C) == 40) {
        ((void (__cdecl*)(uint8_t*))0x5660B0)(ped); Remove(ped, 40); eatRight = true; Log("explosivos detonados");
    }
    if (!right) eatRight = false; else if (eatRight) g[11] = 0;
    rightWas = right;
    if (o == Hold::OPEN) { Beep(3); static int seen; if (seen++ < 10) Log("aberta pelo %s, L1 no jogo %d, XInput %d", typed ? "teclado" : "controle", g[4], pad); }
    if (hold.Hide()) g[4] = 0; else if (tapFrames > 0) { tapFrames--; g[4] = 255; } // o toque curto chega ao jogo ao soltar
    // o botao direito do mouse vira R1 no jogo, e Q, E e a rodinha viram L2 e R2
    static bool tabWas, prevWas, nextWas; bool tab = g[6] || rmb || (xb & 0x200), prev = g[5] || trigL || Mem<uint8_t>(MOUSE + 3), next = g[7] || trigR || Mem<uint8_t>(MOUSE + 4);
    static bool styleWas; bool style = g[17] || g[8] || g[9] || (xb & 0x2003) || Mem<uint8_t>(MOUSE); // bolinha, setas ou botao esquerdo do mouse
    if (wheel.open) {
        float sx = g[2] / 128.f, sy = g[3] / 128.f; if (stickX * stickX + stickY * stickY > sx * sx + sy * sy) { sx = stickX; sy = stickY; } bool moved = wheel.Stick(sx, sy); if (dx || dy) moved |= wheel.Mouse(dx, dy);
        if (tab && !tabWas) {
            int n = wheel.page; do n = (n + 1) % PAGES; while (!canPage[n]);
            if (n != wheel.page) {
                ShowPage(ped, n);
                moved = true;
            }
        }
        if (style && !styleWas && wheel.page == PG_ITEMS && wheel.Now() && wheel.Now()->type >= ACC) { // outro jeito de usar a mesma peca
            Item& i = wheel.p.item[wheel.sel][wheel.idx[wheel.sel]]; int c = FAMILY[i.type - ACC].Count(); if (c > 1) { i.ammo = (i.ammo + 1) % c; moved = true; }
        }
        if ((prev && !prevWas) || (next && !nextWas)) moved |= wheel.Cycle(next ? 1 : -1);
        if (moved) Beep(3);
    }
    styleWas = style; tabWas = tab; prevWas = prev; nextWas = next;
    if (wheel.open || (closedAt && t - closedAt < 150)) { // andar continua valendo; camera, tiro e troca de arma nao
        for (int i : {2, 3, 5, 6, 7, 8, 9, 10, 11, 14, 17, 19}) g[i] = 0;
        for (int i = 0; i < 5; i++) Mem<uint8_t>(MOUSE + i) = 0;
        Mem<float>(MOUSE + 8) = Mem<float>(MOUSE + 0xC) = Mem<float>(MOUSE + 0x10) = 0;
    }
}

// Desenho
struct Image { int flags, width, height, depth, stride; uint8_t* pixels; void* palette; };
static const int TEX = 256; static void *slice, *icon[ICONS]; static int texState;
static const float HALF = .3926991f, INNER = .44f; // meio espaco em radianos e o furo do meio
// Um pedaco da roda apontando para cima, numa caixa de 0,8 x 0,8 do raio; os outros sao o mesmo desenho girado
static float SliceAlpha(float px, float py) {
    float r = std::sqrt(px * px + py * py), k = TEX / .8f, side = r * std::sin(HALF - std::atan2(std::fabs(px), py)) - .012f; // vao reto entre os pedacos
    float d = std::fmin(std::fmin(.985f - r, r - INNER), side) * k + .5f; return d < 0 ? 0 : d > 1 ? 1 : d;
}
static void* MakeTexture(int size, int n) { // n < 0: o pedaco da roda; senao, um desenho de icons.h
    Image* im = ((Image* (__cdecl*)(int, int, int))0x8026E0)(size, size, 32); if (!im || !((Image* (__cdecl*)(Image*))0x8027A0)(im)) return nullptr;
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        uint8_t* p = im->pixels + y * im->stride + x * 4;
        if (n < 0) { p[0] = p[1] = p[2] = 255; p[3] = (uint8_t)(255 * SliceAlpha((x + .5f) / size * .8f - .4f, 1.f - (y + .5f) / size * .8f)); }
        else { p[0] = p[1] = p[2] = ICON_DATA[n][y * size + x][0]; p[3] = ICON_DATA[n][y * size + x][1]; }
    }
    int w, h, d, f; void* ras = nullptr;
    if (((void* (__cdecl*)(Image*, int, int*, int*, int*, int*))0x8042C0)(im, 4, &w, &h, &d, &f)) ras = ((void* (__cdecl*)(int, int, int, int))0x7FB230)(w, h, d, f);
    if (ras) ras = ((void* (__cdecl*)(void*, Image*))0x804290)(ras, im);
    ((int (__cdecl*)(Image*))0x802740)(im); return ras ? ((void* (__cdecl*)(void*))0x7F37C0)(ras) : nullptr;
}
static bool MakeSlice() {
    if (texState) return texState > 0;
    texState = -1; slice = MakeTexture(TEX, -1); if (!slice) { Log("ERRO: textura da roda"); return false; }
    for (int i = 0; i < ICONS; i++) if (!(icon[i] = MakeTexture(ICON_SIZE, i))) { Log("ERRO: desenho %d", i); return false; }
    texState = 1; Log("ok: desenhos da roda"); return true;
}
struct Drawing { // estado de desenho para figuras com transparencia; devolve o do jogo no fim
    int old[8];
    static const int (*States())[2] { static const int st[][2] = {{2, 3}, {6, 0}, {8, 0}, {9, 2}, {10, 5}, {11, 6}, {12, 1}, {14, 0}}; return st; }
    static void Set(int s, int v) { Mem<int (__cdecl*)(int, int)>((uintptr_t)Mem<uint8_t*>(0xC97B24) + 0x20)(s, v); }
    Drawing() { auto st = States(); auto get = Mem<int (__cdecl*)(int, int*)>((uintptr_t)Mem<uint8_t*>(0xC97B24) + 0x24); for (int i = 0; i < 8; i++) { old[i] = st[i][1]; get(st[i][0], &old[i]); Set(st[i][0], st[i][1]); } }
    ~Drawing() { auto st = States(); Set(1, 0); for (int i = 7; i >= 0; i--) if (old[i] || (i && i != 3)) Set(st[i][0], old[i]); }
};
static void DrawSlice(int s, float cx, float cy, float R, float lo, const uint8_t* c) { // lo: quanto o pedaco cresce
    float a = s * 6.2831853f / SECTORS, sn = std::sin(a), cs = std::cos(a); R *= lo; float p[8]; // baixo-esquerda, baixo-direita, cima-esquerda, cima-direita
    static const float q[4][2] = {{-.4f, .2f}, {.4f, .2f}, {-.4f, 1.f}, {.4f, 1.f}};
    for (int i = 0; i < 4; i++) { p[i * 2] = cx + R * (q[i][0] * cs + q[i][1] * sn); p[i * 2 + 1] = cy + R * (q[i][0] * sn - q[i][1] * cs); }
    ((void (__thiscall*)(void**, float, float, float, float, float, float, float, float, const uint8_t*))0x728520)(&slice, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], c);
}
static void DrawIcon(int n, float cx, float cy, float size, const uint8_t* c) {
    float r[4] = {cx - size / 2, cy + size / 2, cx + size / 2, cy - size / 2}; ((void (__thiscall*)(void**, const float*, const uint8_t*))0x728350)(&icon[n], r, c);
}
static bool IsWorn(const Item& i) { if (i.type < ACC) return false; int f = i.type - ACC, k = FAMILY[f].part - PART_FACE; return wornNow.family[k] == f && wornNow.style[k] == i.ammo; }
// O desenho que o proprio jogo mostra no canto da tela para cada arma
static void DrawWeapon(int type, float cx, float cy, float size, const uint8_t* c) {
    void* tex = nullptr; void** at = (void**)0xBAB1FC; // punhos
    int m = ModelOf(type);
    if (m > 0) {
        uint8_t* info = Mem<uint8_t*>(0xA9B0C8 + m * 4); if (!info) return;
        int t = Mem<int16_t>((uintptr_t)info + 0xA); Pool* p = Mem<Pool*>(0xC8800C); if (!p || t < 0 || t >= p->size || (p->flags[t] & 0x80)) return;
        void* dict = Mem<void*>((uintptr_t)p->obj + t * 12); if (!dict) return; // ainda carregando
        uint32_t key = ((uint32_t (__cdecl*)(uint32_t, const char*))0x53CF70)(Mem<uint32_t>((uintptr_t)info + 4), (const char*)0x866C54); // "ICON"
        tex = ((void* (__cdecl*)(void*, uint32_t))0x734E50)(dict, key); if (!tex) return;
        at = &tex;
    }
    float r[4] = {cx - size / 2, cy + size / 2, cx + size / 2, cy - size / 2}; ((void (__thiscall*)(void**, const float*, const uint8_t*))0x728350)(at, r, c);
}
static uint32_t Col(int r, int g, int b, int a) { return (uint32_t)r | g << 8 | b << 16 | (uint32_t)a << 24; }
static void Text(float x, float y, float s, uint32_t c, int style, const char* t) { // centralizado; s: altura da letra em pontos da tela
    float W = (float)Mem<int>(0xC17044);
    ((void (__cdecl*)(float))0x719500)(-1.f); ((void (__cdecl*)(int, int))0x7195C0)(0, 0); ((void (__cdecl*)(int))0x7195B0)(1); ((void (__cdecl*)(int))0x719600)(0);
    ((void (__cdecl*)(int))0x719610)(0); ((void (__cdecl*)(int))0x719490)(style); ((void (__cdecl*)(float))0x7194D0)(W); ((void (__cdecl*)(float))0x7194E0)(W);
    ((void (__cdecl*)(int))0x719590)(1); ((void (__cdecl*)(uint32_t))0x719510)(Col(0, 0, 0, 255));
    ((void (__cdecl*)(float, float))0x719380)(s * .021f, s * .055f); ((void (__cdecl*)(uint32_t))0x719430)(c);
    ((void (__cdecl*)(float, float, const char*))0x71A700)(x, y, t);
}
static void AmmoText(const Item& i, char* o, size_t n) { if (Shoots(SlotOf(i.type)) && i.ammo > 0) snprintf(o, n, "%d", i.ammo); else o[0] = 0; }
static void DrawWheel() {
    if (!wheel.open || !MakeSlice()) return;
    float W = (float)Mem<int>(0xC17044), H = (float)Mem<int>(0xC17048), u = H / 448.f, cx = W / 2, cy = H / 2, R = 128 * u * cfg.size;
    float grow = (RealMs() - wheel.openedAt) / 120.f; if (grow > 1) grow = 1; R *= .9f + .1f * grow; int al = (int)(255 * grow); const float by = cy + R * 1.05f + 6 * u; // o texto fica embaixo: no meio ele cobria a cabeca do CJ
    static const char* const kinds[3][SECTORS] = {{"Pistola", "Arma longa", "Arma longa", "Arremesso", "Punhos", "Corpo a corpo", "Equipamento", "Outros"},
        {"Bone", "Bandana na cabeca", "Bandana no rosto", "Oculos", "Tirar", "Gorro ou boina", "Chapeu", "Capacete ou mascara"},
        {"Equipamento", "", "Hamburguer", "", "Frango", "", "Pizza", ""}};
    const bool items = wheel.page == PG_ITEMS; const bool bag = wheel.page == PG_PACK; const char* const* kind = kinds[items ? 1 : bag ? 2 : 0];
    const Item* sel = wheel.Now();
    {
        Drawing d; Drawing::Set(1, 0); float all[4] = {0, H, W, 0}; uint8_t dim[4] = {0, 0, 0, (uint8_t)(al * .35f)}; DrawRect(all, dim);
        float note[4] = {cx - 118 * u, by + 50 * u, cx + 118 * u, by - 3 * u}; uint8_t dark[4] = {0, 0, 0, (uint8_t)(al * .55f)}; DrawRect(note, dark);
        for (int s = 0; s < SECTORS; s++) {
            bool on = s == wheel.sel, full = wheel.p.n[s] > 0;
            // verde e dourado do proprio SA
            uint8_t rim[4] = {190, 200, 185, (uint8_t)(al * (full ? .55f : .3f))}, back[4] = {30, 35, 30, (uint8_t)(al * (full ? .86f : .62f))}, green[4] = {54, 104, 44, (uint8_t)(al * .92f)}, gold[4] = {225, 192, 105, (uint8_t)al};
            if (on) { DrawSlice(s, cx, cy, R, 1.05f, gold); DrawSlice(s, cx, cy, R, 1.02f, green); } else { DrawSlice(s, cx, cy, R, 1.012f, rim); DrawSlice(s, cx, cy, R, 1.f, back); } // a borda clara separa a roda do fundo no escuro
        }
        for (int s = 0; s < SECTORS; s++) if (wheel.p.n[s]) {
            const Item& i = wheel.p.item[s][wheel.idx[s]]; float a = s * 6.2831853f / SECTORS, x = cx + std::sin(a) * R * .73f, y = cy - std::cos(a) * R * .73f;
            uint8_t c[4] = {255, 255, 255, (uint8_t)(s == wheel.sel ? al : al * .8f)}; float z = R * (s == wheel.sel ? .36f : .31f);
            if (items) { if (i.type >= ACC) { const Family& f = FAMILY[i.type - ACC]; c[0] = f.r; c[1] = f.g; c[2] = f.b; } DrawIcon(s, x, y - 3 * u, z, c); }
            else if (i.type >= FOOD) { static const uint8_t tint[4][3] = {{232, 176, 100}, {226, 160, 84}, {240, 176, 72}, {130, 205, 95}}; int f = i.type - FOOD, k = f % 4 == 3 ? 3 : f / 4; memcpy(c, tint[k], 3); DrawIcon(8 + k, x, y - 3 * u, z, c); }
            else DrawWeapon(i.type, x, y - 3 * u, z, c);
        }
    }
    char b[96]; uint32_t white = Col(235, 235, 235, al), gold = Col(225, 192, 105, al), grey = Col(165, 165, 165, al), green = Col(130, 210, 110, al);
    for (int s = 0; s < SECTORS; s++) if (wheel.p.n[s]) {
        const Item& i = wheel.p.item[s][wheel.idx[s]]; float a = s * 6.2831853f / SECTORS, x = cx + std::sin(a) * R * .73f, y = cy - std::cos(a) * R * .73f + R * .13f;
        if (items) { if (IsWorn(i)) Text(x, y, 7 * u, green, 1, "em uso"); }
        else if (bag) { if (i.type < FOOD) Text(x, y, 7 * u, i.ammo ? green : grey, 1, i.ammo ? "vestido" : "guardado"); else { snprintf(b, sizeof b, "x%d", i.ammo); Text(x, y, 9 * u, white, 1, b); } }
        else { AmmoText(i, b, sizeof b); if (b[0]) Text(x, y, 9 * u, white, 1, b); }
        if (wheel.p.n[s] > 1) { snprintf(b, sizeof b, "%d/%d", wheel.idx[s] + 1, wheel.p.n[s]); Text(x, y - R * .33f, 7 * u, gold, 1, b); }
    }
    static const char* const tabs[PAGES] = {"ARMAS", "ACESSORIOS", "MOCHILA", "CASA"}; float ty = cy - R * 1.05f - 17 * u; int shown = 0, at = 0; for (bool k : canPage) shown += k;
    if (shown > 1) for (int k = 0; k < PAGES; k++) if (canPage[k]) Text(cx + (at++ - (shown - 1) / 2.f) * 72 * u, ty, 10 * u, k == wheel.page ? gold : grey, 1, tabs[k]);
    const char* name = "Escolha"; char more[96] = ""; bool act = false;
    if (sel) {
        if (items) {
            const int f = sel->type - ACC; name = f < 0 ? "Tirar tudo" : FAMILY[f].name; act = true;
            const char* way = f < 0 ? "" : StyleName(f, sel->ammo); snprintf(more, sizeof more, "%s%s%s", way, *way ? "   " : "", f < 0 || IsWorn(*sel) ? "Soltar: tirar" : "Soltar: colocar");
        } else if (bag) {
            const bool food = sel->type >= FOOD; name = food ? MealName(sel->type - FOOD) : WeaponName(sel->type); act = true;
            snprintf(more, sizeof more, food ? "Soltar: comer   Lanches %d/%d" : sel->ammo ? "Soltar: tirar" : "Soltar: vestir", pack.Meals(), cfg.meals);
        } else {
            name = WeaponName(sel->type); AmmoText(*sel, more, sizeof more);
            if (cfg.limit && IsLong(SlotOf(sel->type))) { size_t l = strlen(more); snprintf(more + l, sizeof more - l, "%sArmas longas %d/%d", l ? "   " : "", ReadBag(FindPlayerPed(-1)).Longs(), limiter.maxLong); }
        }
    } else if (items && SpecialSuit(FindPlayerPed(-1))) { name = "Roupa especial"; snprintf(more, sizeof more, "Troque de roupa antes"); }
    else if (wheel.sel >= 0) { // espaco vazio: diz como encher
        static const char* const food[] = {"Pegue um paraquedas", "", "Compre no Burger Shot", "", "Compre no Cluckin' Bell", "", "Compre na pizzaria", ""};
        const bool off = items && wheel.sel == AC_OFF; name = off ? "Nada para tirar" : "Vazio";
        snprintf(more, sizeof more, "%s", off ? "" : items ? "Compre nas lojas" : bag ? food[wheel.sel] : wheel.page == PG_HOME ? "Nada guardado aqui" : "Sem arma deste tipo");
    } else if (bag) snprintf(more, sizeof more, "Lanches %d/%d", pack.Meals(), cfg.meals);
    else if (items) { bool none = true; for (int k : wheel.p.n) if (k) none = false; if (none) { name = "Nada ainda"; snprintf(more, sizeof more, "Compre nas lojas"); } }
    Text(cx, by, 8 * u, gold, 1, wheel.sel >= 0 ? kind[wheel.sel] : ""); Text(cx, by + 9 * u, 12 * u, white, 1, name); if (more[0]) Text(cx, by + 25 * u, 9 * u, act ? green : white, 1, more);
    b[0] = 0; auto hint = [&](const char* t) { size_t l = strlen(b); snprintf(b + l, sizeof b - l, "%s%s", l ? "   " : "", t); };
    if (shown > 1) hint(lastPad ? "R1: aba" : "Botao direito: aba");
    if (wheel.sel >= 0 && wheel.p.n[wheel.sel] > 1) hint(lastPad ? "L2/R2: outro" : "Rodinha: outro");
    if (items && sel && sel->type >= ACC && FAMILY[sel->type - ACC].Count() > 1) hint(lastPad ? "Bolinha: jeito de usar" : "Clique: jeito de usar");
    if (b[0]) Text(cx, by + 38 * u, 8 * u, grey, 1, b);
    ((void (__cdecl*)())0x71A210)();
}

// Troca o destino de um CALL e guarda o anterior, para conviver com outros mods
static uintptr_t Chain(uintptr_t at, void* to, const char* name) {
    if (Mem<uint8_t>(at) != 0xE8) { Log("ERRO: %s (%08X) ja foi alterado por outro mod", name, (unsigned)at); return 0; }
    DWORD old; if (!VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old)) { Log("ERRO: VirtualProtect em %s", name); return 0; }
    uintptr_t prev = at + 5 + Mem<int32_t>(at + 1); Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)to - at - 5);
    VirtualProtect((void*)at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("ok: %s (anterior %08X)", name, (unsigned)prev); return prev;
}

// Um arquivo por save. O Mod Loader troca o CreateFileA dos .asi e estraga o caminho de arquivos novos: o endereco vem direto do Windows
static decltype(&CreateFileA) OpenFile_;
static bool SavePath(const char* game, char* out, size_t n) {
    const char* b = game; for (const char* q = game; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    if (!*b) return false;
    int len = snprintf(out, n, "%s\\saves\\%s.arsenal", modDir, b); return len > 0 && (size_t)len < n;
}
struct Whole { SaveFile s; Accessories a; SavedPack k; };
static bool ReadFrom(const char* path, Whole& s) { // aceita os arquivos mais antigos, sem os acessorios ou a mochila
    HANDLE f = OpenFile_(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    memset((void*)&s, 0, sizeof s); DWORD n = 0; bool ok = ReadFile(f, &s, sizeof s, &n, nullptr) && n >= sizeof s.s; CloseHandle(f); return ok;
}
static void WriteHome(uint32_t ms) {
    char path[MAX_PATH]; snprintf(path, MAX_PATH, "%s\\saves", modDir); CreateDirectoryA(path, nullptr); Whole s, r; memset((void*)&s, 0, sizeof s); s.s.Fill(home, told, ms); s.a.own = owned; s.a.magic = 0x53434341; s.a.sum = s.a.Sum(); s.k.p = pack; s.k.magic = 0x4B434150; s.k.sum = s.k.Sum(); DWORD err = 0;
    if (SavePath((const char*)0xC16DB8, path, MAX_PATH)) for (int k = 0; k < 3; k++) {
        HANDLE f = OpenFile_(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) { DWORD n = 0; bool ok = WriteFile(f, &s, sizeof s, &n, nullptr) && n == sizeof s; err = GetLastError(); CloseHandle(f); if (ok && ReadFrom(path, r) && !memcmp(&r, &s, sizeof s)) { Log("salvo em %s, %d armas em casa", path, home.Count()); return; } }
        else err = GetLastError();
        Sleep(30);
    }
    Log("ERRO: as armas de casa nao foram salvas, erro do Windows %u", (unsigned)err); saveFailed = true;
}
static uintptr_t prevSave, prevLoad, prevGame, prevHud, prevPads;
static bool __cdecl OnSave(int a) {
    uint32_t ms = Mem<uint32_t>(GAME_MS); bool ok = ((bool (__cdecl*)(int))prevSave)(a);
    if (ok && cfg.save) WriteHome(ms);
    return ok;
}
static bool __cdecl OnLoad(bool* a) {
    bool ok = ((bool (__cdecl*)(bool*))prevLoad)(a); char path[MAX_PATH]; pendingLoad = 1;
    if (ok && cfg.save && SavePath((const char*)0xC15FC8, path, MAX_PATH)) {
        Whole w; bool got = ReadFrom(path, w); if (got) { loaded = w.s; if (w.k.Valid()) loadedPack = w.k.p; else loadedPack.Reset(); }
        if (!got) Log("save carregado, sem armas guardadas");
        else if (!loaded.Valid(Mem<uint32_t>(GAME_MS))) Log("aviso: %s nao e deste save, ignorado", path);
        else { pendingLoad = 2; Log("carregado de %s, %d armas em casa", path, loaded.home.Count()); }
    }
    return ok;
}

static void Forget() { hold.Reset(); wheel.Reset(); homeModelCount = 0; slowSet = -1; limiter.Reset(); swapAt = askedAt = 0; swapDone = false; holstered = 0; drawAt = 0; showStatus = boughtNow = false; stored = 0; mealUntil = 0; lastPage = 0; }
static void Tick() {
    static uint8_t* lastPed; static uint32_t lastMs; static bool cjWas; uint8_t* ped = FindPlayerPed(-1); uint32_t now = Mem<uint32_t>(GAME_MS);
    if (!ped) { lastPed = nullptr; return; }
    if (pendingLoad) { Forget(); home.Reset(); pack.Reset(); told = 0; owned = 0; memset(lastStyle, 0, sizeof lastStyle); if (pendingLoad == 2) { home = loaded.home; told = loaded.told; pack = loadedPack; } pendingLoad = 0; lastPed = ped; lastMs = now; }
    if (ped != lastPed || now < lastMs) { Forget(); home.Reset(); pack.Reset(); told = 0; owned = 0; memset(lastStyle, 0, sizeof lastStyle); Log("jogo novo"); } // comecou outro jogo
    lastPed = ped; static uint32_t step; bool early = now >= lastMs && now - step < 100 && step <= now; lastMs = now; if (early) return;
    step = now;
    if (saveFailed) { saveFailed = false; Say("ArsenalSA: as armas de casa ~r~nao foram salvas~w~ neste save."); }
    bool cj = IsCj(ped); if (!cj || !Playing(ped)) { limiter.known = false; cjWas = false; return; } // jogando com a namorada, preso ou no hospital
    if (!cjWas) { cjWas = true; limiter.known = false; }
    static uint32_t learnAt; if (cfg.items && now - learnAt > 1000) { learnAt = now; Learn(ped); }
    if (!wheel.open) Enforce(ped, now, Mission());
    if (home.Count() && !(told & 2) && !Mission() && !InCar(ped) && AtHome(Pos(ped)) && !Mem<int>(0xBAA474)) {
        told |= 2; Say(lastPad ? "Segure ~y~L1~w~ perto do disquete e aperte ~y~R1~w~ ate CASA para pegar as armas guardadas." : "Segure ~y~TAB~w~ perto do disquete e clique com o ~y~botao direito~w~ ate CASA para pegar as armas guardadas.");
    }
}
static void __cdecl OnPads() { ((void (__cdecl*)())prevPads)(); if (cfg.wheel) PollWheel(); }
static void __cdecl OnGame() { ((void (__cdecl*)())prevGame)(); Tick(); if (prevBuy) AfterBuy(); }
static void __cdecl OnHud()  { ((void (__cdecl*)())prevHud)(); DrawWheel(); }

// O jogo mostra o status com L1 segurado. Como o L1 agora abre a roda, a resposta vem da tecla escolhida para ele
static uintptr_t prevStatus;
static int16_t __thiscall OnStatus(uint8_t* pad, uint8_t* ped) {
    int16_t& l1 = Mem<int16_t>((uintptr_t)pad + 8); int16_t was = l1; l1 = wheel.open ? 0 : showStatus ? 255 : ped && InCar(ped) ? was : 0; // no carro continua como era
    int16_t r = ((int16_t (__thiscall*)(uint8_t*, uint8_t*))prevStatus)(pad, ped); l1 = was; return r;
}
static __attribute__((noinline)) void Install() {
    prevGame = Chain(0x53E981, (void*)OnGame, "logica"); if (!prevGame) return;
    prevLoad = Chain(0x53C70B, (void*)OnLoad, "carregar save"); if (prevLoad) prevSave = Chain(0x619081, (void*)OnSave, "salvar");
    if (!prevSave) { cfg.limit = 0; Log("sem o save, o limite fica desligado para nao perder armas"); }
    if (cfg.limit && !(prevCan = Chain(0x457CB3, (void*)OnCanPickUp, "armas do chao"))) cfg.limit = 0;
    if (cfg.wheel && cfg.pack && !(prevBuy = Chain(0x46BCD7, (void*)OnBuy, "lanchonete"))) cfg.meals = 0;
    if (cfg.wheel) { prevHud = Chain(0x53E4FF, (void*)OnHud, "desenho"); if (prevHud) prevPads = Chain(0x53BEE6, (void*)OnPads, "controles"); if (prevPads) prevStatus = Chain(0x58FC24, (void*)OnStatus, "status"); }
}
static int I(const char* s, const char* k, int d, int lo, int hi) { int v = GetPrivateProfileIntA(s, k, d, iniPath); return v < lo ? lo : v > hi ? hi : v; }
static void LoadConfig() {
    cfg.on = I("Geral", "Ligado", 1, 0, 1); cfg.sound = I("Geral", "Som", 1, 0, 1); cfg.save = 1;
    cfg.limit = I("Limite", "Ligado", 1, 0, 1); limiter.maxLong = I("Limite", "ArmasLongas", 2, 1, 5); cfg.home = (float)I("Limite", "DistanciaDoDisquete", 12, 3, 50);
    cfg.wheel = I("Roda", "Ligada", 1, 0, 1); cfg.slow = I("Roda", "Velocidade", 25, 5, 100); cfg.hold = I("Roda", "MilissegundosParaAbrir", 180, 50, 1000); cfg.size = I("Roda", "Tamanho", 100, 50, 150) / 100.f;
    cfg.items = I("Roda", "Acessorios", 1, 0, 1); cfg.pack = I("Roda", "Mochila", 1, 0, 1); cfg.meals = I("Roda", "Lanches", 6, 0, 30); cfg.holster = I("Controles", "ToqueGuardaArma", 1, 0, 1); cfg.detonate = I("Controles", "SetaDireitaDetona", 1, 0, 1);
    char v[16]; GetPrivateProfileStringA("Controles", "BotaoStatus", "BAIXO", v, sizeof v, iniPath); static const char* const arrows[] = {"NENHUM", "CIMA", "BAIXO", "ESQUERDA", "DIREITA"};
    for (int i = 0; i < 5; i++) if (!lstrcmpiA(v, arrows[i])) cfg.statusPad = i;
    GetPrivateProfileStringA("Controles", "TeclaStatus", "I", v, sizeof v, iniPath); if (v[0] >= 'a' && v[0] <= 'z') v[0] -= 32; cfg.statusKey = !v[1] && ((v[0] >= 'A' && v[0] <= 'Z') || (v[0] >= '0' && v[0] <= '9')) ? v[0] : 0;
    GetPrivateProfileStringA("Roda", "Tecla", "TAB", v, sizeof v, iniPath); if (v[0] >= 'a' && v[0] <= 'z') v[0] -= 32;
    if (!v[1] && ((v[0] >= 'A' && v[0] <= 'Z') || (v[0] >= '0' && v[0] <= '9'))) cfg.key = v[0];
    static const struct { const char* n; int b; } pads[] = {{"L1", 0x100}, {"R1", 0x200}, {"L3", 0x40}, {"R3", 0x80}, {"NENHUM", 0}};
    GetPrivateProfileStringA("Roda", "Botao", "L1", v, sizeof v, iniPath); for (auto& p : pads) if (!lstrcmpiA(v, p.n)) cfg.pad = p.b;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH - 4); char* dot = strrchr(p, '.'); if (dot) *dot = 0;
    snprintf(iniPath, MAX_PATH, "%s.ini", p); snprintf(logPath, MAX_PATH, "%s.log", p);
    char* bar = strrchr(p, '\\'); if (bar) snprintf(modDir, MAX_PATH, "%.*s", (int)(bar - p), p);
    char last[MAX_PATH + 16]; snprintf(last, sizeof last, "%s.anterior.log", p); MoveFileExA(logPath, last, MOVEFILE_REPLACE_EXISTING);
    Log("ArsenalSA v0.3.3");
    if (GetModuleHandleA(nullptr) != (HMODULE)0x400000 || (Mem<uint32_t>(0x82457C) != 0x94BF && Mem<uint32_t>(0x8245BC) != 0x94BF)) { Log("ERRO: este mod precisa do GTA SA 1.0 US"); return TRUE; }
    home.Reset(); Forget(); LoadConfig();
    OpenFile_ = reinterpret_cast<decltype(OpenFile_)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileA")));
    if (!OpenFile_) { Log("ERRO: CreateFileA"); return TRUE; }
    if (!cfg.on) { Log("desligado no ini"); return TRUE; }
    Install(); Log("limite %d (%d longas), roda %d", cfg.limit, limiter.maxLong, cfg.wheel); return TRUE;
}
