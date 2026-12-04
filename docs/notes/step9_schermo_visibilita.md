# Step 9 – Calamaro senza inchiostro e kart invisibile per P5-P8 (analisi statica, 4 dic 2026)

Bug segnalati su console (gare a 5 e 6, solo P5/P6): A. il Calamaro non macchia la cella di P5/P6; B. il kart di P5/P6 ogni tanto
sparisce. Analisi solo statica sul main 4.0.1 (offset = main decompresso; IPS = offset + 0x100). Nessuna modifica al codice.
Legenda: [V] verificato all'indirizzo citato, [I] ipotesi.

## 0. Risposta breve
- **ScreenFxFlagHook (0x1088c8) NON e' la causa del bug A** [V]. 0x1088c8 ha un solo chiamante (0xcec5c, controller di camera
  vt+0x38) e scrive un flag (+0x12) in una tabella per vista di un sotto-oggetto di sys+0x268 (`+0x70`) creato SOLO con settings+8 = 4
  o 7 (0x1082ec/0x1082f4) e con 4 voci da 20 B (0x108304 `orr w1,wzr,#4` -> 0x105b20, count a +0xd8, array a +0xe0). Per P5..P8
  non esiste un controller di camera, quindi la funzione non viene mai chiamata con le loro viste. L'hook resta corretto per la cella
  vuota dello spettatore.
