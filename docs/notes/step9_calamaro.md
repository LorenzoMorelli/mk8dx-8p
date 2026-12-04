# Step 9 – Calamaro (Blooper) per P5-P8: percorso dell'oggetto e limiti a 4 (analisi statica, 4 dic 2026)

Bug [VERIFICATO in Eden, gara a 5]: il calamaro vola davanti alla camera nelle celle 1-4 dei colpiti ma mai nella cella 5; lo schermo
di P5 non si macchia. Con il passo 3 (E3d/A1/A2) l'infrastruttura dell'inchiostro a schermo per la cella 5 e' pronta (slot 4 trovato,
gruppo 0x23 acceso nella vista R 4): manca l'evento. Analisi solo statica sul main 4.0.1 (offset = main decompresso, IPS = +0x100).
Nessuna modifica al codice. Parole originali lette da `main.bin`.

## 0. Risposta breve
- **Classe del Calamaro** [VERIFICATO]: oggetto oggetto-gara di 0x4c8 B, fabbrica 0x29bc4 (`mov w0,#0x4c8` a 0x29bd4 -> 0x5fa960 ->
  ctor 0x270a0, tipo oggetto 0xa = "Gesso" nella lista 0xed6a6a senza "None"), vtable 0x11af7f0 (GOT 0x12fa5d0 + 0x10), risorse
  `/Item/ItemGesso/ItemGesso.bfres` (0x285b4). Tutto il codice sta in 0x26fb4..0x29c08.
- **Il calamaro "davanti alla camera" e' un modello per giocatore locale, con 4 copie fisse** [VERIFICATO]: slot 0 = modello principale
  dell'oggetto (+0x98, matrice +0xa0, posizionato da 0x27c40); slot 1..3 = tre modelli extra +0x328/+0x330/+0x338 (animazioni
  +0x340/+0x348/+0x350, id "Attack" +0x40c..+0x414, osso "foot" +0x418..+0x420, matrici +0x358/+0x388/+0x3b8, posizioni
  +0x3e8/+0x3f4/+0x400, posizionati da 0x28d30) con maschera di vista `1 << slot` (0x27fc0 `orr w1,wzr,#0x2`, #0x4, #0x8). Per gli slot
  4..7 non esiste ne' il modello ne' lo spazio nell'oggetto.
- **Lo slot locale del kart colpito e' cercato con cicli srotolati 0x86eb1c(0..3)** (la funzione che la mod estende gia' a 4..7, ma i
  cicli si fermano a 3) in 8 funzioni: 0x27418, 0x275ec, 0x277d4, 0x27b34, 0x27ebc, 0x282f0, 0x283a4, 0x28998 (ciclo `cmp x25,#3`).
- **Causa del bug** [VERIFICATO]: l'unico chiamante di 0x109828 (attivazione di ScreenInk sull'oggetto effetti a schermo del kart,
  -> 0x14f7c8) e' 0x283a4, che esce se il kart non e' uno di 0x86eb1c(0..3) (0x283fc `b.ne` all'uscita). Per P5 il gioco fa quindi
  esattamente cio' che fa per un CPU: kart "inchiostrato" (0x142a3c -> Vehicle+0x1e8 = 1 -> bit 0x400 di +0x1cc per 0x1bd frame,
  senza limiti di slot), niente calamaro davanti alla camera, niente inchiostro a schermo.
