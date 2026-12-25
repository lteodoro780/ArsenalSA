#include "logic.h"
#include <cstdio>
static int bad; 
#define OK(c) do { if (!(c)) { bad++; printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)
#include <initializer_list>
static Bag B(int cur, std::initializer_list<Gun> l) { Bag b = {}; b.cur = cur; for (auto g : l) b.g[SlotOf(g.type)] = g; return b; }
int main() {
    OK(SlotOf(31) == 5 && SlotOf(32) == 4 && SlotOf(24) == 2 && SlotOf(38) == 7 && SlotOf(39) == 8 && SlotOf(40) == 12 && SlotOf(46) == 11 && SlotOf(41) == 9 && SlotOf(14) == 10 && SlotOf(19) == -1 && SlotOf(9) == 1);
    Limiter l; l.Reset(); Bag b = B(5, {{24, 50}, {25, 20}, {31, 100}}); OK(l.Watch(b) == -1); OK(l.Victim(b, -1, false) == -1);
    OK(!l.Fits(b, 34)); OK(l.Fits(b, 27)); OK(l.Fits(b, 22)); OK(l.Fits(b, 16)); OK(l.Fits(b, 30));
    b.g[4] = {29, 60}; int f = l.Watch(b); OK(f == 4); OK(l.Victim(b, f, false) == 3); OK(l.Victim(b, f, true) == 5); // comprou na loja / trocou no chao
    b.cur = 2; OK(l.Victim(b, 4, true) == 3); // pistola na mao: sai a longa menos usada
    l.Reset(); Bag all = B(6, {{22, 9}, {25, 9}, {28, 9}, {30, 9}, {34, 9}, {35, 9}}); l.Watch(all); int out = 0, v; while ((v = l.Victim(all, -1, false)) >= 0 && out < 9) { all.g[v] = {0, 0}; l.Watch(all); out++; }
    OK(out == 3 && all.g[5].type == 30 && all.g[6].type == 34 && all.g[2].type == 22);
    Home h; h.Reset(); h.Put(31, 90); h.Put(31, 20); h.Put(0, 5); h.Put(1, 0); OK(h.Count() == 2 && h.ammo[31] == 110); Gun g = h.Take(31); OK(g.ammo == 110 && h.Count() == 1 && h.Take(31).type == 0);
    OK(SectorAt(0, -1) == 0 && SectorAt(1, -1) == 1 && SectorAt(1, 0) == 2 && SectorAt(0, 1) == 4 && SectorAt(-1, 0) == 6 && SectorAt(-1, -1) == 7);
    Page p; p.FromBag(B(2, {{24, 50}, {25, 20}, {31, 100}, {16, 0}, {4, 1}, {46, 1}})); OK(p.n[SE_PISTOL] == 1 && p.n[SE_LONG1] == 1 && p.n[SE_LONG2] == 1 && p.n[SE_THROW] == 0 && p.n[SE_MELEE] == 1 && p.n[SE_OTHER] == 1 && p.n[SE_FIST] == 1);
    Wheel w; w.Open(p, 31, 0); OK(w.sel == SE_LONG2 && w.Now()->type == 31); w.Stick(0, -1); OK(w.Now()->type == 24); OK(!w.Stick(.1f, .1f)); w.Mouse(0, 500); OK(w.sel == SE_FIST && w.Now()->type == 0); w.Mouse(100, -60); OK(w.sel == SE_LONG2);
    w.Stick(.7f, .7f); OK(w.sel == SE_THROW && !w.Now());
    Bag m = B(5, {{25, 9}, {28, 9}, {31, 9}, {34, 9}, {35, 9}}); p.FromBag(m); OK(p.n[SE_LONG1] == 3 && p.n[SE_LONG2] == 2); w.Open(p, 25, 0); OK(w.Cycle(1) && w.Now()->type == 31 && w.Cycle(-1) && w.Cycle(-1) && w.Now()->type == 35);
    Hold k; k.Reset(); OK(k.Step(true, true, 100, 180) == 0 && k.Hide()); OK(k.Step(false, true, 200, 180) == Hold::TAP); k.Step(true, true, 300, 180); OK(k.Step(true, true, 480, 180) == Hold::OPEN && k.Step(false, true, 900, 180) == Hold::CLOSE);
    k.Step(true, false, 1000, 180); OK(!k.Hide()); OK(k.Step(true, true, 2000, 180) == 0 && k.Step(false, true, 2100, 180) == 0); k.Step(true, true, 3000, 180); k.Step(true, true, 3300, 180); OK(k.Step(true, false, 3400, 180) == Hold::CLOSE && !k.Hide());
    SaveFile s; s.Fill(h, 1, 5000); OK(s.Valid(5000) && s.Valid(9000) && !s.Valid(4999)); s.home.ammo[3]++; OK(!s.Valid(5000));
    { int per[SECTORS] = {}; for (auto& f : FAMILY) { per[f.sector]++; OK(f.Count() >= 1 && (f.part == PART_FACE || f.part == PART_HAT)); } for (int i = 0; i < SECTORS; i++) { OK(per[i] <= 12); OK((i == AC_OFF) == !per[i]); }
      int h = -1; for (int f = 0; f < FAMILIES; f++) if (!strcmp(FAMILY[f].st[0].tex, "bandred3")) h = f;
      OK(h > 0 && FAMILY[h - 1].sector == AC_BANDHEAD && !strcmp(FAMILY[h - 1].st[1].tex, "bandred2"));
      uint8_t last[64] = {}; last[0] = 2; Worn n = {{-1, -1}, {0, 0}}, on = {{h, 0}, {0, 0}}; on.style[1] = 3; Page q; AccPage(q, 0, n, last); int any = 0; for (int i : q.n) any += i; OK(!any);
      AccPage(q, 3 | 3ull << (h - 1), n, last); OK(q.n[AC_CAP] == 2 && q.item[AC_CAP][0].ammo == 2 && q.n[AC_BANDFACE] == 1 && !q.n[AC_OFF]); on.family[1] = 0; AccPage(q, 1, on, last); OK(q.item[AC_CAP][0].ammo == 3 && q.n[AC_OFF] == 1); }
    { Pack k; k.Reset(); Page q; PackPage(q, k, 31); int any = 0; for (int i : q.n) any += i; OK(!any && !k.Any()); PackPage(q, k, 46); OK(q.n[BG_GEAR] == 1 && q.item[0][0].ammo == 1);
      k.gear[0] = 1; k.food[1] = 2; k.food[11] = 1; PackPage(q, k, 46); OK(q.n[0] == 2 && q.item[0][1].type == 44 && !q.item[0][1].ammo && q.n[BG_BURGER] == 1 && q.item[BG_BURGER][0].ammo == 2 && q.item[BG_PIZZA][0].type == FOOD + 11 && k.Meals() == 3 && k.Any());
      SavedPack z; memset((void*)&z, 0, sizeof z); OK(!z.Valid()); z.p = k; z.magic = 0x4B434150; z.sum = z.Sum(); OK(z.Valid()); z.p.food[1]++; OK(!z.Valid());
      p.FromBag(B(2, {{24, 50}, {46, 1}}), true); OK(!p.n[SE_OTHER]); p.FromBag(B(2, {{24, 50}, {44, 1}}), true); OK(p.n[SE_OTHER] == 1); }
    puts(bad ? "COM FALHAS" : "tudo certo"); return bad;
}
