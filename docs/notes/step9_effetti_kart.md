# Step 9 – Effetti del kart di P5-P8 (derapata, scia, fuoco del Pallottolo Bill)

Analisi statica del main 4.0.1 (offset = main decompresso; IPS = offset + 0x100). Nessuna modifica al codice.
Bug (console, gare a 5 e 6): per i kart di P5/P6 mancano scintille/miniturbo della derapata, le linee della scia e il fuoco del
Pallottolo Bill; P1-P4 normali. Parole originali lette da `main.bin`.

## 0. Risposta breve
Gli effetti del kart passano per tre limiti a 4, tutti nel sistema effetti (ELink + nn::vfx), nessuno nel kart:

| # | limite | dove | conseguenza con 5-8 locali |
|---|---|---|---|
| L1 | indice di vista del proprietario dell'effetto (`user+0x224`) assegnato solo per gli slot locali 0..3 | 0x126308, 4 blocchi srotolati su Scene+0xb0..+0xbc | i kart di P5-P8 restano a -1 = "kart CPU" |
| L2 | maschera di vista degli emettitori "solo vista propria"/"tranne vista propria" da tabelle a 5 voci (-1..3), maschere a 4 bit | 0x104a40 (`cmp w9,#4` 0x104adc, `cmp w8,#4` 0x104af4) | P5-P8: gli emettitori "solo vista propria" hanno maschera 0 (mai disegnati); per P1-P4 gli emettitori "per le altre viste" non hanno i bit 4..7 |
| L3 | gruppi di effetti abilitati per vista del renderer "Main" solo per le viste 0..3 (gruppi kart 0xa+k, per vista 0x16+i, 2D 0x34+i / 0x1e / 0x1f+k) e visibilita' per vista `[4][12]` | 0x108a2c (ciclo `cmp x27,#4` 0x108c5c + sequenze srotolate 0x108fd4-0x10916c e 0x109244-0x1092c0), 0x1093e4 (`cmp x22,#4` 0x109520, srotolato 0x109550-0x1095fc) | nelle viste 4..7 del renderer e' acceso solo il gruppo 0 (0x10563c al cambio scena): nessun effetto dei kart (di nessun kart) nelle celle 5-8; in piu' gli effetti di un kart non visto da nessuna vista 0..3 vengono marcati nascosti (bit 0x40) |

Causa piu' probabile dei 3 bug [IPOTESI forte, meccanismo VERIFICATO]: L3 (nessun gruppo kart nelle celle 5-8) piu' L1/L2 (gli emettitori
"solo vista propria" del kart di P5/P6 hanno maschera 0 ovunque, e i suoi effetti vengono nascosti quando nessuna camera P1-P4 lo vede).
Previsione verificabile: nelle celle 5-8 mancano anche le scintille degli ALTRI kart (P1, CPU) e il fumo/polvere a gruppo kart; nelle
celle 1-4 il kart di P5 mostra solo le varianti "per le altre viste" e solo quando e' vicino/inquadrato da una delle camere 1-4.

I gruppi per le viste 4..7 **non esistono come oggetti da creare**: un gruppo e' solo un id 0..63 (`cmp w1,#0x3f` a 0x6ef3c4) assegnato
all'emettitore e abilitato in una lista per vista del renderer. Gli id 0x1a..0x1d (3D, = 0x16+4..7) e 0x38..0x3b (2D, = 0x34+4..7)
risultano liberi [IPOTESI forte: nessuno scrittore di `+0xfa` con questi valori tra i 34 siti `strb …,#0xfa`].

## 1. Catena degli effetti del kart [VERIFICATO salvo dove indicato]