- **CPU e umani** [VERIFICATO]: bersagli = tutti i kart davanti al lanciatore in classifica (0x27914, flag +0x48c[12], nessun limite
  locale); a t = 0x9a ogni bersaglio non "pulito" (+0x480[k] = 0) riceve 0x142a3c (CPU e umani: inchiostro sul kart, guida erratica
  per i CPU [IPOTESI sull'IA]); a t = 0x8c solo gli umani locali 0..3 ricevono 0x283a4 (inchiostro a schermo + suono); per tutto lo
  stato 2 solo gli slot 0..3 hanno il modello davanti alla camera.
- **Maschera di vista dell'attore**: si', per slot come il Lakitu: 0x68fb7c(modello, 1 << slot) (0x27fc4.., 0x28b18 `lsl w1,w24,w8`,
  0x28a60 `lsl w1,w9,w8` per il modello principale col lanciatore). Con i modelli a 8 viste della mod (ModelCreateHook) `1 << 4..7`
  funziona senza altre patch [VERIFICATO: nessun clamp in 0x68fb7c, step9_piano_effetti §1.2].
- **Kart di P5 invisibile**: il codice del Calamaro cambia solo le maschere dei propri modelli (tutte le 9 chiamate a 0x68fb7c della
  classe hanno come argomento +0x98 o +0x328..+0x338) e Vehicle+0x1cc bit 0x400 (inchiostro), che 0x16d500 non guarda (usa 0x400001)
  [VERIFICATO]. Il limite a 4 del Calamaro **non** spiega l'invisibilita' del kart; resta il sospetto 0x16d500/Vehicle+0xac (gia'
  coperto in parte da M). Da riprovare dopo M: se ricompare, seguire step9_schermo_visibilita.md §4.3 [IPOTESI].

## 1. Flusso dell'oggetto [VERIFICATO salvo dove indicato]
| fase | funzione (vtable 0x11af7f0) | cosa fa | limite a 4 |
|---|---|---|---|
| creazione | 0x29bc4 -> ctor 0x270a0 | azzera +0x328..+0x417, ossa -1, 4 suoni (+0x4a8 = 4, +0x4b0), +0x4b8/+0x4bc = -1 | dimensione 0x4c8 |
| risorse | 0x285b4 | 0x17034(this, bfres, nome, &mod, &anim, 0, 0) per +0x98/+0xd0 e per i 3 extra; id "Attack" (0x695664), osso "foot" (0x68f8fc) | 3 modelli extra fissi |
| reset | 0x288dc | azzera +0x470..+0x4a7 (dissolvenze, flag), matrici +0x358.. = identita' | – |
| stato 1 (lancio) ingresso | 0x27b34 | `+0x4b8` = slot locale del lanciatore (0x86eb1c(0..3), `csinv` -> -1) | 0x27b98 |
| stato 1 per frame | 0x27be0 | se +0x4b8 != -1: 0x27c40(this, lanciatore, slot) -> modello principale davanti alla camera `layerSystem[slot+2]` (0x27c74), dissolvenza +0x470[clamp4(slot)] (0x27d08 `cmp w21,#4`) | layer, dissolvenza |
| per frame (calc) | 0x28998 | stato 1: maschera del principale `1 << +0x4b8` (CPU/P5: `1 << -1` = mai visibile); stato 2: principale `1` se slot 0 colpito; ciclo slot 1..3 (0x28bac `cmp x25,#0x3`): maschera, avanzamento animazione, matrice +0x358[i] -> modello | ciclo a 3 |
| bersagli | 0x27914 (da 0x278c0) | +0x48c[k] = 1 per i kart davanti | nessuno |
| stato 2 ingresso | 0x27ebc | per slot 0..3 srotolato: +0x498+slot = bersaglio; suono se almeno uno; maschere 2/4/8 dei modelli extra; reset modello/animazione dei colpiti | srotolato 0..3 |
| stato 2 per frame | 0x28190 | per ogni bersaglio k: 0x282f0(this, k) (posizione davanti alla camera dello slot di k: slot 0 -> 0x27c40, slot 1..3 -> 0x28d30(this, slot-1, k, slot)); a t = 0x8c 0x283a4(this, k); a t = 0x9a 0x142a3c(kart k); a t = 0xaf maschere 0 e fine | 0x282f0, 0x283a4 |
| colpo diretto (stato 3) | 0x2738c / 0x28540 / 0x28568 | kart che tocca il calamaro: +0x4bc = k, poi 0x283a4(this, k) e 0x142a3c | 0x283a4 |
| inchiostro a schermo | 0x283a4 | gate 0x86eb1c(0..3) == k; livello 0/1/2 dalla distanza in classifica; 0x27418 (origine: osso "foot" del modello dello slot, trasformato con la camera dello slot, 0x619620); 0x109828(sys+0x268, k, livello, &origine); suono | gate, 0x27418 |
| pulizia per kart | 0x277d4 (da 0x29a74, chiamato dal kart 0x135ea8/0x177ee8) | +0x480[k] = 1 e nasconde il modello dello slot di k | srotolato 0..3 |
| bersaglio dello sguardo | 0x275ec (da 0x299a8 <- 0x138b38) | posizione dell'osso del modello dello slot di k; altrimenti un punto sopra il kart (0x27708) | srotolato 0..3 |

0x28d30(this, i, k, slot): camera = `layerSystem[slot+2]+0x68` (0x28d64 `add x11,x8,w9,sxtw #3`, parola 0x8b29cd0b come A2);
dissolvenza +0x470[clamp4(slot)] (0x28e00 `cmp w21,#0x4`, +/-0.15 per frame con 0x142528(kart)); matrice +0x358 + clamp3(i)*0x30
(0x28ec8 `cmp w20,#0x3`) e posizione +0x3e8 + clamp3(i)*0xc. Con slot >= 4 senza patch: camera 2D Sub0 (indice 6), dissolvenza e
matrice di P1/P2: sovrascrittura dei dati di altri giocatori.

## 2. Correzione (flusso originale con N = 8)
Lo spazio per gli slot 4..7 non c'e' nell'oggetto e i campi sono contigui: non si puo' allungare l'array sul posto. Proposta: **allungare
l'oggetto** (una parola nella fabbrica) e mettere gli slot 4..7 in una estensione a +0x4c8; dove il gioco calcola l'indirizzo con un
indice clampato, un inline subito dopo il calcolo sostituisce la base (`base = &ext.campo[j] - spiazzamento`) cosi' le funzioni originali
(0x28d30, 0x27c40, 0x27418) girano per gli slot 4..7; dove il ciclo e' srotolato/fermo a 3 (0x27ebc, 0x28998, 0x285b4, 0x277d4) un inline
alla fine ripete lo stesso corpo per 4..3+n con le stesse funzioni del gioco. `n` = giocatori locali oltre il 4 (cella vuota esclusa: non
ha kart).

```cpp
/* G (step9_calamaro.md): Calamaro, slot locali 4..7 nell'estensione dell'oggetto (dimensione 0x4c8 -> 0x630) */
namespace gesso8 {
    struct Ext {                         /* this + 0x4c8, slot s = 4 + j */
        uint8_t* model[4];               /* come +0x328.. */
        uint8_t* anim[4];                /* come +0x340.. */
        int32_t  animId[4];              /* come +0x40c.. ("Attack") */
        int32_t  bone[4];                /* come +0x418.. ("foot"; letto come due s16) */
        float    mtx[4][12];             /* come +0x358.. (3 righe x 4) */
        float    pos[4][3];              /* come +0x3e8.. */
        float    fade[4];                /* come +0x470[slot] */
        uint8_t  flag[4];                /* come +0x498+slot */
        uint32_t magic;                  /* 'G8X1' */
    };                                   /* 0x168 B */
    static_assert(sizeof(Ext) == 0x168);
    static bool on;                      /* tutte le parole verificate e dimensione patchata */
    static Ext* Of(uint8_t* o) { Ext* e = (Ext*)(o + 0x4c8); return on && view8::split && e->magic == 0x31583847 ? e : nullptr; }
    static int SlotOf(int k) {           /* come A1: kart -> slot locale 4..7, -1 altrimenti */
        if (!view8::split || k < 0) return -1;
        for (int s = 4; s < view8::nLocal && s < 8; s++) if (hud8::extraVp[s - 4].active && view8::kartOf[s] == k) return s;
        return -1;
    }
    static int N() { int n = view8::nLocal - 4; if (spect::View() >= 0) n--; return n < 0 ? 0 : (n > 4 ? 4 : n); }  /* [I] cella vuota */
}
```

### 2.1 Tabella dei siti
| id | sito | parola | tipo | registri | funzione |
|---|---|---|---|---|---|
| G0 | 0x29bd4 `mov w0,#0x4c8` | 52809900 | parola -> 5280c600 (`mov w0,#0x630`) | – | spazio per Ext (unico chiamante del ctor 0x270a0: 0x29bf4) |
| G1 | 0x27334 `ldp x29,x30,[sp,#0x30]` (fine ctor) | a9437bfd | inline | X19 this | Ext a zero, bone = -1 (come 0x2711c), magic |
| G2 | 0x28790 `ldp x29,x30,[sp,#0x50]` (fine 0x285b4) | a9457bfd | inline | X19 this, X20 bfres, X21 nome, X22 "foot", X23 vtable stringa, X24 "Attack" | crea N() modelli extra come 0x286b0..0x2878c |
| G3 | 0x28994 `ret` (fine reset 0x288dc) | d65f03c0 | inline | X0 this | flag/fade a 0, mtx = +0x358 (identita' appena scritta), pos = 0 |
| G4 | 0x27b9c `ldr w8,[x19,#0x428]` | b9442a68 | inline | W20 lanciatore, W21 slot (-1) | `if W21 == -1: W21 = SlotOf(W20)` (scritto in +0x4b8 a 0x27bac) |
| G5 | 0x27c74 `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline (= ScreenLayer8Hook) | W9 = slot+2 | camera della cella 5-8 in 0x27c40 |
| G6 | 0x27d14 `ldr s0,[x9,#0x470]` | bd447120 | inline | W21 slot, X19 this, scrive X9 | `if slot >= 4: X9 = &ext.fade[slot-4] - 0x470` (anche 0x27d18 `add x8,x9,#0x470` lo usa) |
| G7 | 0x27fbc `ldr x0,[x19,#0x328]` | f9419660 | inline | X19 this, W20 "qualcuno 0..2 colpito" | flag[j], maschere `1<<s`, reset dei colpiti, suono se nessuno 0..3 lo ha gia' suonato |
| G8 | 0x28394 `ldp x29,x30,[sp,#0x20]` (uscita "non locale" di 0x282f0) | a9427bfd | inline | X20 this, W19 kart | `s = SlotOf(k); if s >= 4: 0x28d30(this, s-1, k, s)` (stessi argomenti di 0x28374..0x28390) |
| G9 | 0x28d64 `add x11,x8,w9,sxtw #3` | 8b29cd0b | inline (= ScreenLayer8Hook) | W9 = slot+2 | camera della cella in 0x28d30 |
| G10 | 0x28e0c `ldr s0,[x9,#0x470]` | bd447120 | inline | W21 slot, X19 this, scrive X9 | dissolvenza dello slot (come G6) |
| G11 | 0x28ed8 `ldr w10,[sp]` | b94003ea | inline | W21 slot, X19 this, scrive X9 | `if slot >= 4: X9 = &ext.mtx[slot-4] - 0x358` (le 12 `str …,[x9,#0x358..0x384]` seguenti) |
| G12 | 0x28f40 `str w10,[x8,#0x3e8]` | b903e90a | inline | W21 slot, X19 this, scrive X8 | `if slot >= 4: X8 = &ext.pos[slot-4] - 0x3e8` |
| G13 | 0x28bb8 `ldp x29,x30,[sp,#0x50]` (dopo il ciclo `cmp x25,#3` di 0x28998) | a9457bfd | inline | X19 this | corpo 0x28a9c..0x28ba0 per gli slot 4..3+N() |
| G14 | 0x283f8 `cmp w0,w20` (quarto confronto di 0x283a4) | 6b14001f | inline | W20 kart, scrive W0 | `if W0 != W20 && SlotOf(W20) >= 4: W0 = W20` -> 0x283fc `b.ne` non salta: **inchiostro a schermo** |
| G15 | 0x27484 `cmp w0,w21` (quarto confronto di 0x27418) | 6b15001f | inline | W21 kart, scrive W0, W22 | `s = SlotOf(W21); if W0 != W21 && s >= 4: W0 = W21, W22 = s` |
| G16 | 0x274d0 `add x11,x8,w9,uxtw #3` | 8b294d0b | inline (callback di ScreenLayer8Hook) | W9 = slot+2 | camera della cella in 0x27418 |
| G17 | 0x27514 `ldr x22,[x9,#0x328]` | f9419536 | inline | W22 slot, X20 this, scrive X9, X23 | `if slot >= 4: X9 = &ext.model[j] - 0x328; X23 = &ext.bone[j] - 0x418` (0x27518/0x2753c leggono `[x23,#0x418]`/`#0x41a`) |
| G18 | 0x27814 `ldp x29,x30,[sp,#0x10]` (uscita di 0x277d4) | a9417bfd | inline | X19 this, W20 kart | `s = SlotOf(k); if s >= 4: 0x68fb7c(ext.model[s-4], 0)` (come 0x27864..0x27878) |
| (G19 opz.) | 0x275ec (sguardo del pilota) | – | – | – | P5-P8 guardano un punto sopra il kart invece del calamaro: lasciato |

Regola G3 (gli inline girano PRIMA dell'istruzione; lo stub salva NZCV): G14/G15 scrivono W0 prima del `cmp` che lo legge [corretto];
G4 scrive W21 prima di `str w21,[x19,#0x4b8]` (0x27bac) [corretto]; G6/G10/G11/G12/G17 sostituiscono il registro base prima del
primo accesso che lo usa, e i registri sostituiti non sono letti prima (x9 a 0x27d10/0x28e08 e 0x28ed4 e' gia' calcolato; x8 a 0x28f3c;
x9/x23 a 0x2750c/0x27510) [VERIFICATO]; G5/G9/G16 come A2 (il `cmp w10,w9` successivo resta valido, capacita' 32, slot 14..17);
G1/G2/G3/G8/G13/G18 su istruzioni di epilogo, nessun flag vivo (G3 su `ret`: X0 = this non modificato in 0x288dc [VERIFICATO]).
In G8, G11/G12/G10/G9 si attivano solo con slot >= 4 (W21), che il gioco non passa mai a 0x28d30 (unico chiamante 0x28390, slot 1..3).

### 2.2 Pseudo-codice
```cpp
HOOK_DEFINE_INLINE(GessoCtor8Hook) {                      /* G1 0x27334 */
    static void Callback(exl::hook::InlineCtx* c) {
        if (!gesso8::on) return;
        auto* e = (gesso8::Ext*)((uint8_t*)c->X[19] + 0x4c8); memset(e, 0, sizeof(*e));
        for (int j = 0; j < 4; j++) e->bone[j] = -1;
        e->magic = 0x31583847;                             /* log: prime 16 "fx8 G1: Calamaro %p" (numero di oggetti) */
    }
};
HOOK_DEFINE_INLINE(GessoModels8Hook) {                    /* G2 0x28790, stesse chiamate di 0x286b0..0x2878c */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        struct Sv { uintptr_t vt; const char* s; } foot{c->X[23], (const char*)c->X[22]}, atk{c->X[23], (const char*)c->X[24]};
        for (int j = 0; j < gesso8::N(); j++) {
            mk8dx::Fn<void (*)(uint8_t*, const char*, const char*, uint8_t**, uint8_t**, void*, int)>(0x17034)(
                o, (const char*)c->X[20], (const char*)c->X[21], &e->model[j], &e->anim[j], nullptr, 0);
            if (!e->model[j] || !e->anim[j]) continue;
            e->animId[j] = mk8dx::Fn<int32_t (*)(uint8_t*, Sv*)>(0x695664)(e->anim[j], &atk);
            e->bone[j]   = mk8dx::Fn<int32_t (*)(uint8_t*, Sv*)>(0x68f8fc)(e->model[j], &foot);
        }                                                  /* log: "fx8 G2: Calamaro %p modelli extra %d split %d" */
    }
};
HOOK_DEFINE_INLINE(GessoReset8Hook) {                     /* G3 0x28994 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[0]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        for (int j = 0; j < 4; j++) { memcpy(e->mtx[j], o + 0x358, 0x30); memset(e->pos[j], 0, 12); e->fade[j] = 0; e->flag[j] = 0; }
    }
};
namespace gesso8 {
    static void Restart(uint8_t* m, uint8_t* an, int32_t id) {   /* = 0x28058..0x280b0 */
        m[0x98] |= 1; *(uint64_t*)(m + 0x80) = 0x3f8000003f800000ull; *(float*)(m + 0x88) = 1.0f;
        mk8dx::Fn<void (*)(uint8_t*, int, int32_t, void*)>(0x6952e0)(an, 0, id, nullptr);
        uint8_t* ac = *(uint8_t**)(an + 0x40); *(float*)(ac + 0x10) = 1.0f;
        float* fc = *(float**)(ac + 0x20);
        fc[0] = (*(float (**)(void*, float, float, float))((uint8_t*)fc + 0x10))(*(void**)((uint8_t*)fc + 0x18), 0.0f, fc[1], fc[2]);
    }
}
HOOK_DEFINE_INLINE(GessoTargets8Hook) {                   /* G7 0x27fbc: dopo i 4 test srotolati di 0x27ebc */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        bool any = false;
        for (int j = 0; j < gesso8::N(); j++) {
            int k = view8::kartOf[4 + j];
            if (k >= 0 && k < 12 && o[0x48c + k]) { e->flag[j] = 1; any = true; }
        }
        bool played = (c->W[20] & 1) || o[0x49b];          /* 0x27f98 / 0x27f9c */
        if (any && !played) {                              /* = 0x27fa0..0x27fb8 */
            int n = *(int32_t*)(o + 0x4a8); uint8_t* s = *(uint8_t**)(o + 0x4b0);
            mk8dx::Fn<void (*)(uint8_t*, uint8_t*)>(0x19520)(o, n > 3 ? s + 0x48 : s);
        }
        for (int j = 0; j < gesso8::N(); j++) {
            if (!e->model[j]) continue;
            mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c)(e->model[j], 1u << (4 + j));   /* = 0x27fc0 `orr w1,wzr,#0x2` */
            if (e->flag[j] && e->anim[j]) gesso8::Restart(e->model[j], e->anim[j], e->animId[j]);
        }                                                  /* log: "fx8 G7: Calamaro %p bersagli 4..7 %d%d%d%d suono %d" */
    }
};
HOOK_DEFINE_INLINE(GessoPlace8Hook) {                     /* G8 0x28394 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[20]; int k = (int32_t)c->W[19];
        int s = gesso8::SlotOf(k); if (s < 4 || !gesso8::Of(o)) return;
        mk8dx::Fn<void (*)(uint8_t*, int, int, int)>(0x28d30)(o, s - 1, k, s);
    }
};
template <int RB, int RS, size_t OFF, size_t DISP> struct GessoBase8 {   /* G6/G10 (fade), G11 (mtx), G12 (pos) */
    static void Fix(exl::hook::InlineCtx* c) {
        int s = (int32_t)c->W[21]; if (s < 4 || s > 7) return;
        gesso8::Ext* e = gesso8::Of((uint8_t*)c->X[19]); if (!e) return;
        c->X[RB] = (uintptr_t)e + OFF + (s - 4) * ((OFF == offsetof(gesso8::Ext, mtx)) ? 0x30 : (OFF == offsetof(gesso8::Ext, pos)) ? 0xc : 4) - DISP;
    }
};
/* G6 0x27d14, G10 0x28e0c: GessoBase8<9, 21, offsetof(Ext, fade), 0x470>; G11 0x28ed8: <9, 21, offsetof(Ext, mtx), 0x358>;
   G12 0x28f40: <8, 21, offsetof(Ext, pos), 0x3e8> */
HOOK_DEFINE_INLINE(GessoFrame8Hook) {                     /* G13 0x28bb8 = corpo 0x28a9c..0x28ba0 per gli slot 4.. */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; gesso8::Ext* e = gesso8::Of(o); if (!e) return;
        auto mask = mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c);
        for (int j = 0; j < gesso8::N(); j++) {
            uint8_t* m = e->model[j]; if (!e->flag[j] || !m) continue;
            int k = view8::kartOf[4 + j];
            uint8_t* ko = mk8dx::Fn<uint8_t* (*)(uint8_t*, int)>(0x1120c)(o, k);
            if (ko && (mk8dx::Fn<uint32_t (*)(uint8_t*)>(0x142378)(ko) & 1)) mask(m, 0);
            else if (k >= 0 && k < 12 && o[0x480 + k]) mask(*(uint8_t**)(o + 0x98), 0);   /* come 0x28b04: il gioco nasconde il principale */
            else mask(m, 1u << (4 + j));
            float* fc = *(float**)(*(uint8_t**)(e->anim[j] + 0x40) + 0x20);
            fc[0] = (*(float (**)(void*, float, float, float))((uint8_t*)fc + 0x10))(*(void**)((uint8_t*)fc + 0x18), fc[0] + 1.0f, fc[1], fc[2]);
            e->mtx[j][3] = e->pos[j][0]; e->mtx[j][7] = e->pos[j][1]; e->mtx[j][11] = e->pos[j][2];
            m[0x98] |= 1; memcpy(m + 0x50, e->mtx[j], 0x30);
            mk8dx::Fn<void (*)(uint8_t*, int)>(0x691538)(m, 3); mk8dx::Fn<void (*)(uint8_t*)>(0x691dd0)(m);
        }
    }
};
HOOK_DEFINE_INLINE(GessoInk8Hook) {                       /* G14 0x283f8 `cmp w0,w20` */
    static void Callback(exl::hook::InlineCtx* c) {
        int k = (int32_t)c->W[20];
        if ((int32_t)c->W[0] != k && gesso8::SlotOf(k) >= 4) c->W[0] = k;   /* log: prime 8 "fx8 G14: inchiostro kart %d slot %d" */
    }
};
HOOK_DEFINE_INLINE(GessoInkSlot8Hook) {                   /* G15 0x27484 `cmp w0,w21` */
    static void Callback(exl::hook::InlineCtx* c) {
        int k = (int32_t)c->W[21], s = gesso8::SlotOf(k);
        if ((int32_t)c->W[0] != k && s >= 4 && gesso8::Of((uint8_t*)c->X[20])) { c->W[0] = k; c->W[22] = s; }
    }
};
HOOK_DEFINE_INLINE(GessoInkModel8Hook) {                  /* G17 0x27514 `ldr x22,[x9,#0x328]` */
    static void Callback(exl::hook::InlineCtx* c) {
        int s = (int32_t)c->W[22]; if (s < 4 || s > 7) return;
        gesso8::Ext* e = gesso8::Of((uint8_t*)c->X[20]); if (!e || !e->model[s - 4]) return;   /* [I] senza modello: vedi rischio 4 */
        c->X[9] = (uintptr_t)&e->model[s - 4] - 0x328; c->X[23] = (uintptr_t)&e->bone[s - 4] - 0x418;
    }
};
HOOK_DEFINE_INLINE(GessoClear8Hook) {                     /* G18 0x27814 */
    static void Callback(exl::hook::InlineCtx* c) {
        uint8_t* o = (uint8_t*)c->X[19]; int s = gesso8::SlotOf((int32_t)c->W[20]); gesso8::Ext* e = gesso8::Of(o);
        if (e && s >= 4 && e->model[s - 4]) mk8dx::Fn<void (*)(uint8_t*, uint32_t)>(0x68fb7c)(e->model[s - 4], 0);
    }
};
/* G4 0x27b9c: if ((int32_t)c->W[21] == -1) { int s = gesso8::SlotOf((int32_t)c->W[20]); if (s >= 4) c->W[21] = s; }
   G5 0x27c74, G9 0x28d64: ScreenLayer8Hook::InstallAtOffset; G16 0x274d0: stesso callback, parola 8b294d0b */
```
Installazione: un solo gruppo; G0 scritto e `gesso8::on = true` solo se TUTTE le 19 parole coincidono; altrimenti nessun hook G e log
"fx8: parole inattese, Calamaro 5-8 (G) NON attivato". Con 1-4 giocatori: Ext allocata (+0x168 B per oggetto) ma tutti gli hook inerti
(`view8::split == 0`, `SlotOf = -1`, `N() = 0`).

## 3. Rischi
1. **Momento della creazione dei modelli (G2)** [IPOTESI]: se 0x285b4 gira prima di SceneInitRaceHook (`split`/`nLocal` non ancora
   noti) N() = 0 e nessun modello extra: inchiostro a schermo si' (G14), calamaro davanti alla camera no. Il log G2 lo dice; in quel caso
   creare sempre 4 modelli (costo anche in 1-4P) o crearli al primo ingresso in gara: da decidere.
2. **Memoria** [IPOTESI]: numero di oggetti Calamaro (pool della gara, log G1) x N() modelli bfres in piu' sullo stesso heap del gioco;
   G0 aggiunge 0x168 B per oggetto (heap 0x5fa960, lo stesso usato dalla mod per gli oggetti viewport).
3. **Firme delle funzioni chiamate dagli hook**: 0x17034, 0x695664, 0x68f8fc, 0x6952e0, controller di frame (vt +0x10 con s0..s2),
   0x691538(model, 3), 0x691dd0 ricostruite dai siti di chiamata [VERIFICATO i registri ai siti 0x286b0..0x2878c, 0x28058..0x280b0,
   0x28b20..0x28ba0]; tipo del primo argomento del controller (x0 = `[fc+0x18]`) [VERIFICATO 0x28b38].
4. **G17 senza modello** (G2 fallito): il gioco proseguirebbe con lo slot 4..7 e l'indice clampato a 2 (modello di P4): G17 esce senza
   cambiare X9, quindi l'origine dell'inchiostro di P5 verrebbe dall'osso del modello di P4 [I, innocuo]. Alternativa: in G15 assegnare lo
   slot solo se `e->model[s-4]` esiste (allora 0x27418 restituisce (0,0,0), GOT 0x12fa148 -> 0xf5734c [VERIFICATO]).
5. **Comportamento curioso copiato** (0x28b04): per uno slot gia' "pulito" il gioco nasconde il modello principale (slot 0), non quello
   dello slot. G13 lo replica per fedelta'.
6. **E3d**: l'inchiostro della cella 5 dipende dalla pila 0 del director (P1) di tipo 1 (step9_piano_effetti §2.6): dopo l'arrivo di P1
   P5 potrebbe non vederlo [IPOTESI].
7. Sguardo del pilota (G19) non esteso: differenza minima.

## 4. Ordine di implementazione e prove
Passo A (minimo, solo inchiostro): G14. Passo B: G0-G3, G7-G13, G15-G18 (calamaro davanti alla camera e origine dell'inchiostro).
Passo C: G4-G6 (calamaro davanti alla camera del lanciatore P5-P8). Un commit per passo, build `MK8DX_LOG=1`.

Log attesi: avvio `fx8: Calamaro 5-8 (G) installato` e nessuna riga "parole inattese"; in gara `fx8 G1: Calamaro %p` (numero di
oggetti), `fx8 G2: ... modelli extra 1` (5P) / `2` (6P) / `3` (7P, cella vuota esclusa) / `4` (8P); al lancio `fx8 G7: ... bersagli 4..7
1000 suono 0|1`; `fx8 G14: inchiostro kart <kart di P5> slot 4`; `fx8 A1: oggetto schermo ... -> slot 4` e, nella diagnostica delle
liste, il gruppo 0x1f+kart di P5 nella vista R 4.

Prova (passo B):
1. Avviare Eden con la build diagnostica; corsa VS a 5 giocatori, 150cc, oggetti normali (o "solo Calamaro" se il menu lo offre).
2. Tenere accelera con tutti; quando arriva un oggetto usarlo con tutti insieme.
3. Quando un Calamaro e' lanciato da un kart davanti a P5: screenshot (Ctrl+P) mentre il calamaro vola davanti alle camere.
4. Cella 5: si vede il calamaro davanti alla camera e poi le macchie? Le macchie di P5 non devono comparire nelle celle 1-4.
5. Lanciare il Calamaro con P5 (passo C): nella cella 5 si vede il calamaro partire davanti alla camera?
6. Ripetere con 6 giocatori (celle 5 e 6) e con 4 giocatori (regressione: tutto come prima).
7. Annotare se il kart di P5 sparisce in qualche cella e in quale momento; scrivere "fatto" con gli screenshot.

## 5. Riepilogo dei siti con limite a 4
| sito | parola | significato | patch |
|---|---|---|---|
| 0x29bd4 | 52809900 | dimensione oggetto 0x4c8 | G0 |
| 0x283f8/0x283fc | 6b14001f | gate inchiostro a schermo, slot 0..3 | G14 |
| 0x27484 / 0x274d0 / 0x27504 | 6b15001f / 8b294d0b / – | 0x27418: slot, camera, clamp modello `cmp w8,#3` | G15 / G16 / G17 (0x27514) |
| 0x27b98 | – | lanciatore locale 0..3 (`csinv`) | G4 (0x27b9c) |
| 0x27c74 / 0x27d08 | 8b29cd0b / – | 0x27c40: camera, dissolvenza `cmp w21,#4` | G5 / G6 (0x27d14) |
| 0x27ebc..0x27fdc | – | bersagli locali 0..3 e maschere 2/4/8 | G7 (0x27fbc) |
| 0x282f0 | – | posizione davanti alla camera, slot 0..3 | G8 (0x28394) |
| 0x28d64 / 0x28e00 / 0x28ec8 | 8b29cd0b / – / – | 0x28d30: camera, dissolvenza `cmp w21,#4`, matrice/posizione `cmp w20,#3` | G9 / G10 (0x28e0c) / G11 (0x28ed8), G12 (0x28f40) |
| 0x28bac | – | ciclo per frame dei modelli extra `cmp x25,#3` | G13 (0x28bb8) |
| 0x286b0..0x2878c | – | creazione dei 3 modelli extra | G2 (0x28790) |
| 0x277d4 | – | pulizia per kart, slot 0..3 | G18 (0x27814) |
| 0x275ec | – | sguardo del pilota, slot 0..3 | G19 (non proposto) |
