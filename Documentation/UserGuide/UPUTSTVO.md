# KP3 Control Center: uputstvo

## 1. Kako do gotovog programa

**Najlakše, bez instaliranja kompajlera (GitHub):**

1. Napravite nalog na github.com i novi repozitorijum.
2. Ubacite u njega cijeli sadržaj ove fascikle, uključujući skrivenu fasciklu `.github`.
3. Otvorite karticu **Actions**, izaberite **Build**, kliknite **Run workflow** i sačekajte da se posao završi.
4. Na dnu stranice završenog posla, pod **Artifacts**, preuzmite verziju za Windows ili macOS.

**Na svom računaru:**

- Windows: instalirajte Visual Studio 2022 (stavka „Desktop development with C++“), CMake i Git, pa pokrenite
  `Scripts\build-windows.bat`.
- macOS: instalirajte Xcode, CMake i Git, pa u Terminalu pokrenite `Scripts/build-macos.sh --install`.

Kompajliranje traje nekoliko minuta. JUCE se preuzima sam.

**Gdje se kopira plugin:**

| Format | Mjesto |
|---|---|
| VST3, Windows | `C:\Program Files\Common Files\VST3` |
| VST3, macOS | `~/Library/Audio/Plug-Ins/VST3` |
| AU, macOS | `~/Library/Audio/Plug-Ins/Components` |

Verzije nisu potpisane zvaničnim certifikatom. Na macOS-u preuzetu verziju prvi put odobrite u
**System Settings > Privacy & Security**, a na Windowsu kroz „More info“ > „Run anyway“.

## 2. Podešavanje KP3

1. Povežite KP3 USB kablom ili preko MIDI interfejsa (dva DIN kabla: IN i OUT).
2. SHIFT + PROGRAM MEMORY 4 (MIDI FILTER): uključite (EnA) `ProG` i `CC`.
   Da bi KP3 pratio tempo programa, `CLOCK` stavite na `Ext` ili `Auto`.
3. SHIFT + PROGRAM MEMORY 5 (MESSAGE): na `GL.Ch` provjerite MIDI kanal. Isti kanal izaberite u programu.
4. WRITE snima podešavanje na KP3.

## 3. Prvo povezivanje

1. Otvorite **Settings > Connection and clock**.
2. Ako se KP3 pojavljuje pod svojim imenom, program ga bira sam. Kod DIN interfejsa ručno izaberite portove interfejsa.
3. Dodirnite pad na KP3. **MIDI IN** treba da zasvijetli, a status da postane „Receiving MIDI“.
4. Pomjerite FX Depth na ekranu i provjerite da li KP3 reaguje.

„Ports open, no reply yet“ znači da su portovi otvoreni, ali da od uređaja još ništa nije stiglo.

## 4. Stranice

- **Control**: XY pad, FX Depth, Level Slider (jačina sample bankova, ne glavna jačina), Hold, Sample A-D, izbor programa
  i 8 zapamćenih pozicija pada (Shift + klik snima).
- **Effects**: svih 128 programa, pretraga, kategorije, omiljeni i nedavni.
- **MIDI Matrix**: sve CC i Note dodjele, kanal, opseg, inverzija i smjer. Duple dodjele su označene narandžasto.
- **XY Automation**: crtanje ili snimanje putanje, uređivanje tačaka, petlja, brzina i sinhronizacija s tempom.
- **Settings**: portovi, clock, osjetljivost i omekšavanje pada, filteri, preseti, veličina prozora i dijagnostika.

**MIDI Learn:** kliknite MIDI Learn, zatim kontrolu na ekranu, pa pomjerite kontrolu na KP3 u širokom opsegu. Za Pad X
pomjerajte prst samo vodoravno, za Pad Y samo uspravno. Ako je dodjela zauzeta, program prvo pita.

**Prečice:** `1`-`4` sample bankovi, `H` Hold, razmaknica automatizacija, `Esc` Panic (gasi sve note i dodir).

**Preseti:** *Controller* čuva podešavanja i dodjele. *Performance* čuva program, položaj pada, FX Depth, Level, Hold i
izabranu automatizaciju, i pri učitavanju ih šalje na KP3.

## 5. Plugin u DAW programu

U pluginu pod **Settings > Connection and clock > MIDI routing** birate jedan od dva načina:

**A) Direct MIDI ports.** Plugin sam otvara portove, isto kao samostalna aplikacija. Najmanje zavisi od DAW-a.
Na Windowsu port obično može koristiti samo jedan program, pa KP3 prvo isključite u MIDI podešavanjima DAW-a.

**B) Through the DAW track** (podrazumijevano). MIDI ide preko trake:

- **Ableton Live (VST3):** plugin stavite na jednu MIDI traku i njoj za ulaz izaberite KP3. Na drugoj MIDI traci za
  „MIDI From“ izaberite prvu traku i ispod nje plugin, za „MIDI To“ KP3, a Monitor stavite na „In“.
- **Logic Pro (AU):** plugin je u MIDI FX slotu softverskog instrumenta. MIDI izlaz ka hardveru Logic ne usmjerava uvijek,
  pa koristite način A ili samostalnu aplikaciju.
- **Drugi programi:** potražite opciju za MIDI izlaz iz VST3 plugina. Ako je nema, koristite način A.

Pad X/Y, Touch, FX Depth, Level, Hold i Program postoje i kao parametri plugina, pa se mogu automatizovati u DAW-u.

## 6. Rješavanje problema

| Problem | Šta provjeriti |
|---|---|
| Nema portova | Kabl, drajver KORG USB-MIDI (Windows), pa „Rescan ports“ |
| „Could not open...“ | Port koristi drugi program (DAW, Korg editor). Zatvorite ga i ponovo izaberite port |
| MIDI IN svijetli, a kontrole se ne pomjeraju | Kanal u matrici. U Diagnostics gledajte „Not mapped“ |
| Ekran prati KP3, ali KP3 ne prati ekran | MIDI FILTER na KP3 (CC, ProG), izlazni port i kanal |
| Program je pogrešan za jedan broj | Javite koji broj šalje KP3 (Diagnostics); redosljed je u `Resources/Effects/kp3_programs.json` |
| Pad „lijepi“ ili kasni | Smoothing na 0 i interval na 10 ms |
| Nota ili efekat ostaje uključen | Panic ili `Esc` |
| Poslije uključivanja KP3 stanje se ne slaže | „Resend state“ |

Za prijavu problema: **Diagnostics > Copy log**.
