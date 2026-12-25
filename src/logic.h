// Regras do ArsenalSA, sem nada do jogo: da para testar fora dele (test.cpp)
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <initializer_list>
enum { SLOTS = 13, WEAPONS = 47, SECTORS = 8 };

// Espaco do jogo em que cada arma fica (o mesmo que o weapon.dat usa); -1 = nao e arma de carregar
inline int SlotOf(int w) {
    static const int8_t s[WEAPONS] = {0,0, 1,1,1,1,1,1,1,1, 10,10,10,10,10,10, 8,8,8, -1,-1,-1, 2,2,2, 3,3,3, 4,4, 5,5, 4, 6,6, 7,7,7,7, 8, 12, 9,9,9, 11,11,11};
    return w >= 0 && w < WEAPONS ? s[w] : -1;
}
inline bool IsLong(int slot) { return slot >= 3 && slot <= 7; } // escopetas, submetralhadoras, fuzis, rifles e pesadas
inline bool Shoots(int slot) { return slot >= 2 && slot <= 9; } // tem municao que interessa mostrar

struct Gun { int type, ammo; };
struct Bag { Gun g[SLOTS]; int cur; int Longs() const { int n = 0; for (int s = 3; s <= 7; s++) n += g[s].type > 0; return n; } };

// Reserva de casa: o que nao coube. type = indice, ammo < 0 = nao tem
struct Home {
    int16_t have[WEAPONS]; int32_t ammo[WEAPONS];
    void Reset() { memset(this, 0, sizeof *this); }
    void Put(int w, int a) { if (SlotOf(w) <= 0 && w != 1) return; have[w] = 1; ammo[w] += a > 0 ? a : 0; if (ammo[w] > 9999) ammo[w] = 9999; }
    Gun Take(int w) { if (w <= 0 || w >= WEAPONS || !have[w]) return {0, 0}; Gun g = {w, ammo[w]}; have[w] = 0; ammo[w] = 0; return g; }
    int Count() const { int n = 0; for (int i = 0; i < WEAPONS; i++) n += have[i] != 0; return n; }
};

// Quem sai quando passa do limite. Guarda quando cada arma longa esteve na mao pela ultima vez
struct Limiter {
    int maxLong = 2; uint32_t used[SLOTS]; int seen[SLOTS]; bool known; uint32_t tick;
    void Reset() { memset(used, 0, sizeof used); memset(seen, 0, sizeof seen); known = false; tick = 0; }
    // Olhar de novo as armas; devolve o espaco que chegou agora, ou -1
    int Watch(const Bag& b) {
        int fresh = -1; tick++;
        for (int s = 3; s <= 7; s++) { int t = b.g[s].type; if (known && t > 0 && t != seen[s]) { fresh = s; used[s] = tick; } if (t <= 0) used[s] = 0; seen[s] = t > 0 ? t : 0; }
        if (b.cur >= 3 && b.cur <= 7) used[b.cur] = tick;
        known = true; return fresh;
    }
    // Espaco que deve sair para caber no limite: nunca a que acabou de chegar, e a da mao so quando a troca foi pedida
    int Victim(const Bag& b, int keep, bool dropHeld) const {
        if (b.Longs() <= maxLong) return -1;
        if (dropHeld && IsLong(b.cur) && b.cur != keep && b.g[b.cur].type > 0) return b.cur;
        static const int order[] = {7, 6, 3, 4, 5}; int best = -1; // empate: guarda antes as menos usadas no dia a dia
        for (int s : order) if (b.g[s].type > 0 && s != keep && s != b.cur && (best < 0 || used[s] < used[best])) best = s;
        return best >= 0 ? best : b.cur != keep && IsLong(b.cur) ? b.cur : -1;
    }
    bool Fits(const Bag& b, int w) const { int s = SlotOf(w); return !IsLong(s) || b.g[s].type > 0 || b.Longs() < maxLong; }
};

