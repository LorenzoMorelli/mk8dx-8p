# Step 9 – Aiuti di P5-P8 nella selezione personaggi/kart (analisi statica, 4 dic 2026)

Bug [VERIFICATO dall'utente in Eden, 6 giocatori]: nella selezione personaggi/kart P5 e P6 premono L / Y / R e nessun aiuto cambia;
per P1-P4 si'. In pausa gli aiuti di P5-P8 funzionano (step 7). Offset = main 4.0.1; parole lette da main.bin.

## 1. Sintesi
Gli aiuti della selezione sono gli stessi controlli L_SwitchBtn della pausa (stessa classe, ctor 0x51c088, onCreate 0x51c110), figli dei
pannelli L_Name della pagina CharaParts 8pl 0x12 (set B, step 5c). L'input di un giocatore i arriva al controllo solo se **due** maschere
hanno il bit i:
1. maschera del controllo (obj+0x88 = ctl+0x58): l'onCreate 0x51c110 la restringe con una catena srotolata per i = 0..3; per i >= 4
   resta 0x80000000 (nessun pad) [VERIFICATO 0x51c348..0x51c42c];
2. maschera della pagina proprietaria (CharaParts+0x1a8): l'onCreate CharaParts la imposta in base al numero di L_Name con `cmp #3` ->
   0xf per qualunque numero > 3 [VERIFICATO 0x4beeb4..0x4beeec].
In pausa la mod corregge il punto 1 "a valle" in BtnScanHook (solo con `view8::split` != 0, cioe' dopo SceneInitRace) e il punto 2 sulla
pagina della pausa (PauseFrame, `p+0x1a8 |= bit`). Nella selezione nessuno dei due e' esteso: **causa piu' probabile [IPOTESI forte,
coerente con tutte le letture statiche]**. Correzione proposta secondo "flusso originale con N = 8": estendere i due siti alla fonte
(due hook inline), poi togliere la correzione a valle in BtnScanHook.

## 2. Percorso dell'input degli aiuti nella selezione [VERIFICATO statico]
- **Pannelli L_Name**: l'onCreate CharaParts (0x4be8d0) crea w20 pannelli (ciclo 0x4becbc..0x4bed28) chiamando la fabbrica 0x4bef20 con
  giocatore = w21 = 0..w20-1, salvato in L_Name+0x108 (0x4befbc `str w25,[x23,#0x108]`). Sulla 0x12 w20 = 8 (CharaPartsSlotCountHook
  0x4beb04), quindi L_Name_04..07 hanno giocatore 4..7.
- **Figli L_SwitchBtn**: l'onCreate di L_Name 0x4bd9a4 (vtable L_Name 0x1278f38, voce +0x48) crea tre L_SwitchBtn con descrittore
  0x51c070(&d, &tipo, L_Name+0x108, 0) a 0x4bdc90 (tipo 1 = Y), 0x4bdd40 (tipo 0 = L), 0x4bddf4 (tipo 2 = R); ctor 0x51c088: giocatore in
  obj+0xc8 (0x51c0d8), tipo in obj+0xcc, +0xd0 = 0, +0xd1 = 1. Controllo a obj+0x30 con vtable 0x1285598 (la stessa che BtnScanHook
  riconosce in pausa). Pagina proprietaria = [L_Name+0x50] = la CharaParts (registrazione 0x8bc0c4 con x0 = [x20+0x50]).
- **Abilitazione per frame**: L_Name vt+0x58 = 0x4be1b0 accende/spegne il bit 31 di obj+0x88 dei tre pulsanti a fine animazione
  d'ingresso; nessun indice, vale per tutti gli 8 pannelli.
- **Scanner**: ogni L_SwitchBtn ha uno scanner a obj+0xd8 (ctor 0x8b4010, collegato col controllo da 0x8ae9cc a 0x51c3b4), tasto in
  obj+0xf8 (0x51c2d0: L 0x800, Y 0x400, R 0x1000). Lo scanner 0x8b4038 prova i pad 0..4 srotolati; BtnScanHook aggiunge 5..7 con
  `padui::active8`. Per ogni pad i: `0x8ae0d0(ctl,i)` = ctl+0x78 attivo, ctl+0x58 bit 31 **e bit i**, poi `0x8ba634(ctl+0x20, i)` = pagina
  +0x1a8 bit 31 **e bit i**, pagina +0x120 == 4 (aperta), blocco globale `0x8bf09c()+0x30 & (bit i | bit 31) == 0`, pagina 0xb +0x158 == 0.
- **Evento**: 0x51cc2c (vt +0x68 dell'oggetto): con +0xd1 e sorgente == scanner +0xd8 chiama il toggle 0x51cd34, che fa
  `entry = 0x8be068(0x8bf158(+0xc8))` (gia' a 8: C1 0x8be078 `cmp #7`, B1i 0x86ec08 `cmp #7`) e scrive entry+0x20c / +0x208 (+ kart) /
  +0x209 come in pausa (step7_plan_hud8.md §B.1).
- **Pagina kart**: con p5 set B la kart usa la stessa 0x12 (+0x3a8); il ciclo 0x4c1b88 che aggiorna i pulsanti (0x4be2f0) e' gia' esteso
  (clamp 0x4c1b8c `cmp x21,#8`, +0x904 -> +0xa28 a 0x4c1b98). Quindi la stessa correzione vale per la kart [IPOTESI forte].

## 3. Siti con il limite a 4

### S1 – maschera del controllo L_SwitchBtn (onCreate 0x51c110) [VERIFICATO statico]
- 0x51c348 `ldr w9,[x19,#0xc8]` (b940ca69) carica il giocatore; catena 0x51c350..0x51c42c: i = 0 -> bit 0, 1 -> bit 1, 2 -> bit 2,
  3 -> bit 3 (bit 0..3 dei non scelti azzerati); per i >= 4 il ramo 0x51c424 `b.ne 0x51c380` (54fffae1) azzera anche il bit 3 ->
  obj+0x88 = 0x80000000. Tutti i rami confluiscono in **0x51c388 `add x21,x19,#0x108` (91042275)** subito dopo l'ultima scrittura
  (0x51c384 `str w8,[x19,#0x88]`, b9008a68).
- Correzione: **INLINE a 0x51c388**, x19 = oggetto L_SwitchBtn. Callback: `pl = W(x19+0xc8); if (4 <= pl < 8) [x19+0x88] =
  ([x19+0x88] & ~0xff) | (1 << pl)`. Nessun registro modificato (w8 viene ricaricato a 0x51c3c4 da +0xd0), nessun cmp/b.cond a cavallo.
  Alternativa equivalente: TRAMPOLINE su 0x51c110 (d101c3ff `sub sp,sp,#0x70`), stessa scrittura dopo Orig (la maschera e' letta solo
  dallo scanner).
- Vale per tutti i L_SwitchBtn (selezione e pausa): in pausa produce gia' alla creazione lo stesso valore che oggi BtnScanHook mette al
  primo frame. Dopo S1 il ramo "pulsante aiuti" di BtnScanHook (main.cpp, `view8::split && vtable 0x1285598`) non scatta piu'
  (`m & 0xff` non e' 0): da togliere nello stesso commit (correzione a valle, non piu' necessaria).
- Rischio: basso. In 1-4P non esistono L_SwitchBtn con giocatore >= 4 tranne quelli della 0x12, che in 1-4P resta chiusa (+0x120 != 4)
  e senza i bit 4..7 di pagina se S2 e' condizionato al numero di pannelli (vedi sotto).

### S2 – maschera della pagina CharaParts (onCreate 0x4be8d0) [VERIFICATO statico]
- 0x4beeb8 `ldr w8,[x19,#0x1a8]` (b941aa68), poi per w20 = 1 -> |1, 2 -> |3, 3 -> |7, > 3 -> |0xf (0x4beee0 `orr w8,w8,#0xf`
  32000d08, 0x4beee4 `cmp w20,#3` 71000e9f, 0x4beee8 `csel w8,w8,w9,hi` 1a898108); scrittura **0x4beeec `str w8,[x19,#0x1a8]`
  (b901aa68)**. Con w20 = 8 (pagina 0x12) i bit 4..7 restano spenti; nessun'altra scrittura di CharaParts+0x1a8 nel gioco (unici
  scrittori nel framework: 0x8ba444, valore iniziale 0x80000001) ne' nella mod.
- Correzione: **INLINE a 0x4beeec** (l'hook gira prima dello `str`), x19 = pagina, w20 = numero di L_Name gia' portato a 8 da
  CharaPartsSlotCountHook: `if (4 < W20 <= 8) W8 |= (1u << W20) - 1`. Stesso criterio del gioco (bit per pannello creato), N = 8.
  Alternativa senza hook nuovo: in CharaPartsCreateHook (trampolino 0x4be8d0, dopo Orig) `page+0x1a8 |= (1 << n) - 1` con
  n = page+0x1e8 se n > 4.
- Rischio: basso/medio [IPOTESI]. La 0x12 riceve input solo da aperta (0x8ba634 richiede +0x120 == 4), cioe' con 5-8 giocatori. Altri
  controlli della 0x12 con bit 4..7 nella propria maschera: i pannelli L_Name e i figli creati dal ciclo 0x4bdba4 nascono con 0x8000000f
  (ctor 0x8ad888), quindi restano chiusi ai pad 4..7; i set B di sel8b/p5 appartengono alle pagine 0x2e/0x31, non alla 0x12. Da
  verificare nel log che la 0x12 non abbia scanner di pagina propri (eventi di P5-P8 verso vt+0x2d0 della CharaParts).

### Correzione esistente a valle (pausa) e perche' non basta nella selezione [VERIFICATO main.cpp]
- BtnScanHook corregge solo la maschera del controllo e solo con `view8::split` != 0 (impostato in SceneInitRace, mai azzerato nel menu):
  nella prima selezione e' 0; dopo una gara a 5-8 la maschera del controllo verrebbe corretta anche in selezione, ma la maschera della
  pagina 0x12 (S2) resta 0x8000000f: **aiuti fermi anche dopo una gara** [previsione IPOTESI, verificabile].
- La pagina della pausa riceve i bit 4..7 da PauseFrame (`p+0x1a8 |= bit`): per questo in pausa funziona.

## 4. Punti gia' a 8 (nessuna azione) [VERIFICATO]
Ciclo di creazione L_Name (w20 = 8), giocatore L_Name+0x108 = 4..7, abilitazione 0x4be1b0, scanner pad 5..7 (BtnScanHook con active8),
pad 4 nello scanner originale (tocco spostato a idx 8), entry del giocatore (0x8be078, 0x86ec08), ciclo kart 0x4c1b88 (0x4c1b8c,
0x4c1b98), salvataggio/caricamento aid8 (AidsSaveHook 0x3fe040 da 0x4c3c1c a fine kart; ProfileToEntriesHook 0x3fdd70 da 0x4b72d4 con
`sel8::slotsReady`).

## 5. Rischi residui da misurare
1. **entry+0x200 nullo per i locali 4..7 nel menu** [IPOTESI, rischio crash su console]: il toggle Y (tipo 1) legge `[entry+0x200]+0x394`
   senza controllo (0x51cdac `ldr x8,[x0,#0x200]` poi 0x51cdb0 `ldrb w9,[x8,#0x394]`); la mod stessa controlla entry+0x200 prima di usarlo
   (RebindByIndexHook, aid8::Apply). Se nel menu e' nullo solo per 4..7, dopo S1+S2 il tasto Y di P5-P8 farebbe una lettura non mappata
   (in Eden 0, sulla console crash). Misura: log in CharselEnterHook di `aid8::GpOf(i)` e `[+0x200]` per i = 0..7, piu' sanitizer
   (use_gdbstub + recloop) mentre P5 preme Y. Se nullo: chiedere conferma prima di qualunque guardia.
2. Blocco globale `0x8bf09c()+0x30` [IPOTESI]: bit 4..7 presumibilmente sempre 0 (P5-P8 navigano gia' la griglia sulla 0x2e, ma quella
   passa dallo stesso 0x8ba634): rischio basso.
3. Persistenza: con gli aiuti che cambiano in selezione, l'ombra aid8 si aggiorna solo a fine kart (0x4c3c1c) e in gara (0x535404); se si
   torna indietro dalla kart senza confermare il gioco originale per P1-P4 si comporta allo stesso modo (nessun salvataggio) [IPOTESI].

## 6. Conferma prima della patch (facoltativa, col debugger) e prova dopo
Conferma dell'ipotesi senza codice: Eden con stub GDB, selezione a 6, interruzione manuale; dal log `sel8b: set B selezione costruito su
0x12 <nm>` si prende l'indirizzo della 0x12; `x/wx nm+0x1a8` (atteso 0x8000000f), e per un L_SwitchBtn di P5 (L_Name = [[nm+0x1f0]+8*4],
pulsanti = [[L_Name+0x118]+8*k]) `x/wx obj+0x88` (atteso 0x80000000 o 0x8000000f.. con bit 31 secondo l'animazione). Con
`set *(int*)(nm+0x1a8) |= 0x30` e `set *(int*)(obj+0x88) |= 0x10` (stepi, poi continue) P5 dovrebbe cambiare quell'aiuto.

Righe di log da aggiungere con la patch (build MK8DX_LOG=1):
- S1: `[mk8dx-8p] aiuti8: L_SwitchBtn %p giocatore %d tipo %d maschera 0x%x pagina 0x%x` (prime 24 volte; pagina = id di [obj+0x50]+0xe8);
  attese 24 righe all'ingresso nel menu (8 L_Name x 3) con maschere 0x...10/20/40/80 sulla pagina 0x12, e 3 x (N-4) in pausa.
- S2: `[mk8dx-8p] aiuti8: CharaParts 0x%x +0x1a8 = 0x%x (L_Name %d)`: atteso 0x800000ff per la 0x12, 0x8000000f per la 0x16.
- Una tantum in BtnScanHook (diagnostica, poi da togliere): `0x8ae0d0(ctl,pl)` vero per pl >= 4 su un controllo 0x1285598.
- Gia' presenti: `aid8: salvati aiuti 5-N ... (R=...)` a fine kart e `p6: salvati` su SD.

Prova in Eden (dopo la patch):
1. Avvia una partita a 6 giocatori fino alla selezione personaggi.
2. Con P5 premi L, poi R, poi Y: le icone degli aiuti sotto il nome di P5 devono cambiare a ogni pressione. Ripeti con P6.
3. Controlla che P1-P4 cambino ancora i propri aiuti e che i tasti di P5 non cambino quelli di altri giocatori.
4. Scegli i personaggi, passa alla kart, ripeti il punto 2 per P5 e P6.
5. Conferma i kart, avvia la gara, apri la pausa con P5: gli aiuti mostrati devono essere quelli scelti in selezione.
6. Esci dalla gara, torna alla selezione: gli aiuti di P5-P6 devono essere ancora quelli scelti; ripeti il punto 2.
7. Regressione: partita a 4 giocatori, gli aiuti di P1-P4 in selezione e in pausa come prima.

## Riepilogo offset
| sito | offset | parola originale | significato | correzione |
|---|---|---|---|---|
| S1 | 0x51c388 | 91042275 | confluenza dopo la catena srotolata 0..3 di obj+0x88 (0x51c348..0x51c42c) | INLINE: obj+0x88 = (& ~0xff) \| 1<<pl per pl 4..7 |
| S1 alt. | 0x51c110 | d101c3ff | onCreate L_SwitchBtn | TRAMPOLINE, stessa scrittura dopo Orig |
| S2 | 0x4beeec | b901aa68 | `str` maschera pagina CharaParts (0xf per n > 3) | INLINE: W8 \|= (1<<W20)-1 se 4 < W20 <= 8 |
| S2 alt. | 0x4be8d0 | d10303ff | CharaPartsCreateHook esistente | dopo Orig: page+0x1a8 \|= (1<<n)-1 |
| pulizia | BtnScanHook (0x8b4038, f81e0ff3) | – | ramo maschera aiuti con view8::split | togliere dopo S1 |
| rischio | 0x51cdac | f9410008 | toggle Y legge [entry+0x200]+0x394 senza controllo | misurare entry+0x200 per 4..7 nel menu |