### 1.1 Oggetti
| oggetto | ctor / sito | campi usati |
|---|---|---|
| "user" ELink (0x278 B) | ctor 0x8ca144 | `+0x120` ptr all'handle; **`+0x224` indice di vista del proprietario, -1 nel ctor (0x8ca230 `str w8,[x19,#0x224]`, w8 = -1)** |
| handle (classe 0x77ff54, vtable `[0x130e430]`) | 0x77ff54 | `+0xd0` bit 0x40 = nascosto; `+0xf8` u16 maschera viste (default 0xffff, 0x77ff88); `+0xfa` u8 **gruppo** (default 0, getter 0x780d6c) |
| parti per kart: `+0x8` kart (kart `+0xa8` = indice 0..11, `+0xd0` = kart umano), `+0x18` user | KartKiller 0x1264b4 (stringhe "KartKiller", "KillerSmoke", "KillerVernier"), KartWing/WindLine 0x1269ec ("WindLine0%d"), KartFloor 0x126d88, parte grande 0x128e28 (BackFire, DriftSmoke2, Spin…), Drift 0x1664b0, Battle 0x132994/0x132dfc | create da 0x125bf8.. (aggregato per kart, ottenuto con 0x1426a0(unit)) |
| direttore effetti di gara (sys+0x268) | ctor 0x108234 | `+0x88+k*0x10` lista user del kart k; `+0x148` byte `[4][12]` visibilita' kart per vista; `+0x178` `[4][12]` effetti "vista propria"; `+0x1a8` numero kart; `+0x1bc` modo qualita' (0x108388: = modo split 0/1/2, 3 con flag 2P) |
| renderer "Main" R = `[0x3c46d4()+0x298]` | 0x6a8f10 | `+0xf0` viste (8 con la mod), `+0xf8` viste 0x3e0 B; vista `+0x398` = disegnatore effetti (ctor 0x6eedfc chiamato da 0x6bc9d8 con l'indice della vista → `+0x154`) con **lista gruppi `+0x564` (32 x s32), conteggio `+0x5e4`** |
| layer 2D (0x1678 B) | 0x3c8734 | `+0x1080..+0x109c` 8 gruppi effetto 2D (-1 = libero): 0x3c8b1c azzera, 0x3c8b34 aggiunge |

### 1.2 Creazione: gruppo e indice di vista
- Ogni parte crea il suo user (0x8ca144), poi chiama **0x126308(parte, user)**: per lo slot locale i = 0..3 (srotolato:
  Scene+0xb0/+0xb4/+0xb8/+0xbc → viewport, clamp `cmp #5`, attivo `(+0x40|2)==3`) se `viewport.kart (+0x4c) == kart+0xa8` e
  `user+0x224 < 0` → `user+0x224 = i` (0x126378, 0x1263dc, 0x126440, 0x1264a4). Chiamanti: 0x12657c (Killer), 0x126b70 (WindLine),
  0x1270bc (Floor), 0x1293f4, 0x132994, 0x132dfc, 0x166cdc (Drift).
- Gruppo: kart → `0xa + kart` (0x126b90 WindLine, 0x166d14 Drift, 0x12f8d4, 0x1307d4…; gruppi 0x0a..0x15); KartKiller usa il gruppo 0
  (0x126588 `strb wzr,[x8,#0xfa]`).
- Gruppo "solo vista propria": 0x13069c (da 0x12cdd4, vtable 0x11ba058) con `+0x1bc != 0` (2P/4P, quindi anche la gara della mod)
  e kart umano: `+0xfa = 0x16 + user+0x224` (0x1307a4), emette, poi rimette `0xa+kart`. 0x125abc e 0x1331f4 fanno lo stesso solo con
  `+0x1bc == 3`. **Con `+0x224 = -1` (P5-P8) il gruppo diventa 0x15 = gruppo del kart 11.** [IPOTESI: 0x13069c e' l'effetto della scia]
- Gruppo "vista propria" alta velocita': 0x12f8ac `+0xfa = 0x1f + kart` (se `+0xce8 > 30`), 0x14e558 `0x1f + …`.

### 1.3 Maschera di vista dell'emettitore (L2)
0x104a40 (callback ELink, vtable 0x11b92b8) per ogni emettitore del set: flag della risorsa `[[em+0x1e0]+0x318]`:
- bit0 ("solo vista propria"): `em+0x3c = tab_A[idx+1]` con tab_A 0xf23820 = {0, 1, 2, 4, 8}; idx+1 > 4 → 0 (0x104b04);
- bit1 ("tranne la vista propria"): `em+0x3c = tab_B[idx+1]` con tab_B 0xf23840 = {-1, 14, 13, 11, 7}; idx+1 > 4 → -1;
- scrittura unica a 0x104b08 `str w8,[x0,#0x3c]` (`b9003c08`). Le tabelle sono lette solo qui (xref).
- Il disegnatore della vista mette nel contesto di disegno `1 << view+0x154` (0x6f1ba8) [VERIFICATO]; che nn::vfx confronti questo bit con
  `em+0x3c` e' [IPOTESI forte] (stessa semantica delle tabelle).

### 1.4 Gruppi abilitati per vista (L3)
0x108a2c(dir) (per frame da 0x108484, anche 0x10815c), poi 0x1093e4(dir):
1. Ciclo `x27 = 0..3` (`cmp x27,#4` 0x108c5c): slot locale → viewport (Scene+0xb0), kart proprio `x24`, camera del layer 3D
   `ls->[0x48][x27+2]` (`add x8,x27,#2` 0x108b94) +0x68/+0x70, frustum 0x67702c, poi per ogni kart k < `dir+0x1a8`: flag = attivo
   (0x1426a0(unit)+0x40) && `0x1427b4(unit) & (1<<x27)` && (k == proprio || (0x109630 frustum, raggio 10.0) && distanza < 1000.0
   (costante 0xed5a2c)); si tengono al massimo `limite` kart non propri, i piu' vicini (limite: modo 2 → 1, modo 1 → 1 o 2, modo 0 → 3 o 1).
   Risultato in `dir+0x148 + x27*0xc + k`.
2. Sequenza srotolata 0x108fd4-0x10916c: per le viste R 0..3 `0x3ce558` (svuota la lista: 0x6af9f8), gruppi 0 e 5 (0x3ce528 →
   0x6af940(R, gruppo, vista)), 2D: 0x3ce668 (svuota) e 0x3ce580(0x1e); poi `0x16+i` in 3D e `0x34+i` in 2D per i = 0..3.
3. Per kart k (0x109240): `0xa+k` nella vista i se `dir+0x148+i*0xc+k` (srotolato: +0x148, +0x154, +0x160, +0x16c). Se in nessuna vista
   (w26 = 0): bit 0x40 (nascosto) su tutti gli user della lista `dir+0x88+k*0x10` e 0x125ffc/0x126058(aggregato, 1); altrimenti bit 0x40
   tolto e (…, 0).
4. 0x1093e4: per i = 0..3 (`cmp x22,#4`), se la pila del director della vista (0xc7a48()+0x1f8, stride 0xd0, `cmp w27,#4` clamp) ha in
   cima un nodo tipo 1 e `0x142378(unit)` e' falso → `dir+0x178+i*0xc+kart = 1`; poi gruppo `0x1f+k` in 3D e 2D della vista i.
- 0x3ce528(_, g, v) usa direttamente R e l'indice v (clamp sulla vista 0 se `v >= R+0xf0`): **funziona per v = 4..7 con R a 8 viste**.
  0x3ce580/0x3ce668 passano dal layer 2D `rlm->slot[v].+8` con clamp `cmp #4` → 0: per le viste 4..7 vanno usati i layer 2D della mod.
- Unici scrittori delle liste: 0x6af940 da 0x3ce528, 0x10563c (al cambio scena 0x3c6ee0: svuota tutte le viste e aggiunge il gruppo 0 a
  tutte, vista -1) e 0x3c5edc (renderer secondario). **Quindi le viste R 4..7 hanno solo il gruppo 0.** [VERIFICATO]

### 1.5 Effetto sui tre bug
| bug | parte / gruppo | P5/P6 nella propria cella (vista R 4/5) | P5/P6 visti dalle celle 1-4 |
|---|---|---|---|
| derapata | Drift 0x1664b0, gruppo 0xa+k; parte 0x128e28 | gruppo mai abilitato (L3); emettitori "vista propria" a maschera 0 (L2) | solo varianti "altre viste", solo se il kart e' il piu' vicino nel frustum di una camera 1-4; altrimenti nascosto (bit 0x40) |
| scia | WindLine (0x1269ec, gruppo 0xa+k) e/o 0x13069c (gruppo 0x16+idx → 0x15) [IPOTESI sulla parte] | come sopra; con idx -1 il gruppo e' quello del kart 11 | idem |
| fuoco del Pallottolo | KartKiller, gruppo 0 (sempre acceso) | resta L2 (emettitori "vista propria" a maschera 0) e il bit 0x40 dell'aggregato (0x125ffc/0x126058 toccano le parti +0x8/+0x18/+0x20) | visibile solo se una camera 1-4 vede il kart |

## 2. Patch proposte (estendere lo stesso flusso a 8)
Condizione comune: `view8::split` (5-8 locali), vista v = 4..nLocal-1 = slot locale 4+j = layer `proto::layer[j]` = vista R 4+j (ordine di
aggancio 0x68d4f4, gia' loggato in step 2) = layer 2D `hud8::layer2d[j]`; kart `view8::kartOf[v]`. Con 1-4 giocatori tutto inerte.

| id | sito | tipo | parola originale | modifica | rischio |
|---|---|---|---|---|---|
| E1 | 0x1264a8 `ldp x29,x30,[sp,#0x10]` (convergenza dei 4 blocchi di 0x126308) | inline | `a9417bfd` | X19 = user, X20 = parte: se `*(s32*)(X19+0x224) < 0`, kart = `*(s32*)(*(u8**)(X20+8)+0xa8)`; per v = 4..nLocal-1 se `kartOf[v] == kart` → `+0x224 = v` | basso; prerequisito di E2/E3 (idx 4..7 in 0x13069c → gruppi 0x1a..0x1d) |
| E2 | 0x104b08 `str w8,[x0,#0x3c]` in 0x104a40 | inline | `b9003c08` | con split ricalcola W8: idx = `*(s32*)(X22+0x224)`, fl = `**(u32**)(*(u8**)(X0+0x1e0)+0x318)`; bit0 → `idx<0 ? 0 : 1u<<idx`; bit1 → `idx<0 ? ~0u : ~(1u<<idx)` (stessi valori del gioco per idx -1..3 sui bit 0..3, in piu' i bit 4..7) | basso (solo alla creazione del set) |
| E3a | 0x108fb4 `bl 0x3c46d4` (prima istruzione dopo il ciclo `x27<4`) | inline | `940aedc8` | per v = 4..nLocal-1 calcola `vis8[v][k]` con lo stesso algoritmo del §1.4 punto 1 (helper del gioco 0x619698, 0x67702c, 0x109630, 0x1426a0, 0x1427b4, raggio 10.0, distanza `*(float*)(main+0xed5a2c)`, stesso limite per modo) su array della mod `[4][12]`; self = X19 | medio: va replicata l'inizializzazione del buffer frustum (sp+0x78, 0x108c6c-0x108d4c); vedi nota 1 |
| E3b | 0x109170 `ldr w8,[x19,#0x1a8]` (subito dopo la sequenza srotolata 0..3) | inline | `b941aa68` | per v: 0x3ce558(X20, v), 0x3ce528(X20, 0, v), 0x3ce528(X20, 5, v), 0x3ce528(X20, 0x16+v, v); 2D: 0x3c8b1c(layer2d), 0x3c8b34(layer2d, 0x1e), 0x3c8b34(layer2d, 0x34+v) | basso (gruppi 0x1a..0x1d / 0x38..0x3b da confermare liberi) |
| E3c | 0x1092ac `ldrb w8,[x25,#0x16c]` (controllo della vista 3 nel ciclo per kart) | inline | `3945b328` | k = X22: per v con `vis8[v][k]`: 0x3ce528(X20, 0xa+k, v) e `W26 = 1` → il gioco segue da solo il ramo "visibile" (toglie bit 0x40, 0x125ffc/0x126058(…,0)) | basso; W26 e' letto solo dopo (0x1092e8) |
| E3d | 0x109610 `ldp x29,x30,[sp,#0x60]` (uscita di 0x1093e4 dopo il ciclo 0..3) | inline | `a9467bfd` | per v: se la condizione "vista propria" vale → 0x3ce528(X20, 0x1f+kartOf[v], v) e 0x3c8b34(layer2d, 0x1f+kartOf[v]); condizione: pila del director di vp0 (le celle extra seguono vp0 nell'intro, RelCam) con nodo in cima tipo 1 e `!0x142378(unit)` | medio-basso [IPOTESI sulla scelta di vp0] |
| E4 (opz.) | 0x10f184 `strb w9,[x10,#0xfa]` (Lakitu, H6b-L4) | inline | `3903e949` | con split e W21 in 4..7: `W9 = 0x16+W21`, `W8 = 1<<W21` (W8 e' scritto a +0xf8 da 0x10f190): effetti del Lakitu extra solo nella propria cella | basso, solo dopo E3b |

Note:
1. **E3a in alternativa** (piu' semplice, meno fedele): per la vista v solo il kart proprio + il kart non proprio piu' vicino entro
   1000.0 dall'occhio della camera della cella (senza frustum). Da scegliere con il maintainer (regola: chiedere prima di un ripiego).
2. `0x1427b4(unit)` = maschera di viste del kart (`[[unit+0x48]+8]+0x48`, se `+0x45`): il gioco la richiede anche per il kart proprio.
   Se i bit 4..7 non sono mai scritti per le viste extra [IPOTESI: dipende da chi la calcola, non individuato], E3a deve considerare il kart
   proprio sempre visibile e per gli altri usare il bit della vista di P1 o il solo frustum. Da misurare prima (GDB, vedi §4).
3. Gli array `dir+0x148`/`+0x178` non si possono allargare in loco (`+0x178` segue `+0x148`, `+0x1a8` subito dopo): array della mod.
4. Capienza: lista gruppi del disegnatore 32 voci (+0x564..+0x5e3, nessun controllo in 0x6ef3b0): per vista 0, 5, 0x16+v, ≤ 1-3 kart,
   0x1f+k → ben sotto. Layer 2D: 8 gruppi.
5. Siti NON coinvolti in questi bug: 0x3d230 (`slot+2`, camera di un layer per un oggetto a maschere +0x114/+0x388, 0x3c270/0x3dc34):
   per slot 4..7 prenderebbe i layer 2D (slot 6..9) [IPOTESI: effetti a schermo, forse il Calamaro (bug 4)]; i ~20 siti `cmn #-1; cmp #5`
   iterano i viewport della Scene (P5-P8 non ci sono) e qui compaiono solo dentro 0x126308/0x108a2c/0x1093e4. ViewManualEffect (0x105b20,
   gruppi 0x16..0x19) esiste solo con `settings+8` = 4 o 7.

## 3. Rischi
- Ordine: 0x126308 gira alla creazione delle parti; `view8::kartOf` e' scritto in SceneInitRaceHook (0x7e76b8). Che le parti nascano dopo e'
  [IPOTESI forte] (come i Lakitu, step6b): E1 deve loggare `kart → v` le prime volte.
- Gruppi 0x1a..0x1d / 0x38..0x3b: se un effetto del gioco li usa gia' (assegnazione diretta di gruppo fuori dall'handle), comparirebbe nelle
  celle 5-8. Verifica: log dei gruppi distinti visti a 0x780d6c per qualche secondo di gara [proposta].
- Costo: E3a raddoppia il ciclo di visibilita' (≤ 4 viste x 12 kart, trascurabile).
- 5P/7P: la cella vuota (spettatore, `spect::View()`) non ha un kart proprio; con E3b/E3c la si puo' trattare come vista senza kart proprio
  (solo gruppi 0/5 e kart vicini) oppure lasciarla col solo gruppo 0 come oggi [da decidere].

## 4. Verifica
Statica gia' fatta: parole originali della tabella §2 lette da `main.bin`.
In Eden/GDB prima dell'implementazione (misure, nessuna patch):
1. Gara a 6: per R (`*(u64*)(0x3c46d4()+0x298)`) e v = 0..5: `d = *(u64*)(*(u64*)(R+0xf8) + v*0x3e0 + 0x398)`, contare `*(s32*)(d+0x5e4)` e
   i gruppi `d+0x564..` → atteso: viste 0-3 con 0, 5, 0x16+v, 0xa+k…; viste 4-5 solo 0.
2. `user+0x224` degli user della lista `dir+0x88+k*0x10` per i kart di P5/P6 → atteso -1.
3. `0x1427b4(unit)` per i kart di P5/P6 → bit 4/5 presenti o no (nota 2).
Prova a video (maintainer, prima e dopo): gara a 5, P1 e P5 vicini, entrambi derapano: guardare la cella 1 (scintille di P5?) e la cella 5
(scintille di P1 e di P5?).

## 5. Misure in Eden (4 dic 2026, gara a 5, hook di sola misura temporanei su 0x126308 e 0x1093e4) [VERIFICATO]
- Liste gruppi del renderer "Main" (6 campioni): viste R 0..3 = `0 5 0x16+v` + `0xa+k` dei kart visibili + `0x1f+k` del kart proprio
  (es. vista 0: `0 5 16 a b 1f`); **viste R 4..7 = solo `0`** in tutti i campioni. Indice di vista del disegnatore (+0x154) = v per v = 0..7.
- `user+0x224`: 8 user per kart locale; P1-P4 = 0..3, **P5 (kart 4) = -1** su tutti gli 8. Le parti nascono dopo SceneInitRaceHook
  (kartOf gia' scritto quando 0x126308 gira): E1 puo' usare kartOf.
- `0x1427b4(unit)` = **0xf per tutti i kart, anche P5**: i bit 4..7 non esistono. E3a non puo' usare la maschera cosi' com'e': va trovato
  lo scrittore della maschera ed esteso a 8 bit (flusso originale) prima di replicare il test.
- Visibilita' `dir+0x148` (viste 0..3): il kart di P5 risulta visibile nella vista 3 quando P4 gli e' vicino (`0 0 0 1`).
- Gruppi 0x1a..0x1d e 0x38..0x3b: mai presenti nelle liste 3D delle viste 0..3 nei campioni (liste 2D non misurate).
- Utente: in 5P nessuna scintilla di derapata ne' scia per P5 (screenshot non disponibili).