// Roda: 8 espacos, a partir do topo e no sentido do relogio
enum Sector { SE_PISTOL, SE_LONG1, SE_LONG2, SE_THROW, SE_FIST, SE_MELEE, SE_GEAR, SE_OTHER };
struct Item { int type, ammo; };
struct Page { // o que aparece em cada espaco; com mais de um, da para passar entre eles
    Item item[SECTORS][12]; int n[SECTORS];
    void Clear() { memset(n, 0, sizeof n); }
    void Add(int sec, int t, int a) { if (n[sec] < 12) item[sec][n[sec]++] = {t, a}; }
    void Put(int t, int a, int& longs) {
        int s = SlotOf(t);
        switch (s) {
        case 0: Add(SE_FIST, t, a); break;   case 1: Add(SE_MELEE, t, a); break;
        case 2: Add(SE_PISTOL, t, a); break; case 8: Add(SE_THROW, t, a); break;
        case 9: Add(SE_GEAR, t, a); break;   case 10: case 11: case 12: Add(SE_OTHER, t, a); break;
        default: if (IsLong(s)) Add(longs++ & 1 ? SE_LONG2 : SE_LONG1, t, a);
        }
    }
    void FromBag(const Bag& b, bool pack = false) { // pack: o paraquedas fica na aba da mochila
        Clear(); int longs = 0; Add(SE_FIST, 0, 0); if (b.g[0].type > 0) Add(SE_FIST, b.g[0].type, 0);
        for (int s = 1; s < SLOTS; s++) if (b.g[s].type > 0 && (!Shoots(s) || b.g[s].ammo > 0) && !(pack && b.g[s].type == 46)) Put(b.g[s].type, b.g[s].ammo, longs);
    }
    void FromHome(const Home& h) { Clear(); int longs = 0; for (int w = 1; w < WEAPONS; w++) if (h.have[w]) Put(w, h.ammo[w], longs); }
};
inline int SectorAt(float x, float y) { // x para a direita, y para baixo
    float a = std::atan2(x, -y) * (SECTORS / 6.2831853f); int s = (int)std::floor(a + .5f); return (s % SECTORS + SECTORS) % SECTORS;
}
struct Wheel {
    bool open; int sel, page, idx[SECTORS]; float mx, my; uint32_t openedAt; Page p;
    void Reset() { open = false; sel = -1; page = 0; mx = my = 0; memset(idx, 0, sizeof idx); p.Clear(); }
    void Fix() { for (int s = 0; s < SECTORS; s++) if (idx[s] >= p.n[s]) idx[s] = p.n[s] ? p.n[s] - 1 : 0; }
    void Point(int type) { for (int s = 0; s < SECTORS; s++) for (int i = 0; i < p.n[s]; i++) if (p.item[s][i].type == type) { sel = s; idx[s] = i; return; } }
    void Open(const Page& pg, int held, uint32_t t) { Reset(); open = true; openedAt = t; p = pg; Point(held > 0 ? held : 0); }
    void Tab(const Page& pg, int n) { p = pg; page = n; memset(idx, 0, sizeof idx); mx = my = 0; sel = -1; } // nada escolhido: soltar sem mexer nao troca nada
    void Page_(const Page& pg, int n, int held) { p = pg; page = n; memset(idx, 0, sizeof idx); mx = my = 0; if (n) { sel = -1; for (int s = 0; s < SECTORS && sel < 0; s++) if (p.n[s]) sel = s; } else Point(held); }
    bool Stick(float x, float y) { if (x * x + y * y < .3f) return false; return Pick(SectorAt(x, y)); } // -1 a 1
    bool Mouse(float dx, float dy) { // o movimento empurra um ponteiro invisivel preso num circulo
        mx += dx; my += dy; float d = std::sqrt(mx * mx + my * my); const float R = 60; if (d > R) { mx *= R / d; my *= R / d; d = R; }
        return d < 22 ? false : Pick(SectorAt(mx, my));
    }
    bool Pick(int s) { if (s == sel) return false; sel = s; return true; }
    bool Cycle(int d) { if (sel < 0 || p.n[sel] < 2) return false; idx[sel] = (idx[sel] + d + p.n[sel]) % p.n[sel]; return true; }
    const Item* Now() const { return sel >= 0 && p.n[sel] ? &p.item[sel][idx[sel]] : nullptr; }
};

