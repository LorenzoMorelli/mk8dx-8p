# Step 9 – Piano definitivo: effetti del kart (E) + effetti a schermo/Calamaro (A) per P5-P8

Analisi statica del main 4.0.1 (offset = main decompresso; IPS = offset + 0x100), 4 dic 2026. Nessuna modifica al codice.
Base: step9_effetti_kart.md (§1-§5, misure in Eden), step9_schermo_visibilita.md (A1-A4). Parole originali lette da `main.bin`.
Decisioni gia' prese dal maintainer: E3a in versione FEDELE; la cella vuota (5P/7P) mostra gli effetti dei kart che inquadra, come la
quarta cella del 3P originale.

## 0. Sintesi
- **La maschera viste del kart (0x1427b4) e' scritta da 0x16d500**, funzione di visibilita' per vista del kart, srotolata sulle viste
  0..3 (tre rami, ognuno con 4 blocchi `orr/and w8,#1|2|4|8` su KartUnit+0x48). All'inizio gara 0x16cf70 azzera +0x48 e chiama
  0x16d500(1,1,0) → 0xf. **Non e' un `(1<<n)-1` ne' una costante: e' il quarto limite "4 viste srotolate"** [VERIFICATO 0x16cfbc, 0x16cfc0,
  0x16d570/0x16d5b0/0x16d5f0/0x16d624].
- La stessa maschera e' copiata **ogni frame** nella maschera viste (`handle+0xf8`) delle parti effetto del kart (0x16da1c → 0x173074 →
  0x125d48) e, tramite 0xe0c14/0xe0c7c, in quella dell'effetto del pilota. Con 0xf **tutti** gli effetti del kart (anche il fuoco del
  Pallottolo, gruppo 0 sempre acceso) sono esclusi dalle viste 4..7: e' un quarto limite (L4) che si aggiunge a L1-L3 di
  step9_effetti_kart.md [VERIFICATO la catena; IPOTESI forte che nn::vfx confronti `+0xf8` con `1 << vista`, stessa semantica di 0x10f190].
- Patch nuova **M** (trampolino su 0x16d500) che ripete i tre rami per le viste 4..4+Used()-1 (celle dei giocatori e cella vuota): e' il
  prerequisito di E3a ed e' gia' da sola una correzione (fuoco del Pallottolo, parti a gruppo 0, effetto del pilota, oggetto 0x1278c).
- Piano in 3 passi (+1 opzionale), 16 hook (1 trampolino + 15 inline): passo 1 = M; passo 2 = E1, E2, E3a, E3b, E3c; passo 3 = E3d (con
  dentro A4), A1 (5 siti), A2 (2 siti); passo 4 opzionale = E4 (Lakitu).

## 1. Chi scrive la maschera e chi la legge
### 1.1 Oggetti [VERIFICATO salvo dove indicato]
- `unit` = oggetto kart della lista del gestore: `[[0x7e7434()+0x190+4*8]+0x238]+0x50+k*8` (0x108dc8..0x108dd8; stessa lettura della
  misura fxm). `0x1427b4(unit)` = `KU+0x45 ? KU+0x48 : 0` con `KU = [[unit+0x48]+8]`.
- `KU` (chiamato KartUnit nelle note precedenti) = `x20` di 0x16d500: `KU+0x8` = Vehicle (+0xa8 kart, +0xac vista propria, +0x50/+0x60/+0x70
  modelli, +0x1cc stato), `KU+0x10` = pilota, `KU+0x44/+0x45/+0x46` flag, **`KU+0x48` maschera viste** [IPOTESI forte che il KU di 0x1427b4 e
  quello di 0x16d500 coincidano: stessi campi +0x45/+0x48 letti in 0x16cfd8/0x16da68 accanto a `KU+8`].
