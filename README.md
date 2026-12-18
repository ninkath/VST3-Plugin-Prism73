# PRISM 73

Komplett gitarrigg i én stereo VST3-plugin (Windows), inspirert av David Gilmours Pink Floyd-lyder. Den tar et rent DI-signal fra gitaren og gir ferdig lyd ut. Laget med JUCE.

## Signalvei

GATE, så COMP, FUZZ/DRIVE, EQ, MODULATION, forsterker (BRITISH CLEAN 100), 4x12 CAB, DRUM ECHO og til slutt ROTARY.

Alle pedalene og kabinettet har egen fotbryter, og lampen i hjørnet lyser i prismefarge når modulen er på.

## Modulene

| Modul | Kontroller |
|---|---|
| **GATE** (øverst til høyre) | Terskel for noise gate. Helt ned er den av. Den grønne lampen lyser når gaten er åpen. |
| **COMP** (rød) | SUSTAIN (hvor mye den jevner ut og holder tonen) og LEVEL. Lampestripen viser gain reduction. Den justerer selv nivået etter hvor mye den komprimerer, så volumet holder seg omtrent likt når SUSTAIN endres. |
| **FUZZ / DRIVE** (oransje) | TYPE: SILICON (varm 70-tallsfuzz), RAM'S HEAD (tykk, fiolinaktig sustain) eller TUBE BOOST (varm overdrive). GAIN, TONE (mørk til lys) og LEVEL (5 er omtrent samme volum som uten pedal). MID: SCOOP, FLAT eller BOOST (+6 dB rundt 800 Hz for soloer). |
| **EQ** (gul) | Fire faste bånd: 100 Hz, 400 Hz, 800 Hz og 3,2 kHz, ±12 dB. |
| **MODULATION** (grønn) | TYPE: VIBE eller FLANGER. RATE, DEPTH og MIX. |
| **BRITISH CLEAN 100** | Ren rørforsterker med mye headroom. Kanalene NORMAL og BRILLIANT, der BRILLIANT gir mer diskant. GAIN, BASS, MIDDLE, TREBLE, PRESENCE og MASTER. Den holder seg ren ved normal GAIN og begynner å knase når GAIN og MASTER står høyt. |
| **4x12 CAB** | Innebygd 4x12-kabinett. LOAD IR laster din egen impulsrespons (.wav), og DEFAULT går tilbake til den innebygde. Fotbryteren slår kabinettet av, hvis du vil bruke en egen IR-plugin. Filbanen lagres i prosjektet. |
| **DRUM ECHO** (cyan) | Flerhodeekko med magnetisk trommel. TIME er 30 til 450 ms mellom hodene. FEEDBACK, TONE (varmt til lyst), WOW (wow og flutter), MIX og HEADS (hodemønster 1 til 12). SYNC låser tiden til tempoet i Cubase, med 1/4, 1/8. (punktert åttendel) eller 1/8T (åttendelstriol). Ekkoene ringer ut når fotbryteren slås av. |
| **ROTARY** (fiolett) | Roterende høyttaler på slutten av kjeden. SPEED er SLOW eller FAST, og den øker og senker farten gradvis. BLEND går fra tørt til full rotary. |
| **ERA** | Laster en hel riggoppsett: **1973 DARK SIDE**, **1975 WYWH** eller **1979 THE WALL**. De tre vises også i Cubase sin programliste. |

Dobbeltklikk på en knott for å sette den tilbake til standard, og hold musepekeren over en kontroll for en kort forklaring. Vinduet åpner på 75 % størrelse og kan gjøres større og mindre.

### Era-oppsettene

| Era | Innstilling |
|---|---|
| **1973 Dark Side** | Silisiumfuzz, vibe og ekko på hode 1+3. |
| **1975 WYWH** | Lang, ren sustain, tube boost, BRILLIANT-kanalen, langsom rotary og romslig ekko på hode 1+2+3. |
| **1979 The Wall** | Ram's Head med mellomtoneboost, flanger og ekko på rundt 400 ms. |

Alle tre spiller omtrent like høyt.

## Bygging med GitHub (som før)

1. Lag et nytt, tomt repository på GitHub.
2. Last opp alle filene. Mappen `.github/workflows/` må ligge i roten av repoet.
3. Gå til **Actions**, vent på grønt merke og last ned **PRISM-73-Windows**.

## Bygge selv på Windows

Med Visual Studio Community ("Desktop development with C++") og Git, i **Developer PowerShell for VS**:

```powershell
cmake -B build -A x64
cmake --build build --config Release --target Prism73_VST3 Prism73_Standalone
```

## Installere i Cubase

Kopier mappen **PRISM 73.vst3** til `C:\Program Files\Common Files\VST3\` og start Cubase. Sett den på et mono- eller stereospor med DI-gitar. Ekkoet og rotaryen gir stereo ut.

## Tekniske detaljer

- Bare fuzz/drive-pedalen er oversamplet (4x). Latensen er 6 samples (0,1 ms ved 48 kHz), og Cubase kompenserer for den.
- Rørtrinnene i forsterkeren bruker ADAA for å unngå aliasing, uten ekstra latens. Kabinettet bruker konvolusjon med null latens.
- Det innebygde 4x12-kabinettet er bygget fra filtre: bassresonans rundt 105 Hz, en liten dipp i lav-mellomtonen, presence rundt 2,9 kHz og bratt fall over 5 kHz. Det er ikke et opptak av et ekte kabinett. For en mer ekte kabinettlyd kan du laste inn en IR-fil.
- Pluginen bruker rundt 5 % av én CPU-kjerne med alt på.

## Lisens og navn

JUCE er gratis under AGPLv3 eller med en egen JUCE-lisens. Til eget bruk er dette uproblematisk. Panelet bruker generelle navn i stedet for merkenavn. Pluginen har ingen tilknytning til Pink Floyd, David Gilmour, Hiwatt, Fane, Binson, Electro-Harmonix eller andre produsenter som har inspirert lydene.