// Botao da roda: o toque curto continua valendo para o jogo, e so segurar abre
struct Hold {
    enum Out { NOTHING, OPEN, CLOSE, TAP }; bool down, mine, dead; uint32_t at;
    void Reset() { down = mine = dead = false; at = 0; }
    Out Step(bool now, bool allowed, uint32_t t, uint32_t wait) {
        if (now && !down) { down = true; at = t; mine = false; dead = !allowed; return NOTHING; } // apertou quando nao podia: o jogo recebe tudo
        if (now) { if (mine && !allowed) { mine = false; dead = true; return CLOSE; } if (!mine && !dead && allowed && t - at >= wait) { mine = true; return OPEN; } return NOTHING; }
        if (!down) return NOTHING;
        bool was = mine, d = dead; Reset(); return was ? CLOSE : d ? NOTHING : TAP;
    }
    bool Hide() const { return down && !dead; }
};

// Acessorios. As pecas e os modelos sao os do proprio jogo (data/shopping.dat); os jeitos de usar um bone tambem ja vem prontos nele
enum { PART_FACE = 15, PART_HAT = 16, PART_SPECIAL = 17, ACC = 1000, STYLES = 5 };
enum AccSector { AC_CAP, AC_BANDHEAD, AC_BANDFACE, AC_GLASSES, AC_OFF, AC_BEANIE, AC_HAT, AC_HELMET };
struct Style { const char *tex, *model; };
struct Family { const char* name; uint8_t sector, part, r, g, b; Style st[STYLES]; int Count() const { int n = 0; while (n < STYLES && st[n].tex) n++; return n; } };
#define CAP(name, r, g, b, t) {name, AC_CAP, PART_HAT, r, g, b, {{t, "cap"}, {t "back", "capback"}, {t "side", "capside"}, {t "over", "capovereye"}, {t "up", "caprimup"}}}
#define ONE(name, sec, part, r, g, b, t, m) {name, sec, part, r, g, b, {{t, m}}}
#define BANDS(name, r, g, b, t) {name, AC_BANDHEAD, PART_HAT, r, g, b, {{t, "bandana"}, {t "2", "bandknots"}}}, {name, AC_BANDFACE, PART_FACE, r, g, b, {{t "3", "bandmask"}}}
static const Family FAMILY[] = {
    CAP("Bone verde", 70, 160, 70, "capgang"), CAP("Bone vermelho", 210, 50, 50, "capred"), CAP("Bone azul", 70, 110, 215, "capblue"), CAP("Bone Zip", 225, 225, 225, "capzip"), CAP("Bone preto", 95, 95, 95, "capblk"),
    ONE("Bone de caminhoneiro", AC_CAP, PART_HAT, 215, 190, 130, "captruck", "captruck"),
    BANDS("Bandana verde", 70, 160, 70, "bandgang"), BANDS("Bandana vermelha", 210, 50, 50, "bandred"), BANDS("Bandana azul", 70, 110, 215, "bandblue"), BANDS("Bandana preta", 95, 95, 95, "bandblack"),
    ONE("Oculos claros", AC_GLASSES, PART_FACE, 225, 225, 225, "glasses01", "glasses01"), ONE("Oculos escuros", AC_GLASSES, PART_FACE, 95, 95, 95, "glasses01dark", "glasses01"),
    ONE("Oculos finos", AC_GLASSES, PART_FACE, 225, 225, 225, "glasses04", "glasses04"), ONE("Oculos finos escuros", AC_GLASSES, PART_FACE, 95, 95, 95, "glasses04dark", "glasses04"),
    ONE("Oculos grandes", AC_GLASSES, PART_FACE, 225, 225, 225, "glasses03", "glasses03"), ONE("Oculos vermelhos", AC_GLASSES, PART_FACE, 210, 50, 50, "glasses03red", "glasses03"),
    ONE("Oculos azuis", AC_GLASSES, PART_FACE, 70, 110, 215, "glasses03blue", "glasses03"), ONE("Oculos grandes escuros", AC_GLASSES, PART_FACE, 95, 95, 95, "glasses03dark", "glasses03"),
    ONE("Oculos de luxo", AC_GLASSES, PART_FACE, 225, 192, 105, "glasses05", "glasses03"), ONE("Oculos de luxo escuros", AC_GLASSES, PART_FACE, 150, 125, 70, "glasses05dark", "glasses03"),
    ONE("Gorro preto", AC_BEANIE, PART_HAT, 95, 95, 95, "skullyblk", "skullycap"), ONE("Gorro verde", AC_BEANIE, PART_HAT, 70, 160, 70, "skullygrn", "skullycap"), ONE("Gorro de la", AC_BEANIE, PART_HAT, 90, 140, 80, "capknitgrn", "capknit"),
    ONE("Boina vermelha", AC_BEANIE, PART_HAT, 210, 50, 50, "beretred", "beret"), ONE("Boina preta", AC_BEANIE, PART_HAT, 95, 95, 95, "beretblk", "beret"),
    ONE("Chapeu de cauboi", AC_HAT, PART_HAT, 190, 150, 100, "cowboy", "cowboy"), ONE("Chapeu de tigre", AC_HAT, PART_HAT, 230, 150, 60, "hattiger", "cowboy"),
    ONE("Chapeu Manc preto", AC_HAT, PART_HAT, 95, 95, 95, "hatmancblk", "hatmanc"), ONE("Chapeu Manc xadrez", AC_HAT, PART_HAT, 190, 160, 120, "hatmancplaid", "hatmanc"),
    ONE("Trilby escuro", AC_HAT, PART_HAT, 95, 95, 95, "trilbydrk", "trilby"), ONE("Trilby claro", AC_HAT, PART_HAT, 225, 210, 180, "trilbylght", "trilby"),
    ONE("Chapeu-coco", AC_HAT, PART_HAT, 95, 95, 95, "bowler", "bowler"), ONE("Chapeu-coco vermelho", AC_HAT, PART_HAT, 210, 50, 50, "bowlerred", "bowler"), ONE("Chapeu-coco azul", AC_HAT, PART_HAT, 70, 110, 215, "bowlerblue", "bowler"),
    ONE("Chapeu-coco amarelo", AC_HAT, PART_HAT, 230, 200, 70, "bowleryellow", "bowler"), ONE("Chapeu-coco verde", AC_HAT, PART_HAT, 70, 160, 70, "bowlergang", "bowler"),
    ONE("Palheta", AC_HAT, PART_HAT, 230, 210, 160, "boater", "boater"),
    ONE("Capacete", AC_HELMET, PART_HAT, 225, 225, 225, "helmet", "helmet"), ONE("Capacete de motocross", AC_HELMET, PART_HAT, 210, 120, 50, "moto", "moto"), ONE("Capacete de motoqueiro", AC_HELMET, PART_HAT, 95, 95, 95, "bikerhelmet", "bikerhelmet"),
    ONE("Protetor de boxe", AC_HELMET, PART_HAT, 210, 50, 50, "boxingcap", "boxingcap"), ONE("Mascara de hoquei", AC_HELMET, PART_HAT, 235, 235, 235, "hockey", "hockeymask"),
    ONE("Mascara do Zorro", AC_HELMET, PART_FACE, 95, 95, 95, "zorro", "zorromask"), ONE("Tapa-olho", AC_HELMET, PART_FACE, 95, 95, 95, "eyepatch", "eyepatch"), ONE("Oculos com bigode", AC_HELMET, PART_FACE, 225, 190, 160, "groucho", "grouchos"),
};
enum { FAMILIES = sizeof FAMILY / sizeof *FAMILY };
static_assert(FAMILIES <= 64, "um bit para cada");
inline const char* StyleName(int f, int st) {
    static const char* const cap[] = {"Aba para frente", "Aba para tras", "Aba de lado", "Aba sobre o olho", "Aba levantada"}, *const band[] = {"Lisa", "Com no"};
    return FAMILY[f].Count() < 2 ? "" : FAMILY[f].sector == AC_CAP ? cap[st] : band[st];
}
struct Worn { int family[2], style[2]; }; // [0] rosto, [1] cabeca; -1 = nada desta lista
inline void AccPage(Page& p, uint64_t own, const Worn& w, const uint8_t* last) {
    p.Clear(); if (w.family[0] >= 0 || w.family[1] >= 0) p.Add(AC_OFF, 0, 0);
    for (int f = 0; f < FAMILIES; f++) if (own >> f & 1) { int k = FAMILY[f].part - PART_FACE; p.Add(FAMILY[f].sector, ACC + f, w.family[k] == f ? w.style[k] : last[f]); }
}