### 1.2 Scrittori di KU+0x48
| sito | quando | valore |
|---|---|---|
| 0x16cfbc `str wzr,[x19,#0x48]` + 0x16cfc0 `bl 0x16d500` (a=1,b=1,c=0) | init/reset del kart (0x16cf70), poi `KU+0x45 = KU+0x46 = 1` (0x16cfd0) | 0xf |
| 0x16d500(KU, a, b, c) scrittura unica 0x16d808 `str w8,[x20,#0x48]` | da 0x16cd14 (calc): 0x16ce00 (a=1,b=1,c=0, una volta finche' `Vehicle+0x1cc & 0x400001 == 0`, latch KU+0x46) e 0x16ce4c (stato 0x400001: a = `+0x1f0<1.0 \|\| +0xe9` o flag di camera, b = `!(+0x1cc & 0x400000)`, c = camera tipo 2) | bit 0..3 |
Tre rami di 0x16d500, per v = 0..3 srotolato, con `own = Vehicle+0xac`:
- a = 1: `0x173020(Veh, 1, v)`; `0xe0c14(pil, 1, (own==v && !c) || b, v)`; `m |= 1<<v`;
- a = 0, c = 1: `0x173020(Veh, 0, v)`; `0xe0c14(pil, 0, b, v)`; `m &= ~(1<<v)`;
- a = 0, c = 0: `s = own==v`; `0x173020(Veh, s, v)`; `0xe0c14(pil, s, s || b, v)`; bit v = s.
Poi coda `b 0x121b18([Veh+0x50], a)` (maschera della moneta di battaglia da `1 << Vehicle+0xac`).
0x173020 → 0x121b0c/0x68fa38, 0x141330, 0x116d68 e 0xe0c14 → 0x68fa38 + `pil+0x1508 → +0xc |= 1<<v`: tutte con `lsl …, v` su maschere
u16, **nessun clamp a 4** [VERIFICATO 0x68fa58, 0x14135c, 0x116d80, 0xe0c4c] → funzionano per v = 4..7 sui modelli a 8 viste (ModelCreateHook).
### 1.3 Lettori della maschera (effetti dei bit in piu')
| lettore | cosa fa | effetto dei bit 4..7 |
|---|---|---|
| 0x16da1c (per frame, da 0x16ce58) → 0x173074(Veh, KU+0x45 ? KU+0x48 : 0) → 0x125d48(`[[Veh+0x50]+0x68]`, m) | `handle+0xf8 = m` (strh) per le parti agg+0x8/+0x18/+0x20/+0x28/+0x30 (user +0x18 → handle +0x120) | **le parti effetto di tutti i kart diventano disegnabili nelle viste 4..7** (oggi escluse). E' voluto. |
| 0x16cfe4 → 0x173074 | idem all'init | idem |
| 0x16da9c → 0xe0c7c(pil, w20) | `effetto pilota +0xf8 = pil+0x1508+0xc` (riempito da 0xe0c14) | effetto del pilota visibile nelle viste 4..7 |
| 0x12850 in 0x1278c (oggetto con +0x71 ∈ {1,5,6}, +0x5c = kart; risorse "WaterSplash/SandSplash/LavaSplash/WallSplash" nel ctor 0x121e8..) | maschera modello 0x68fb7c e `effetto+0xf8`; per v 0..3 toglie il bit se l'alfa per vista (0x1427e0) e' 0 | spruzzi legati al kart visibili nelle celle 5-8 (oggi no), senza dissolvenza per vista (l'array alfa `+0x288`, conteggio `+0x280`, ha clamp alla voce 0) [IPOTESI sull'identita' dell'oggetto] |
| 0x108e30 in 0x108a2c | test di visibilita' per vista (E3a) | serve a E3a |
| modelli del kart e del pilota (0x173020/0xe0c14 dentro 0x16d500) | visibilita' per vista | celle 5-8: kart di P5 nascosto agli altri nei casi "solo vista propria" (Boo/stato 0x400001), nascosto ovunque nel ramo c=1. Corregge in parte il bug B (step9_schermo §4.1). |
Ricerca `ldrb …#0x45` seguito da `ldr …#0x48` nell'intero main: solo 0x1427bc, 0x16cfd8, 0x16da80 (+0x91ada8, altra classe) [VERIFICATO].
Nessun suono o ombra trovato tra i lettori [IPOTESI: altri lettori diretti di KU+0x48 con un'altra base non si possono escludere al 100%].

### 1.4 Estensione nel flusso originale (patch M)
Trampolino su 0x16d500 (prima parola `a9bc5ff8` `stp x24,x23,[sp,#-0x40]!`): dopo `Orig`, se `view8::split`, ripete i tre rami per
v = 4..4+proto::Used()-1 con le stesse chiamate (0x173020, 0xe0c14) e aggiorna i bit v di KU+0x48. **Vista propria**: `Vehicle+0xac` vale -1
per P5-P8 (step9_schermo §4); se si usasse -1 il ramo c=0 nasconderebbe P5 anche nella propria cella (= kart che sparisce). Quindi M usa
`own = Vehicle+0xac >= 0 ? Vehicle+0xac : 4+j se kartOf[4+j] == Vehicle+0xa8`, senza scrivere `+0xac` (scriverla e' la B(a), 908 letture da
censire: decisione separata, §6). La cella vuota non e' vista propria di nessun kart: nel ramo a=1 riceve il bit, negli altri no (come la
vista 3 del 3P, dove nessun Vehicle+0xac vale 3).
Perche' il trampolino e non l'inline su 0x16d808: alla convergenza w21 (b) e w22 (c) sono gia' sovrascritti nel ramo a=1 (0x16d604) [VERIFICATO].

```cpp
/* M (step9_piano_effetti.md §1.4): 0x16d500(KU, a, b, c) visibilita' del kart per le viste 0..3 srotolata; qui le viste 4..4+Used()-1 */
namespace fx8 {
    static int OwnView(uint8_t* veh) {
        int own = *(int32_t*)(veh + 0xac);
        if (own >= 0) return own;
        int k = *(int32_t*)(veh + 0xa8);
        for (int l = 4; l < view8::nLocal && l < 8; l++) if (view8::kartOf[l] == k) return l;
        return -1;
    }
    static int mLog;
}
HOOK_DEFINE_TRAMPOLINE(KartViewMask8Hook) {               /* 0x16d500 a9bc5ff8 */
    static void Callback(uint8_t* ku, uint32_t a, uint32_t b, uint32_t c) {
        Orig(ku, a, b, c);
        if (!view8::split || !ku) return;
        uint8_t* veh = *(uint8_t**)(ku + 0x8); uint8_t* pil = *(uint8_t**)(ku + 0x10);
        if (!veh || !pil) return;
        auto vis = mk8dx::Fn<void (*)(uint8_t*, bool, int)>(0x173020);
        auto pvis = mk8dx::Fn<void (*)(uint8_t*, bool, bool, int)>(0xe0c14);
        int own = fx8::OwnView(veh);
        uint32_t m = *(uint32_t*)(ku + 0x48);
        for (int v = 4; v < 4 + proto::Used(); v++) {
            bool s = own == v;
            if (a & 1)      { vis(veh, true, v);  pvis(pil, true, (s && !(c & 1)) || (b & 1), v); m |= 1u << v; }
            else if (c & 1) { vis(veh, false, v); pvis(pil, false, b & 1, v);                     m &= ~(1u << v); }
            else            { vis(veh, s, v);     pvis(pil, s, s || (b & 1), v);                  m = s ? (m | 1u << v) : (m & ~(1u << v)); }
        }
        *(uint32_t*)(ku + 0x48) = m;
        if (fx8::mLog < 16) { fx8::mLog++; Logging.Log("[mk8dx-8p] fx8 M: kart %d a=%u b=%u c=%u vista propria %d maschera 0x%x",
                                                        *(int32_t*)(veh + 0xa8), a & 1, b & 1, c & 1, own, m); }
    }
};
```
Registri/ABI: w1..w3 come argomenti C (il gioco li testa con `tbz …,#0` / `and #1`). Attivazione solo con `view8::split`.
Rischio: basso-medio. (1) Se 0x16cf70 girasse prima di SceneInitRaceHook (split = 0) la maschera resterebbe 0xf fino al primo cambio di
stato [IPOTESI: le parti nascono dopo SceneInitRaceHook (misurato), il reset del kart presumibilmente anche]: il log `fx8 M` lo mostra.
(2) Modelli del kart/pilota nelle celle 5-8 ora seguono gli stati del gioco (Boo, ramo c=1): da guardare nella prova (§5).

## 2. Piano unificato delle patch
Convenzioni: `j = 0..proto::Used()-1`, vista R `v = 4+j` (= layer `proto::layer[j]`, indice 4+j confermato dal log "proto: collega"),
layer 2D `hud8::layer2d[j]`, viewport della Scene "estesa" `hud8::extraVp[j]` = `{idx 5+j, slot, active, type, locSlot, kart}` (scritto da
SceneInitRaceHook; per la cella vuota `kart = 0`, come vp3 nel 3P). Cella vuota: `v == spect::View()`. `rlm = [0x3c46d4()+0x420]`.
Ogni hook: verifica della parola originale prima dell'installazione, gruppo disattivato e log se diversa. Tutti inerti senza `view8::split`.
Regola G3: gli hook inline girano PRIMA dell'istruzione agganciata; lo stub salva NZCV.

| id | sito | parola | tipo | registri | funzione |
|---|---|---|---|---|---|
| M | 0x16d500 | a9bc5ff8 | trampolino | argomenti | maschera viste del kart a 8 bit (§1.4) |
| E1 | 0x1264a8 `ldp x29,x30,[sp,#0x10]` | a9417bfd | inline | legge X19 user, X20 parte; scrive `user+0x224` | indice di vista 4..7 del proprietario |
| E2 | 0x104b08 `str w8,[x0,#0x3c]` | b9003c08 | inline | legge X0 emettitore, X22 user; scrive W8 | maschera "solo/tranne vista propria" a 8 bit |
| E3a | 0x108fb4 `bl 0x3c46d4` | 940aedc8 | inline | legge X19 = dir (sys+0x268) | visibilita' kart per le viste 4..7 (array della mod) |
| E3b | 0x109170 `ldr w8,[x19,#0x1a8]` | b941aa68 | inline | X19 dir, X20 rlm | svuota le liste delle viste 4..7 + gruppi 0, 5, 0x16+v; 2D: 0x1e, 0x34+v (contiene A4 a) |
| E3c | 0x1092ac `ldrb w8,[x25,#0x16c]` | 3945b328 | inline | X20 rlm, X22 k; scrive W26 | gruppo 0xa+k nelle viste 4..7 dove k e' visibile |
| E3d | 0x109610 `ldp x29,x30,[sp,#0x60]` | a9467bfd | inline | X20 rlm | gruppo 0x1f+k (effetti a schermo) nella cella del kart k (= A4 b) |
| A1 | 0x14ecc4 / 0x14f000 / 0x14f094 / 0x14f534 / 0x14fcdc (`cmn wN,#1`) | 310006bf / 3100079f / 310006df / 310006ff / 310006ff | inline x5 | slot in W21 / W28 / W22 / W23 / W23; oggetto in X19 (X21 a 0x14fcdc) | slot locale 4..7 per l'oggetto effetti a schermo |
| A2 | 0x14f0b4 / 0x14fcfc `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline x2 | W9 = slot+2 | layer 3D Sub4..7 (slot 14..17) per lo slot 4..7 |
| E4 (opz.) | 0x10f184 `strb w9,[x10,#0xfa]` | 3903e949 | inline | W21 = slot, scrive W9 (gruppo) e W8 (maschera, scritta a 0x10f190) | effetti del Lakitu 5-8 solo nella propria cella |
| A3 | 0x14ecfc | 2a1503e1 | nessuna | – | lasciato al clamp del gioco (voce 0, solo percorsi 0x25/0x78 e solo con settings+8 = 4/7) |
Hook temporanei fxm su 0x126308 e 0x1093e4 da togliere: nessuna sovrapposizione (E1 e' dentro 0x126308 ma a un altro sito; E3d e' un
inline su 0x109610, non un trampolino su 0x1093e4 come proponeva A4).

### 2.1 E1 – indice di vista del proprietario [VERIFICATO sito e registri: 0x126314 `mov x19,x1`, 0x126318 `mov x20,x0`]
Il gioco scrive `user+0x224 = i` per lo slot locale i = 0..3 se `viewport(Scene+0xb0[i]).kart == part.kart+0xa8` e `+0x224 < 0`.
```cpp
HOOK_DEFINE_INLINE(FxOwnerView8Hook) {                    /* 0x1264a8 a9417bfd: fine di 0x126308(parte, user) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* user = (uint8_t*)ctx->X[19]; uint8_t* part = (uint8_t*)ctx->X[20];
        if (!user || !part || *(int32_t*)(user + 0x224) >= 0) return;
        uint8_t* kart = *(uint8_t**)(part + 0x8); if (!kart) return;
        int k = *(int32_t*)(kart + 0xa8);
        for (int v = 4; v < view8::nLocal && v < 8; v++)
            if (hud8::extraVp[v - 4].active && view8::kartOf[v] == k) { *(int32_t*)(user + 0x224) = v; break; }
        /* log: prime 8 scritture "fx8 E1: user %p kart %d -> vista %d" */
    }
};
```
Cella vuota: mai (nessun kart proprio; nel 3P il kart 0 della vista 3 e' gia' preso dallo slot di P1). Lettori di `user+0x224` nel codice
effetti [VERIFICATO, ricerca su 0x100000-0x170000 e 0x8c0000-0x8d0000]: 0x104ad0/0x104aec (E2), 0x125b34, 0x13079c, 0x133240/0x1332bc/
0x133338 (tutti `0x16 + idx` → gruppi 0x1a..0x1d, accesi da E3b). Altri `+0x224` del main sono di altre classi (Lakitu 0x10f53c, ecc.).
Rischio: basso.

### 2.2 E2 – maschera dell'emettitore [VERIFICATO 0x104ab8..0x104b08; tab_A 0xf23820 = {0,1,2,4,8}, tab_B 0xf23840 = {-1,14,13,11,7}]
```cpp
HOOK_DEFINE_INLINE(FxEmitterMask8Hook) {                  /* 0x104b08 b9003c08 `str w8,[x0,#0x3c]` in 0x104a40 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* em = (uint8_t*)ctx->X[0]; uint8_t* user = (uint8_t*)ctx->X[22];
        uint8_t* res = *(uint8_t**)(em + 0x1e0); uint32_t* fl = res ? *(uint32_t**)(res + 0x318) : nullptr;
        if (!fl) return;                                   /* qui non si arriva senza fl (0x104ac0) */
        int idx = *(int32_t*)(user + 0x224);
        if (*fl & 1)      ctx->W[8] = (idx < 0 || idx > 7) ? 0u : 1u << idx;                       /* solo vista propria */
        else if (*fl & 2) ctx->W[8] = (idx < 0 || idx > 7) ? ~0u : (~(1u << idx) & 0xffu);       /* tranne la vista propria */
    }
};
```
Per idx -1 i valori sono quelli del gioco; per idx 0..3 il "tranne" acquista i bit 4..7 (gli emettitori "per gli altri" di P1-P4 compaiono
nelle celle 5-8); per idx 4..7 la tabella a 8 voci che il gioco avrebbe con N = 8. Rischio: basso (solo alla creazione del set).

### 2.3 E3a – visibilita' dei kart per le viste 4..7, versione fedele
Ciclo del gioco 0x108b60..0x108fa0 per lo slot x27 (riassunto, [VERIFICATO] indirizzo per indirizzo):
1. viewport = Scene+0x3c[Scene+0xb0[x27]] (clamp `cmp #5`); esce dal ciclo se slot -1 o `(vp+0x40 | 2) != 3`; kart proprio x24 = vp+0x4c,
   esce se -1.
2. layer = `ls->[0x48][x27+2]` (0x108b94; `ls` = `*[GOT 0x12fa5e0]`), controllo di tipo vt+0x10 con il tipo statico `[GOT 0x12fbf38]`.
3. occhio: `0x619698(cam, &eye, &zero)` con cam = `layer+0x68` (o la camera di default `[GOT 0x12fa5e8]`), zero = vec3 nullo (0x108c10/14):
   la funzione trasforma il punto locale (0,0,0) → posizione della camera nel mondo.
4. `dist[12] = 0` (0x108c28..30); se `vt+0x50` della proiezione `layer+0x70` restituisce non-zero la vista e' saltata (0x108c48).
5. buffer frustum `sp+0x78`, 0x234 byte (la variabile successiva e' `x29-0xc0 = sp+0x2b0`), inizializzato cosi' (offset dal buffer):
   - `+0x1a4 + i*0x10`, i = 0..5: vec3 copiato da `*[GOT 0x12fa178]` (= {1.0, 0.0, 0.0}, 0xf57358), e `+0x1b0 + i*0x10` = 0 (u32);
   - `+0x200` = 0; `+0x204,+0x208,+0x20c` = FLT_MAX; `+0x210,+0x214,+0x218` = -FLT_MAX; `+0x21c,+0x220,+0x224` = FLT_MAX;
     `+0x228,+0x22c,+0x230` = -FLT_MAX (0x108d0c..0x108d4c; FLT_MAX = 0x7f7fffff, -FLT_MAX = 0xff7fffff).
   - `+0x00..+0x1a3`: non inizializzati dal gioco, scritti da `0x67702c(buf, [layer+0x68]+8, [layer+0x70])` (copia la matrice 3x4 della
     vista a +0x00, poi 0xc9e54(buf+0x30…) e 0x677d48(buf, proiezione)).
6. per k < `dir+0x1a8`: `unit` (§1.1); se `0x1426a0(unit)+0x40 == 0` → flag 0 (non contato); se `!(0x1427b4(unit) & (1<<x27))` → 0;
   se k == proprio → `dist[k] = 0`, flag 1, non contato; altrimenti `pos = unit->vt[1](unit)` (0x108e70), `0x109630(buf, pos, 10.0)`
   (sfera nel frustum), `dist[k] = |eye-pos|` (sempre memorizzata se nel frustum), flag 1 e conteggio++ solo se `dist < *(float*)0xed5a2c`
   (= 1000.0).
7. finche' conteggio > limite: tra i k con flag e `dist[k] > 0` toglie il piu' lontano (0x108f34..0x108f9c); limite = `sp+0x6c`
   (0x108a88..0x108ae0): `modo = Scene+0xcc`, `f = u16 [0x86f7d4()+0x24]`; `(f&8 && modo==1) → 2`; altrimenti `modo==1 → 1`,
   `(modo==0 && f&8) → 1`, `modo==2 → 1`, resto `→ 3`. La mod forza `Scene+0xcc = 2` con split → **limite 1** (come il 4P).

Camera per le viste extra: `proto::layer[j]+0x68` = `proto::cam[j]` (0x60 B, matrice di vista a +8, aggiornata con 0x619a08) e
`+0x70` = `proto::proj[j]` (0xc0 B, copiata da `m+0x238`), create con il ctor 0x68d0e4 dei Layer3D (main.cpp `proto::Create`): stesse
strutture delle viste 0..3 [VERIFICATO in main.cpp]. Sono riscritte ogni frame da `proto::PerFrame` (RlmFrameHook): DescCam/RelCam per le
celle di P5-P8, SpectCam per la cella vuota [IPOTESI: ordine RlmFrame / 0x108a2c nello stesso frame non misurato; al piu' un frame di ritardo,
come le camere del gioco]. Viewport: `hud8::extraVp[j]` (active, kart) al posto di `Scene+0x3c[...]`: per la cella vuota kart = 0, quindi
come nel 3P il kart 0 conta come "proprio" (sempre visibile se ha il bit della vista) piu' il kart piu' vicino nel frustum.

```cpp
namespace fx8 {
    static uint8_t vis[4][12];                              /* come dir+0x148 per le viste 4..7 */
    static uint8_t* Unit(int k) {
        uint8_t* g = mk8dx::Fn<uint8_t* (*)()>(0x7e7434)(); uint8_t* s = g ? *(uint8_t**)(g + 0x190 + 4 * 8) : nullptr;
        uint8_t* t = s ? *(uint8_t**)(s + 0x238) : nullptr;
        return t && k >= 0 && k < 12 ? *(uint8_t**)(t + 0x50 + k * 8) : nullptr;
    }
    static int Limit() {                                    /* 0x108a88..0x108ae0 */
        uint8_t* sc = mk8dx::Fn<uint8_t* (*)()>(0x8ace60)(); int mode = *(int32_t*)(sc + 0xcc);
        bool f8 = *(uint16_t*)(mk8dx::Fn<uint8_t* (*)()>(0x86f7d4)() + 0x24) & 8;
        if (f8 && mode == 1) return 2;
        if (mode == 1 || (mode == 0 && f8) || mode == 2) return 1;
        return 3;
    }
    static void InitFrustum(uint8_t* b) {                   /* 0x108c6c..0x108d4c */
        const float* x = *(const float**)(mk8dx::Base() + 0x12fa178);
        for (int i = 0; i < 6; i++) { memcpy(b + 0x1a4 + i * 0x10, x, 12); *(uint32_t*)(b + 0x1b0 + i * 0x10) = 0; }
        uint32_t* a = (uint32_t*)(b + 0x200); a[0] = 0;
        for (int i = 0; i < 3; i++) { a[1 + i] = 0x7f7fffff; a[4 + i] = 0xff7fffff; a[7 + i] = 0x7f7fffff; a[10 + i] = 0xff7fffff; }
    }
}
HOOK_DEFINE_INLINE(FxKartVis8Hook) {                      /* 0x108fb4 940aedc8: prima istruzione dopo il ciclo x27 < 4 di 0x108a2c */
    static void Callback(exl::hook::InlineCtx* ctx) {
        memset(fx8::vis, 0, sizeof(fx8::vis));
        if (!view8::split) return;
        uint8_t* dir = (uint8_t*)ctx->X[19];               /* x19 = [sp+0x70] = dir a ogni uscita dal ciclo (0x108b48/0x108e38/0x108e64) */
        int nk = *(int32_t*)(dir + 0x1a8), lim = fx8::Limit();
        for (int j = 0; j < proto::Used(); j++) {
            const auto& vp = hud8::extraVp[j];
            if ((vp.active | 2) != 3 || vp.kart < 0) continue;          /* come 0x108b74 / 0x108b84 */
            uint8_t* ly = proto::layer[j]; if (!ly) continue;
            uint8_t* cam = *(uint8_t**)(ly + 0x68); uint8_t* pj = *(uint8_t**)(ly + 0x70);
            float eye[3], zero[3] = {0, 0, 0}, dist[12] = {};
            mk8dx::Fn<void (*)(void*, float*, const float*)>(0x619698)(cam ? cam : *(uint8_t**)(mk8dx::Base() + 0x12fa5e8), eye, zero);
            if (!cam || !pj) continue;
            if ((*(uint32_t (**)(void*))(*(uintptr_t*)pj + 0x50))(pj)) continue;    /* 0x108c38..0x108c48 */
            alignas(16) uint8_t fr[0x240];
            fx8::InitFrustum(fr);
            mk8dx::Fn<void (*)(void*, void*, void*)>(0x67702c)(fr, cam + 8, pj);
            int v = 4 + j, cnt = 0; uint8_t* row = fx8::vis[j];
            float far = *(float*)(mk8dx::Base() + 0xed5a2c);
            for (int k = 0; k < nk && k < 12; k++) {
                uint8_t* u = fx8::Unit(k); row[k] = 0;
                if (!u || !*(uint8_t*)(mk8dx::Fn<uint8_t* (*)(uint8_t*)>(0x1426a0)(u) + 0x40)) continue;
                if (!(mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x1427b4)(u) & (1u << v))) continue;
                if (k == vp.kart) { dist[k] = 0; row[k] = 1; continue; }
                const float* p = (*(const float* (**)(uint8_t*))(*(uintptr_t*)u + 0x8))(u);
                if (!mk8dx::Fn<bool (*)(void*, const float*, float)>(0x109630)(fr, p, 10.0f)) continue;
                float dx = eye[0] - p[0], dy = eye[1] - p[1], dz = eye[2] - p[2];
                dist[k] = __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
                if (dist[k] < far) { row[k] = 1; cnt++; }
            }
            while (cnt > lim) {                            /* 0x108f34..0x108f9c */
                int w = -1; float best = 0;
                for (int k = 0; k < nk && k < 12; k++) if (row[k] && dist[k] > best) { best = dist[k]; w = k; }
                if (w < 0) break;
                row[w] = 0; cnt--;
            }
        }
        /* log ogni 600 frame: "fx8 E3a: vista %d kart proprio %d visibili %s" */
    }
};
```
Il controllo di tipo vt+0x10 del layer e' omesso: i layer sono quelli della mod (Layer3D, ctor 0x68d0e4) e nel gioco il ramo "tipo sbagliato"
porterebbe a leggere `[0+0x68]` [VERIFICATO 0x108bf4/0x108c00]. Rischio: medio (stack 0x240 B nella callback; chiamate float alle funzioni
del gioco); senza M nessun kart ha il bit 4..7 e E3a restituisce tutto 0 (per questo M e' nel passo 1).

### 2.4 E3b – gruppi fissi per le viste 4..7 (= A4 a) [VERIFICATO sequenza 0x108fd4..0x10916c]
```cpp
HOOK_DEFINE_INLINE(FxViewGroups8Hook) {                   /* 0x109170 b941aa68: subito dopo l'ultima 0x3ce580(rlm, 0x37, 3) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; if (!rlm) return;
        auto clr = mk8dx::Fn<void (*)(uint8_t*, int)>(0x3ce558); auto add = mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528);
        auto clr2 = mk8dx::Fn<void (*)(uint8_t*)>(0x3c8b1c);     auto add2 = mk8dx::Fn<void (*)(uint8_t*, int)>(0x3c8b34);
        for (int j = 0; j < proto::Used(); j++) {
            int v = 4 + j; uint8_t* l2 = hud8::layer2d[j];
            clr(rlm, v); add(rlm, 0, v); add(rlm, 5, v);
            if (l2) { clr2(l2); add2(l2, 0x1e); }
            add(rlm, 0x16 + v, v);                         /* 0x1a..0x1d: gruppo "solo vista propria" (0x13069c, 0x125b34, 0x133240) */
            if (l2) add2(l2, 0x34 + v);                    /* 0x38..0x3b */
        }
    }
};
```
La cella vuota riceve 0, 5, 0x1e e i gruppi per vista come la vista 3 del 3P (il gioco li aggiunge comunque per v = 0..3). Lo svuotamento e'
obbligatorio (0x6ef3b0 accoda senza limite, 32 voci). 0x3ce528 non ha clamp per v < R+0xf0 = 8 [VERIFICATO step9_effetti §1.4]; per il 2D si
usano i layer della mod perche' 0x3ce580/0x3ce668 hanno clamp `slot >= 4 → 0`. Gruppi 0x1a..0x1d / 0x38..0x3b liberi [IPOTESI forte:
nessuno dei 50 siti `strb …,[x?,#0xfa]` li usa come costante (unica scrittura variabile non risolta: 0x485df4, codice di menu); mai visti
nelle liste delle viste 0..3 (misura §5 di step9_effetti)]. Rischio: basso.

### 2.5 E3c – gruppo del kart k nelle viste dove e' visibile [VERIFICATO 0x109240..0x1092ec]
```cpp
HOOK_DEFINE_INLINE(FxKartGroup8Hook) {                    /* 0x1092ac 3945b328: prima del test della vista 3 nel ciclo per kart */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; int k = (int)ctx->X[22];
        if (!rlm || k < 0 || k >= 12) return;
        for (int j = 0; j < proto::Used(); j++)
            if (fx8::vis[j][k]) { mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528)(rlm, 0xa + k, 4 + j); ctx->W[26] = 1; }
    }
};
```
Con `W26 = 1` il gioco prende da solo il ramo "visibile in qualche vista" (0x1092e8 `tbz w26` non salta; 0x1092ec `b.lt` con i flag di
`cmp w9,#1`): toglie il bit 0x40 e chiama 0x125ffc/0x126058(…,0). W26 non e' letto prima. Rischio: basso.

### 2.6 E3d – effetti a schermo del kart nella sua cella (= A4 b) [VERIFICATO 0x109434..0x109514, 0x10954c..0x10960c]
Il gioco, per lo slot i, usa la pila del director `clamp4(vp.idx)` (0x109480 `cmp w27,#4; csel …,xzr,lo`). Le celle extra hanno
`vp.idx = 5+j`: **il clamp del gioco stesso le porta sulla pila 0**, quindi la condizione fedele e' "pila 0 con nodo in cima di tipo 1"
(gara normale; tipo 2 = intro, gia' usato da `proto::IntroActive()`), piu' `!0x142378(unit)`.
```cpp
HOOK_DEFINE_INLINE(FxScreenGroup8Hook) {                  /* 0x109610 a9467bfd: uscita di 0x1093e4 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* rlm = (uint8_t*)ctx->X[20]; if (!rlm) return;
        uint8_t* c = mk8dx::Fn<uint8_t* (*)()>(0xc7a48)(); uint8_t* d = c ? *(uint8_t**)(c + 0x1f8) : nullptr;
        if (!d || *(int32_t*)(d + 0x80) < 1) return;                      /* pila clamp4(5+j) = 0 */
        uint8_t* head = *(uint8_t**)(d + 0x78); if (!head || *(int32_t*)(head - 0x10 + 0xc) != 1) return;
        for (int j = 0; j < proto::Used(); j++) {
            int v = 4 + j; const auto& vp = hud8::extraVp[j];
            if ((vp.active | 2) != 3 || vp.kart < 0 || v == spect::View()) continue;   /* cella vuota: vedi §6, decisione D2 */
            uint8_t* u = fx8::Unit(vp.kart);
            if (!u || (mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x142378)(u) & 1)) continue;
            mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x3ce528)(rlm, 0x1f + vp.kart, v);
            if (hud8::layer2d[j]) mk8dx::Fn<void (*)(uint8_t*, int)>(0x3c8b34)(hud8::layer2d[j], 0x1f + vp.kart);
        }
    }
};
```
Le liste delle viste 4..7 sono gia' state svuotate da E3b nello stesso frame (0x108a2c gira prima di 0x1093e4: 0x1084ac/0x1084b4 e
0x10816c/0x108174) [VERIFICATO]. Effetto collaterale: quando P1 taglia il traguardo e la pila 0 cambia tipo, P5-P8 perdono gli effetti a
schermo anche se ancora in gara [IPOTESI sul tipo dei nodi dopo l'arrivo]. Rischio: medio-basso.

### 2.7 A1 – slot locale dell'oggetto effetti a schermo (5 siti) [VERIFICATO; correzione: a 0x14fcdc l'oggetto e' X21, non X19 (0x14fcbc)]
```cpp
template <int RS, int RO> struct ScreenSlot8 {             /* RS = registro slot, RO = registro oggetto (+0x3a4 = kart) */
    static void Fix(exl::hook::InlineCtx* ctx) {
        if (!view8::split || (int32_t)ctx->W[RS] != -1) return;
        int k = *(int32_t*)((uint8_t*)ctx->X[RO] + 0x3a4);
        for (int v = 4; v < view8::nLocal && v < 8; v++)
            if (hud8::extraVp[v - 4].active && view8::kartOf[v] == k) { ctx->W[RS] = v; return; }
    }
};
/* 0x14ecc4 <21,19>, 0x14f000 <28,19>, 0x14f094 <22,19>, 0x14f534 <23,19>, 0x14fcdc <23,21>: un HOOK_DEFINE_INLINE per sito */
```
Prima di un `cmn`: nessun flag vivo. Usi dello slot dopo: 0x108968 (A3, voce 0), trigger +0x250 (nessun indice), `layerSystem[slot+2]`
(A2), creazione ScreenSnow (nessun indice). Rischio: basso.

### 2.8 A2 – layer 3D della cella [VERIFICATO 0x14f0a8..0x14f0c0, 0x14fcf0..0x14fd08]
```cpp
HOOK_DEFINE_INLINE(ScreenLayer8Hook) {                    /* 0x14f0b4 e 0x14fcfc 8b29cd0b `add x11,x8,w9,sxtw #3` */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int s = (int32_t)ctx->W[9];                        /* slot + 2 */
        if (view8::split && s >= 6 && s < 6 + proto::Extra) ctx->W[9] = proto::FirstSlot + (s - 6);   /* 3D Sub4..7 = 14..17 */
    }
};
```
Il `cmp w10,w9` successivo (conteggio dei layer registrati, `ls+0x40`) resta valido se il conteggio e' > 17 [IPOTESI forte: la mod registra
gli slot 14..21]. Cella vuota: nessun oggetto ha lo slot della cella vuota (A1 non lo assegna). Rischio: basso.

### 2.9 E4 (opzionale) – effetti del Lakitu 5-8 [VERIFICATO 0x10f140..0x10f190]
Il gioco: slot `w21 = w20 & 0xff`; se slot > 3 → gruppo 0 e maschera 0xffff (Lakitu 5-8 con effetti in tutte le celle), altrimenti gruppo
0x16+slot e maschera `1 << slot` (tabella 0x0008000400020001).
```cpp
HOOK_DEFINE_INLINE(LakituFx8Hook) {                       /* 0x10f184 3903e949 `strb w9,[x10,#0xfa]` */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int s = (int)(ctx->W[21] & 0xff);
        if (view8::split && s >= 4 && s < 4 + proto::Used()) { ctx->W[9] = 0x16 + s; ctx->W[8] = 1u << s; }
    }
};
```
Solo dopo E3b (gruppi 0x1a..0x1d). Rischio: basso.

## 3. Interazione con la cella vuota (5P/7P)
| patch | cella vuota (v = spect::View()) |
|---|---|
| M | riceve il bit nel ramo a=1 (kart visibili a tutti), non nei rami "nascosto"/"solo vista propria" (come la vista 3 del 3P) |
| E1, E2, A1, A2, E4 | nessun effetto (nessun kart proprio) |
| E3a | viewport = `extraVp[nLocal-4]` (attivo, kart 0): kart 0 "proprio" + il kart piu' vicino nel frustum della camera spettatore (limite 1), come vp3 del 3P (kart 0) |
| E3b | gruppi 0, 5, 0x16+v; 2D 0x1e, 0x34+v (il gioco li mette per v = 0..3 senza condizioni) |
| E3c | gruppi 0xa+k dei kart visibili per E3a: **e' la decisione (2) del maintainer** |
| E3d | esclusa per ora (D2, §6) |

## 4. Rischi principali
1. **+0xf8 come maschera di vista** degli effetti (base di M) e confronto `em+0x3c` (E2): semantica [IPOTESI forte] (0x10f190 scrive
   `1 << slot`, 0x6f1ba8 mette `1 << vista` nel contesto di disegno). Il passo 1 la verifica a video (fuoco del Pallottolo nella cella 5).
2. **Ordine di init** di M (0x16cf70 dopo SceneInitRaceHook) [IPOTESI forte]: log `fx8 M` con maschera 0x3f/0xff alle prime chiamate.
3. **Modelli del kart nelle celle 5-8** dopo M: nei rami "solo vista propria" e c=1 il kart di P5 diventa invisibile agli altri come per P1-P4.
   Se `own` fosse sbagliato (kartOf non ancora scritto) P5 sparirebbe nella propria cella: e' il bug B, quindi il log di M stampa `own`.
4. **E3a**: stack (0x240 B) e chiamate con float; costo ≤ 4 viste × 12 kart (trascurabile). Ritardo di un frame della camera extra [IPOTESI].
5. **Gruppi 0x1a..0x1d / 0x38..0x3b** usati altrove [IPOTESI forte che siano liberi]: si vedrebbero effetti estranei nelle celle 5-8.
6. **E3d** dipende dalla pila 0 (P1): dopo l'arrivo di P1 gli effetti a schermo di P5-P8 possono spegnersi [IPOTESI].

## 5. Ordine di implementazione e prove
Ogni passo e' un commit separato, con build `MK8DX_LOG=1` per Eden. Gli 8 giocatori hanno gli stessi tasti: accelerano, derapano e usano
gli oggetti insieme (comodo per derapata e oggetti).

### Passo 1 – M (maschera viste a 8 bit)
Log atteso (oltre alle righe di avvio standard): `fx8: M installato (0x16d500)`; in gara `fx8 M: kart 4 a=1 b=1 c=0 vista propria 4
maschera 0x3f` (5P/6P) o `0xff` (7P/8P), e `vista propria -1` per i kart CPU; nessuna riga "parole inattese". Con 1-4 giocatori nessuna riga `fx8 M`.
Prova a video:
1. Corsa VS a 5 giocatori, oggetti "Solo Pallottolo Bill" se il menu Oggetti personalizzati lo permette [IPOTESI sull'opzione], altrimenti
   oggetti normali.
2. Al via tenere premuto accelera con tutti; appena arriva il Pallottolo usarlo (tutti insieme).
3. Screenshot (Ctrl+P) mentre i Pallottoli sono attivi.
4. Guardare la cella 5: si vede il fuoco dietro il Pallottolo di P5 e di un kart vicino? (prima della patch: no). Guardare le celle 1-4:
   invariate.
5. Scrivere "fatto" e allegare lo screenshot.

### Passo 2 – E1, E2, E3a, E3b, E3c (effetti del kart nelle celle 5-8)
Log atteso: `fx8: E1/E2/E3a/E3b/E3c installati`; in gara `fx8 E1: user … kart 4 -> vista 4` (prime 8); ogni 10 s `fx8 E3a: vista 4 kart
proprio 4 visibili {…}` con il kart proprio sempre a 1 e al massimo 1 altro kart; diagnostica delle liste (da tenere al posto di fxm, 6
campioni): `vista R 4 … gruppi: 0 5 1a a+k(4) [a+k] 1f+k?` (1f+k solo dal passo 3); vista R 5 della cella vuota in 5P: `0 5 1b` + gruppi
0xa+k dei kart inquadrati.
Prova a video:
1. Corsa VS a 5 giocatori, 150cc, un circuito con curve larghe (es. Circuito di Mario).
2. Dopo il via tenere accelera e fare una derapata lunga in curva con tutti (scintille blu/arancio).
3. Screenshot durante la derapata.
4. Cella 5: scintille e fumo di derapata di P5? Scintille di un kart vicino davanti? Cella 6 (vuota): scintille del kart inquadrato?
5. In un rettilineo con un kart davanti a pochi metri: linee della scia nella cella 5.
6. Celle 1-4: scintille di P5 quando P5 e' vicino e inquadrato (prima mancavano le varianti "vista propria").
7. Ripetere 1-3 con 4 giocatori (regressione): tutto come prima.
8. Scrivere "fatto" con gli screenshot.

### Passo 3 – E3d, A1, A2 (Calamaro ed effetti a schermo)
Log atteso: `fx8: E3d/A1(5)/A2(2) installati`; alla prima macchia `fx8 A1: oggetto schermo kart 4 -> slot 4` (prime 4) e, nella diagnostica
delle liste, `0x1f+kart di P5` nella vista R 4 e nel layer 2D Sub4 solo mentre P5 e' macchiato.
Prova a video:
1. Corsa VS a 5 giocatori, oggetti "Solo Calamaro" se disponibile [IPOTESI], altrimenti oggetti normali e attendere un Calamaro.
2. Tenere accelera; quando arriva l'oggetto usarlo con tutti: i giocatori davanti a chi lo usa vengono macchiati.
3. Screenshot mentre ci sono macchie a schermo.
4. Cella 5: macchie d'inchiostro di P5 (solo se P5 e' stato colpito)? Le macchie di P5 NON devono comparire in altre celle; la cella vuota
   (6) resta senza macchie.
5. Ripetere con 6 giocatori (celle 5 e 6) e scrivere "fatto".

### Passo 4 (opzionale) – E4 (Lakitu)
Log: `fx8: E4 installato`. Prova: gara a 5, P5 cade fuori pista; l'effetto del Lakitu di P5 si vede solo nella cella 5, non nelle 1-4.

## 6. Decisioni per il maintainer
- **D1 – Vehicle+0xac per P5-P8** (B(a) di step9_schermo §4.3): M usa una vista propria calcolata localmente e non scrive `+0xac`.
  Scriverla sarebbe piu' "flusso originale" ma richiede il censimento dei lettori (908 letture di `+0xac`). Proposta: lasciarla per dopo il
  passo 1, se il bug B resta.
- **D2 – Effetti a schermo nella cella vuota**: seguendo il codice alla lettera (vp4.kart = 0, pila clamp 0) la cella vuota mostrerebbe
  l'inchiostro del kart 0. Nel 3P originale il caso analogo (vp3, pila 3, kart 0) non e' stato misurato [IPOTESI]. Proposta: esclusa (come
  nello schizzo); misurabile in 3P con GDB leggendo la riga `dir+0x178+3*0xc` mentre il kart 0 e' macchiato.
- **D3 – A3** (0x108968 con slot ≥ 4 → voce 0 = P1, solo percorsi 0x25/0x78 e solo con settings+8 = 4/7): nessuna patch proposta.
- **D4 – E4** (Lakitu): includerlo o no.
- **D5 – Opzione di prova "oggetti personalizzati"**: se il menu non la offre, le prove dei passi 1 e 3 richiedono piu' tentativi.