- **Causa del bug A [V]**: gli effetti a schermo del kart k (ScreenInk, ScreenInk_2D_Lv1..3, ScreenBlur, ScreenRocketStart,
  ScreenWindLine, ScreenWater*, ScreenDigitalPin, ScreenSnow) sono particelle del gruppo ptcl **0x1f + k**. Il gioco le rende visibili
  solo nella vista il cui kart e' k, cercando la vista in Scene+0xb0[0..3] (4 slot):
  1. **0x1093e4** (per frame, subito dopo 0x108a2c) marca `flag[v][k]` per v = 0..3 (`cmp x22,#4` a 0x109520) e poi (0x109538..)
     aggiunge il gruppo 0x1f+k alla vista 3D v (0x3ce528 -> 0x6af940 R) e al layer **2D Sub v** (0x3ce580 -> 0x3c8b34);
  2. **0x14fc28** (posizionamento davanti alla camera, chiamato 9 volte da 0x14fad8, tra cui ScreenInk) cerca lo slot locale del kart
     fra 0..3 (`cmp x22,#3` a 0x14fcd0) e se non lo trova esce senza aggiornare la matrice dell'emettitore; poi usa il layer
     `layerSystem[slot + 2]` (0x14fcf8).
  Per P5..P8 lo slot non esiste (la Scene della mod e' un 4P): l'inchiostro viene creato (0x284dc -> 0x109828 -> 0x14f7c8, nessun
  controllo di vista) ma non e' mai posizionato ne' disegnato in nessuna vista.
- **Meccanismo comune con gli effetti del kart (derapata, scia, fuoco)** [V, da passare all'altro agente]: 0x108a2c gestisce per le
  sole viste 0..3 (`cmp x27,#4` a 0x108c5c) anche il gruppo ptcl **10 + k** (effetti del kart k: 0x125b1c, 0x126b90, 0x129424,
  0x12ddc4, 0x13325c scrivono `group = kart + 0xa` in emitterSet+0xfa) e il bit 0x40 "fermo" (emitterSet+0xd0) sugli emettitori del
  kart che non e' vicino/visibile in nessuna delle viste 0..3 (0x1091b8..0x1091c4, 0x125ffc/0x126058). Le viste 3D 4..7 restano con il
  solo gruppo 0 impostato dal reset 0x10563c. Quindi: nelle celle 5-8 non si vede nessun effetto ptcl dei kart; e gli effetti di P5..P8
  si fermano quando P5..P8 non sono vicini a P1..P4.
- **Bug B (kart invisibile)**: nessuna causa certa. Il sito piu' sospetto e' la visibilita' per vista del kart **0x16d500**, srotolata
  per le viste 0..3 e guidata da **Vehicle+0xac** (vista propria), che il gioco assegna con un ciclo srotolato su Scene+0xb0[0..3]
  (0x16fdb8..0x16ff30): per P5..P8 resta **-1** [V]. Vedi §4.

## 1. Strutture coinvolte
| oggetto | campo | significato | prova |
|---|---|---|---|
| sys+0x268 (getter 0x398898) | +0x148 u8[4][12] | kart k "vicino" nella vista v (12 B per vista) | 0x108f80, 0x109244 [V] |
| | +0x178 u8[4][12] | kart k e' il kart della vista v (effetti a schermo) | 0x109408..0x109514 [V] |
| | +0x88/+0x90 (16 B per kart) | lista degli emettitori del kart k (riempita da 0x10850c con 0x1426b0) | 0x108528, 0x1085c4 [V] |
| | +0x1a8 | numero di kart (settings+0x180) | 0x108a64 [V] |
| | +0x1b0 | numero di viewport attivi (Scene vp+8 == 1) | 0x108388 [V] |
| | +0x70 | oggetto per vista a 4 voci (solo settings+8 = 4/7; effetti di percorso [I]) | 0x108304 [V] |
| R (renderer "Main") vista v | +0x398 -> +0x564 int[], +0x5e4 count | lista dei gruppi ptcl disegnati nella vista 3D v (append senza limite) | 0x6ef3b0 [V] |
| layer 2D (0x1678 B) | +0x1080..+0x109c int[8] | gruppi ptcl del layer (-1 = libero) | 0x3c8b34 aggiunge, 0x3c8b1c azzera [V] |
| RLM | +0x9c4 + slot*0x20 | indice del 2D Sub dello slot nella lista +0xb8/+0xc0 | 0x3caea0 [V] |
| oggetto effetti a schermo (0x420 B, ctor 0x14e388) | +0x3a4 | indice del kart | 0x14e4c4 [V] |
| | +0x10 + id*0x48 | emettitori: 0 Blur, 1 RocketStart, 2 WindLine, 3 Ink, 4 Ink_2D, 5 Water2a, 6 Water2b, 7 DigitalPin, 8 Water4, 9 Snow | 0x14e568.., tabella nomi 0x150020 [V] |
| | +0x2e0.. +0x370 | risorse "ScreenInk", "ScreenInk_2D_Lv1..3", DigitalPin/Gre, Snow | 0x14e6a0.. [V] |
| | emitterSet(+0x8)+0x120 -> +0xfa | gruppo ptcl = 0x1f + kart | 0x14e54c..0x14e558 [V] |
| KartUnit | +0x48 | maschera "kart visibile nella vista v" (bit 0..3) | 0x16d570.., lettore 0x1427b4 [V] |
| Vehicle | +0xa8 kart, **+0xac vista propria (-1 = nessuna)** | assegnata da 0x16fdb8..0x16ff30 | [V] |

API usate dal gioco (tutte [V]): 0x3ce528(rlm, gruppo, vista) = 0x6af940(R, gruppo, vista) senza clamp (vista < R+0xf0, altrimenti
voce 0); 0x3ce558(rlm, vista) = svuota la lista della vista 3D; 0x3ce580(rlm, gruppo, slot) = 0x3c8b34(2D Sub dello slot, gruppo) con
**clamp slot >= 4 -> 0**; 0x3ce668(rlm, slot) = 0x3c8b1c (svuota i gruppi del 2D Sub, stesso clamp).

## 2. Bug A in dettaglio
### 2.1 Disegno per vista (0x108a2c + 0x1093e4)
- 0x108fb4..0x109170 (fine di 0x108a2c), per v = 0..3 srotolato: svuota la vista 3D v (0x3ce558), aggiunge i gruppi 0 e 5, svuota il
  2D Sub v (0x3ce668) e gli aggiunge il gruppo 0x1e; poi gruppi 0x16+v (vista 3D) e 0x34+v (2D Sub) [V]. Poi per kart k: gruppo 10+k
  nelle viste in cui k e' vicino (§0).
- 0x1093e4: azzera +0x178..+0x1a7; per slot v < 4: vp = Scene+0xb0[v], vp attivo, kart = vp.kart, cima della pila del director per
  vp di tipo 1 (0xc7a48, dir+0x1f8 + clamp4(vp)*0xd0, +0x80 count, +0x78 nodo, tipo +0xc == 1), e `!0x142378(kart)` (bit 2 di
  [kart+0x48]+0x171) -> `flag[v][k] = 1`. Poi (0x109538..0x10960c) per ogni kart e ogni v con flag: 0x3ce528(rlm, 0x1f+k, v) e
  0x3ce580(rlm, 0x1f+k, v) [V].
- Le viste 3D 4..7 (layer 3D Sub4..7 della mod, collegati a R con 0x68d4f4 in RlmAttachHook) e i layer 2D Sub4..7 della mod non
  ricevono mai ne' l'azzeramento ne' i gruppi [V: nessun riferimento nella mod a 0x3ce528/0x6af940/0x3c8b34].

### 2.2 Posizionamento (0x14e7d4 per frame, 0x14fad8 al disegno)
Cinque cicli "trova lo slot locale del mio kart" (slot 0..3 su Scene+0xb0, confronto con +0x3a4), tutti uguali [V]:
| sito (`cmn` dopo il ciclo) | parola | registro slot | uso dello slot |
|---|---|---|---|
| 0x14ecc4 | 0x310006bf | w21 | 0x108968(sys+0x268, slot) sui percorsi 0x25/0x78, poi ScreenWindLine (+0xa0) [V] |
| 0x14f000 | 0x3100079f | w28 | solo trigger di +0x250 (ScreenWater4) [V] |
| 0x14f094 | 0x310006df | w22 | `layerSystem[slot+2]` a 0x14f0b0 (camera della vista, percorso con +0x234 == 0xd) [V] |
| 0x14f534 | 0x310006ff | w23 | crea ScreenSnow (+0x298) sul percorso 0x65 [V] |
| 0x14fcdc | 0x310006ff | w23 | **0x14fc28**: `layerSystem[slot+2]` a 0x14fcf8, matrice davanti alla camera -> emitterSet+0xc0..+0xe0, +0x180 |= 8 [V] |

`layerSystem[slot+2]` = 3D Sub slot (slot 2..5). Per i 3D Sub4..7 della mod gli slot del layerSystem sono 14..17 (proto::FirstSlot),
quindi lo slot locale 4+j deve diventare l'indice 14+j, non 6+j (che e' 2D Sub0).

## 3. Correzioni proposte per A (flusso originale con N = 8)
| # | sito | parola originale | tipo | cosa fa | rischio |
|---|---|---|---|---|---|
| A1 | 0x14ecc4, 0x14f000, 0x14f094, 0x14f534, 0x14fcdc | vedi tabella §2.2 | inline (prima del `cmn`) | se il registro slot == -1, `view8::split` e `[x19+0x3a4] == kartOf[4+j]` (j < nLocal-4) -> slot = 4+j. Gli hook stanno prima di un `cmn`, niente flag in gioco | basso; x19 = oggetto effetti in tutti e 5 i siti [V] |
| A2 | 0x14f0b4, 0x14fcfc | 0x8b29cd0b (`add x11,x8,w9,sxtw #3`) | inline | w9 = slot+2: se w9 >= 6 (slot >= 4) -> w9 = 14 + (slot-4) (3D Sub4..7). Il `cmp w10,w9` successivo resta valido (capacita' 32) | basso |
| A3 | 0x108968 dal sito 0x14ecfc | – | nessuna (o inline 0x14ecfc) | con slot >= 4 la tabella a 4 voci di sys+0x268+0x70 ricade sulla voce 0 (P1): solo percorsi 0x25/0x78 e solo se l'oggetto esiste | da decidere; [I] effetto minimo |
| A4 | 0x1093e4 | 0xd101c3ff (`sub sp,sp,#0x70`) | trampolino, dopo Orig | per j < Used(): (a) come 0x108fd4..0x1090ec per la vista 4+j: 0x3ce558(rlm, 4+j); 0x3ce528(rlm, 0, 4+j); 0x3ce528(rlm, 5, 4+j); 0x3c8b1c(layer2d[j]); 0x3c8b34(layer2d[j], 0x1e); (b) come 0x109434..0x109514 + 0x109538..: k = kartOf[4+j]; se il viewport extra e' attivo, k >= 0 e `!0x142378(obj kart k)` -> 0x3ce528(rlm, 0x1f+k, 4+j) e 0x3c8b34(layer2d[j], 0x1f+k). rlm = [0x3c46d4()+0x420] | medio: l'indice di vista R dei 3D Sub4..7 deve essere 4+j (log "proto: collega ... -> indice"); la condizione del director (camera di tipo kart) non esiste per le celle extra: equivalente proposto = cella che mostra KartCam (non intro/RelCam) [I] |
- Gruppi per vista 0x16+v / 0x34+v: per v = 4..7 il gioco non ha id (0x16..0x19 e 0x34..0x37 sono 4). Usati dal Lakitu (0x10f16c
  `add w9,w20,#0x16`) e da 0x1307a8 [V]; per le celle 5-8 servirebbero id liberi (0x1a..0x1d sono liberi tra 0x16..0x19 e 0x1e) [I]:
  fuori dallo scopo dell'inchiostro, da decidere insieme agli effetti del kart.
- L'azzeramento (A4 a) e' obbligatorio: 0x6ef3b0 aggiunge alla lista della vista senza controllo di capienza [V].
- Verifica: Calamaro con P5 colpito in 5P e 6P -> inchiostro 3D e macchie 2D nella cella 5; nessuna macchia nelle altre celle; 1P-4P
  invariati (gli hook non fanno nulla senza split).

## 4. Bug B: kart di P5/P6 invisibile
### 4.1 Visibilita' per vista del kart [V]
- 0x16d500(KartUnit, a, b, c) e' chiamata da 0x16cd14 (calc del KartUnit) a 0x16ce00 / 0x16ce4c e da 0x16cfc0. w23 = Vehicle+0xac.
  Per v = 0..3 srotolato: 0x173020(Vehicle, vis, v) (bit v nelle maschere u16 dei modelli: 0x121b0c, 0x141330, 0x116d68),
  0xe0c14(pilota, vis, ..., v) e KartUnit+0x48 bit v. Tre rami:
  - a = 1: visibile in tutte le viste 0..3 (chiamata unica quando Vehicle+0x1cc & 0x400001 == 0, flag KartUnit+0x46);
  - a = 0, c = 1: nascosto in tutte le viste 0..3;
  - a = 0, c = 0: **visibile solo nella vista propria (v == Vehicle+0xac)**.
  Con Vehicle+0x1cc bit 0 la scelta usa +0x1f0 (< 1.0 -> visibile ovunque) e +0xe9: comportamento tipo Boo (sparisce per gli altri dopo
  la dissolvenza) [I]; il bit 0x400000 porta sempre a a = 0 [V], significato [I].
- Le viste 4..7 non vengono mai toccate: restano allo stato di creazione (ModelCreateHook: modelli a 8 viste, visibili ovunque in
  gara) [V]. Vehicle+0xac di P5..P8 = -1 [V], quindi nel ramo "solo vista propria" il kart di P5 e' nascosto in 0..3 (corretto) e resta
  visibile in tutte le celle 5-8 (anche a P6..P8: errore, ma non invisibilita').
- Conclusione: questo meccanismo da solo spiega "P5 visibile quando non dovrebbe" nelle celle 5-8 e "P5..P8 non nascosti/semitrasparenti
  nella propria cella", non un kart che sparisce. [I]

### 4.2 Altri sospetti controllati
| sospetto | esito |
|---|---|
| 0xcdd18 sfera della camera (0x19d3e8 -> 0x19c180 -> 0x690ccc/0x690d2c) | unici chiamanti: controller di camera (0xcdd5c, 0xcdefc, 0xcdf94, 0xce3f4) [V]; P5..P8 non hanno controller; il controller 4 e' gia' rimappato. Escluso, salvo con 5/7 locali (vista dello spettatore). |
| maschere intere 0x68fb7c(model, mask) | nel kart solo i modelli moneta di battaglia (+0x430 "BattleCoin", +0x438 moneta oggetto) con mask da Vehicle+0xac (0x11ea08, 0x121b18) [V]; non toccano il kart. |
| gruppo ptcl 10+k / bit 0x40 | sono effetti particellari, non il modello del kart [V]. |
| Vehicle+0xac = -1 | 908 letture di `+0xac` nel main (non tutte di Vehicle); le letture del kart non sono state censite [I]. |

### 4.3 Proposta per B (prima di qualsiasi patch)
1. Prova su console o in Eden con 5P: annotare **in quali celle** sparisce P5 e con quale oggetto (Calamaro lanciato da P5, colpito,
   Pallottolo Bill, Boo).
2. Log diagnostico (build MK8DX_LOG=1) nel calc 0x16cd14 per i kart di P5..P8: Vehicle+0x1cc, +0xac, +0x1f0, +0xe9, KartUnit+0x48,
   argomenti di 0x16d500. Se l'invisibilita' coincide con a = 0 / c = 1 la causa e' qui.
3. Correzione "N = 8" candidata [I]: (a) estendere l'assegnazione di Vehicle+0xac (ciclo 0x16fdb8..0x16ff30, primo word 0x941cf42a
   `bl 0x8ace60` a 0x16fdb8; fine a 0x16ff34) con un inline a 0x16ff34 (`ldr s0,[x19,#0xf4]`) che, con `Vehicle+0xd0` e +0xac == -1,
   scrive 4+j se `Vehicle+0xa8 == kartOf[4+j]`; (b) trampolino su 0x16d500 (prima parola 0xa9bc5ff8) che dopo Orig ripete i tre
   rami per v = 4..Used()+3 con 0x173020/0xe0c14 e KartUnit+0x48 bit 4..7. Rischio alto per (a): i lettori di Vehicle+0xac che
   indicizzano array a 4 voci vanno censiti prima (clamp a 0 = P1, o letture fuori array).

## 5. Riepilogo dei siti
| sito | parola | funzione | stato |
|---|---|---|---|
| 0x1088c8 | 0xf9403808 | flag per vista (sys+0x268)+0x70, 4 voci, solo da 0xcec5c | ScreenFxFlagHook corretto, non legato all'inchiostro [V] |
| 0x108c5c | 0xf100137f `cmp x27,#4` | 0x108a2c: kart vicini per vista, gruppi 10+k, bit 0x40 | da estendere per gli effetti del kart (altro agente) |
| 0x109520 | 0xf10012df `cmp x22,#4` | 0x1093e4: kart proprio per vista, gruppi 0x1f+k | A4 |
| 0x14ecc4 / 0x14f000 / 0x14f094 / 0x14f534 / 0x14fcdc | §2.2 | ricerca slot proprio 0..3 | A1 |
| 0x14f0b4 / 0x14fcfc | 0x8b29cd0b | `layerSystem[slot+2]` | A2 |
| 0x16fdb8..0x16ff30 | 0x941cf42a (inizio) | Vehicle+0xac su Scene+0xb0[0..3] | B, dopo la prova |
| 0x16d500 | 0xa9bc5ff8 | visibilita' del kart per le viste 0..3 | B, dopo la prova |