// Mochila: lanches comprados nas lanchonetes e o que ocupa o espaco 11 (oculos especiais e paraquedas)
enum { FOOD = 2000, FOODS = 12, GEARS = 3, GEAR0 = 44, CHUTE = 46, BG_GEAR = 0, BG_BURGER = 2, BG_CHICKEN = 4, BG_PIZZA = 6 };
struct Meal { const char *key, *gxt; }; // nome no shopping.dat e no texto do jogo; a cada quatro, a ultima e a salada
static const Meal MEALS[FOODS] = {{"burgerlow", "BURLOW"}, {"burgermed", "BURMED"}, {"burgerhigh", "BURHIG"}, {"burger_healthy", "BURHEAL"},
    {"clucklow", "CLULOW"}, {"cluckmed", "CLUMED"}, {"cluckhigh", "CLUHIG"}, {"cluck_healthy", "CLUHEAL"}, {"pizzalow", "PIZLOW"}, {"pizzamed", "PIZMED"}, {"pizzahigh", "PIZHIG"}, {"pizza_healthy", "PIZHEAL"}};
struct Pack {
    int16_t food[FOODS], gear[GEARS], pad;
    void Reset() { memset((void*)this, 0, sizeof *this); }
    int Meals() const { int n = 0; for (int f : food) n += f; return n; }
    bool Any() const { int n = Meals(); for (int g : gear) n += g; return n > 0; }
};
struct SavedPack { uint32_t magic, sum; Pack p; uint32_t Sum() const { uint32_t h = 2166136261u; for (size_t i = 0; i < sizeof p; i++) h = (h ^ ((const uint8_t*)&p)[i]) * 16777619u; return h; } bool Valid() const { return magic == 0x4B434150 && sum == Sum(); } };
inline bool IsGear(int t) { return t >= GEAR0 && t < GEAR0 + GEARS; }
inline void PackPage(Page& p, const Pack& k, int worn) { // ammo: 1 = vestido; nos lanches, quantos
    p.Clear(); for (int g : {46, 44, 45}) if (g == worn || k.gear[g - GEAR0]) p.Add(BG_GEAR, g, g == worn);
    for (int f = 0; f < FOODS; f++) if (k.food[f] > 0) p.Add(BG_BURGER + f / 4 * 2, FOOD + f, k.food[f]);
}

struct Accessories { uint32_t magic, sum; uint64_t own; uint32_t Sum() const { return 0x9E3779B9u ^ (uint32_t)own * 31 ^ (uint32_t)(own >> 32); } bool Valid() const { return magic == 0x53434341 && sum == Sum(); } };
struct SaveFile {
    uint32_t magic, version, sum, ms; Home home; int32_t told;
    enum : uint32_t { MAGIC = 0x4E535241, VERSION = 1 };
    uint32_t Sum() const { uint32_t h = 2166136261u; const uint8_t* p = (const uint8_t*)&ms; for (size_t i = 0; i < sizeof *this - 12; i++) h = (h ^ p[i]) * 16777619u; return h; }
    void Fill(const Home& a, int t, uint32_t now) { memset((void*)this, 0, sizeof *this); magic = MAGIC; version = VERSION; ms = now; home = a; told = t; sum = Sum(); }
    // Um save mais novo que o arquivo ainda e o mesmo jogo, salvo com o mod desligado. Mais velho e outro jogo
    bool Valid(uint32_t gameMs) const { return magic == MAGIC && version == VERSION && sum == Sum() && ms <= gameMs; }
};
